/* The chip stays in the mode it has after a reset: plain SPI, one bit at a time, at
 * 70 MHz. A profile takes 0.5 ms to read. The eight lines are connected, so the octal
 * mode can come later if that time matters. Commands: datasheet, tables 6 to 9. */
#include "nor_flash.h"

#include "gpio.h"

#define CMD_WRITE_ENABLE 0x06U
#define CMD_READ_STATUS 0x05U
#define CMD_READ_ID 0x9FU
#define CMD_FAST_READ 0x0CU   /* FAST_READ4B, 8 dummy cycles */
#define CMD_PAGE_PROGRAM 0x12U /* PP4B */
#define CMD_SECTOR_ERASE 0x21U /* SE4B */

#define STATUS_WIP 0x01U /* busy */
#define STATUS_WEL 0x02U /* write enabled */

#define PAGE_SIZE 256U
#define TRANSFER_MS 50U
#define PROGRAM_MS 5U /* 0.75 ms at most */
#define ERASE_MS 500U /* 400 ms at most */

static const uint8_t expected_id[3] = {0xC2, 0x85, 0x3A};

static OSPI_HandleTypeDef flash;
static bool ready;

static bool command(uint8_t instruction, bool with_address, uint32_t address,
                    uint32_t dummy_cycles, size_t size)
{
    OSPI_RegularCmdTypeDef c = {
        .OperationType = HAL_OSPI_OPTYPE_COMMON_CFG,
        .FlashId = HAL_OSPI_FLASH_ID_1,
        .Instruction = instruction,
        .InstructionMode = HAL_OSPI_INSTRUCTION_1_LINE,
        .InstructionSize = HAL_OSPI_INSTRUCTION_8_BITS,
        .InstructionDtrMode = HAL_OSPI_INSTRUCTION_DTR_DISABLE,
        .Address = address,
        .AddressMode = with_address ? HAL_OSPI_ADDRESS_1_LINE : HAL_OSPI_ADDRESS_NONE,
        .AddressSize = HAL_OSPI_ADDRESS_32_BITS,
        .AddressDtrMode = HAL_OSPI_ADDRESS_DTR_DISABLE,
        .AlternateBytesMode = HAL_OSPI_ALTERNATE_BYTES_NONE,
        .DataMode = (size > 0U) ? HAL_OSPI_DATA_1_LINE : HAL_OSPI_DATA_NONE,
        .NbData = size,
        .DataDtrMode = HAL_OSPI_DATA_DTR_DISABLE,
        .DummyCycles = dummy_cycles,
        .DQSMode = HAL_OSPI_DQS_DISABLE,
        .SIOOMode = HAL_OSPI_SIOO_INST_EVERY_CMD,
    };
    return HAL_OSPI_Command(&flash, &c, TRANSFER_MS) == HAL_OK;
}

static bool receive(uint8_t *data)
{
    return HAL_OSPI_Receive(&flash, data, TRANSFER_MS) == HAL_OK;
}

static bool read_status(uint8_t *status)
{
    return command(CMD_READ_STATUS, false, 0, 0, 1) && receive(status);
}

static bool wait_ready(uint32_t timeout_ms)
{
    const uint32_t start = HAL_GetTick();
    uint8_t status;
    do {
        if (!read_status(&status)) {
            return false;
        }
        if ((status & STATUS_WIP) == 0U) {
            return true;
        }
    } while (HAL_GetTick() - start <= timeout_ms);
    return false;
}

static bool write_enable(void)
{
    uint8_t status;
    return command(CMD_WRITE_ENABLE, false, 0, 0, 0) && read_status(&status) &&
           (status & STATUS_WEL) != 0U;
}

/* IO2 and IO3 are not used by plain SPI commands. */
static void init_pins(void)
{
    gpio_alternate(PIN_OSPI_CLK, GPIO_AF9_OCTOSPIM_P1, GPIO_SPEED_FREQ_VERY_HIGH);
    gpio_alternate(PIN_OSPI_NCS, GPIO_AF10_OCTOSPIM_P1, GPIO_SPEED_FREQ_VERY_HIGH);
    gpio_alternate(PINS_OSPI_IO_LOW, GPIO_AF10_OCTOSPIM_P1, GPIO_SPEED_FREQ_VERY_HIGH);
}

bool nor_flash_init(void)
{
    __HAL_RCC_OCTOSPIM_CLK_ENABLE();
    __HAL_RCC_OSPI1_CLK_ENABLE();
    init_pins();

    flash = (OSPI_HandleTypeDef){
        .Instance = OCTOSPI1,
        .Init = {.FifoThreshold = 4,
                 .DualQuad = HAL_OSPI_DUALQUAD_DISABLE,
                 .MemoryType = HAL_OSPI_MEMTYPE_MACRONIX,
                 .DeviceSize = 26, /* 2^26 bytes */
                 .ChipSelectHighTime = 4,
                 .FreeRunningClock = HAL_OSPI_FREERUNCLK_DISABLE,
                 .ClockMode = HAL_OSPI_CLOCK_MODE_0,
                 .WrapSize = HAL_OSPI_WRAP_NOT_SUPPORTED,
                 .ClockPrescaler = 4, /* 280 / 4 = 70 MHz */
                 .SampleShifting = HAL_OSPI_SAMPLE_SHIFTING_HALFCYCLE,
                 .DelayHoldQuarterCycle = HAL_OSPI_DHQC_DISABLE,
                 .ChipSelectBoundary = 0,
                 .DelayBlockBypass = HAL_OSPI_DELAY_BLOCK_BYPASSED,
                 .MaxTran = 0,
                 .Refresh = 0},
    };
    OSPIM_CfgTypeDef port = {.ClkPort = 1,
                             .DQSPort = 1,
                             .NCSPort = 1,
                             .IOLowPort = HAL_OSPIM_IOPORT_1_LOW,
                             .IOHighPort = HAL_OSPIM_IOPORT_1_HIGH,
                             .Req2AckTime = 1};
    uint8_t id[3] = {0};
    ready = HAL_OSPI_Init(&flash) == HAL_OK &&
            HAL_OSPIM_Config(&flash, &port, TRANSFER_MS) == HAL_OK && wait_ready(ERASE_MS) &&
            command(CMD_READ_ID, false, 0, 0, sizeof id) && receive(id) &&
            id[0] == expected_id[0] && id[1] == expected_id[1] && id[2] == expected_id[2];
    return ready;
}

bool nor_flash_read(uint32_t address, uint8_t *data, size_t size)
{
    return ready && command(CMD_FAST_READ, true, address, 8, size) && receive(data);
}

bool nor_flash_erase_sector(uint32_t address)
{
    return ready && write_enable() && command(CMD_SECTOR_ERASE, true, address, 0, 0) &&
           wait_ready(ERASE_MS);
}

/* A program command stays inside one page. */
bool nor_flash_program(uint32_t address, const uint8_t *data, size_t size)
{
    while (size > 0U) {
        const size_t room = PAGE_SIZE - address % PAGE_SIZE;
        const size_t part = (size < room) ? size : room;
        if (!ready || !write_enable() || !command(CMD_PAGE_PROGRAM, true, address, 0, part) ||
            HAL_OSPI_Transmit(&flash, (uint8_t *)data, TRANSFER_MS) != HAL_OK ||
            !wait_ready(PROGRAM_MS)) {
            return false;
        }
        address += (uint32_t)part;
        data += part;
        size -= part;
    }
    return true;
}
