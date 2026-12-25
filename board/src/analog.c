/* Both converters run in dual mode, and ADC1 starts ADC2:
 *
 *                    ADC1           ADC2
 *   regular 1        DET_TXC_VOUT   DET_RX_VOUT
 *   regular 2        DET_TXC_VOUT   DET_TXI_VOUT   (the first reading is not used)
 *   injected 1       USB_CC1        USB_CC2
 *
 * The clock is 25 MHz. A 16-bit conversion takes 8.5 cycles after the sampling time. */
#include "analog.h"

#include "fatal.h"
#include "gpio.h"
#include "stm32h7xx_ll_adc.h"

#define VREF_V 2.5f
#define FULL_SCALE 65535.0f

/* 100 ohm and 1 nF at the pins of the detectors. */
#define DETECTOR_SAMPLING ADC_SAMPLETIME_8CYCLES_5
/* 10 kohm and 1 nF at the CC lines. */
#define USB_SAMPLING ADC_SAMPLETIME_64CYCLES_5

static ADC_HandleTypeDef adc1;
static ADC_HandleTypeDef adc2;

static void init_converter(ADC_HandleTypeDef *adc, ADC_TypeDef *instance)
{
    *adc = (ADC_HandleTypeDef){
        .Instance = instance,
        .Init = {.ClockPrescaler = ADC_CLOCK_ASYNC_DIV1,
                 .Resolution = ADC_RESOLUTION_16B,
                 .ScanConvMode = ADC_SCAN_ENABLE,
                 .EOCSelection = ADC_EOC_SINGLE_CONV,
                 .LowPowerAutoWait = DISABLE,
                 .ContinuousConvMode = DISABLE,
                 .NbrOfConversion = 2,
                 .DiscontinuousConvMode = DISABLE,
                 .ExternalTrigConv = ADC_SOFTWARE_START,
                 .ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE,
                 .ConversionDataManagement = ADC_CONVERSIONDATA_DR,
                 .Overrun = ADC_OVR_DATA_OVERWRITTEN,
                 .LeftBitShift = ADC_LEFTBITSHIFT_NONE,
                 .OversamplingMode = DISABLE},
    };
    check(HAL_ADC_Init(adc));
}

static void add_regular(ADC_HandleTypeDef *adc, uint32_t channel, uint32_t rank)
{
    ADC_ChannelConfTypeDef config = {.Channel = channel,
                                     .Rank = rank,
                                     .SamplingTime = DETECTOR_SAMPLING,
                                     .SingleDiff = ADC_SINGLE_ENDED,
                                     .OffsetNumber = ADC_OFFSET_NONE};
    check(HAL_ADC_ConfigChannel(adc, &config));
}

static void add_injected(ADC_HandleTypeDef *adc, uint32_t channel)
{
    ADC_InjectionConfTypeDef config = {
        .InjectedChannel = channel,
        .InjectedRank = ADC_INJECTED_RANK_1,
        .InjectedSamplingTime = USB_SAMPLING,
        .InjectedSingleDiff = ADC_SINGLE_ENDED,
        .InjectedOffsetNumber = ADC_OFFSET_NONE,
        .InjectedNbrOfConversion = 1,
        .InjectedDiscontinuousConvMode = DISABLE,
        .AutoInjectedConv = DISABLE,
        .QueueInjectedContext = DISABLE,
        .ExternalTrigInjecConv = ADC_INJECTED_SOFTWARE_START,
        .ExternalTrigInjecConvEdge = ADC_EXTERNALTRIGINJECCONV_EDGE_NONE,
        .InjecOversamplingMode = DISABLE,
    };
    check(HAL_ADCEx_InjectedConfigChannel(adc, &config));
}

void analog_init(void)
{
    gpio_analog(PINS_ANALOG_A);
    gpio_analog(PINS_ANALOG_C);
    gpio_analog(PINS_ANALOG_F);
    /* The detectors reach ADC2 directly on PC2_C and PC3_C, so the switches to PC2
     * and PC3 stay open. */
    HAL_SYSCFG_AnalogSwitchConfig(SYSCFG_SWITCH_PC2 | SYSCFG_SWITCH_PC3,
                                  SYSCFG_SWITCH_PC2_OPEN | SYSCFG_SWITCH_PC3_OPEN);
    __HAL_RCC_ADC12_CLK_ENABLE();

    init_converter(&adc1, ADC1);
    init_converter(&adc2, ADC2);
    check(HAL_ADCEx_Calibration_Start(&adc1, ADC_CALIB_OFFSET_LINEARITY, ADC_SINGLE_ENDED));
    check(HAL_ADCEx_Calibration_Start(&adc2, ADC_CALIB_OFFSET_LINEARITY, ADC_SINGLE_ENDED));

    add_regular(&adc1, ADC_CHANNEL_16, ADC_REGULAR_RANK_1);
    add_regular(&adc1, ADC_CHANNEL_16, ADC_REGULAR_RANK_2);
    add_regular(&adc2, ADC_CHANNEL_0, ADC_REGULAR_RANK_1);
    add_regular(&adc2, ADC_CHANNEL_1, ADC_REGULAR_RANK_2);
    add_injected(&adc1, ADC_CHANNEL_11);
    add_injected(&adc2, ADC_CHANNEL_4);

    ADC_MultiModeTypeDef dual = {.Mode = ADC_DUALMODE_REGSIMULT_INJECSIMULT,
                                 .DualModeData = ADC_DUALMODEDATAFORMAT_DISABLED,
                                 .TwoSamplingDelay = ADC_TWOSAMPLINGDELAY_1CYCLE};
    check(HAL_ADCEx_MultiModeConfigChannel(&adc1, &dual));

    LL_ADC_Enable(ADC2);
    LL_ADC_Enable(ADC1);
    while (!LL_ADC_IsActiveFlag_ADRDY(ADC1) || !LL_ADC_IsActiveFlag_ADRDY(ADC2)) {
    }
}

/* Reading the data clears EOC. */
static void read_rank(uint32_t *first, uint32_t *second)
{
    while (!LL_ADC_IsActiveFlag_EOC(ADC1) || !LL_ADC_IsActiveFlag_EOC(ADC2)) {
    }
    *first += ADC1->DR;
    *second += ADC2->DR;
}

analog_detectors_t analog_read_detectors(uint16_t samples)
{
    uint32_t rx = 0, txc = 0, txi = 0;
    for (uint16_t i = 0; i < samples; i++) {
        uint32_t unused = 0;
        LL_ADC_REG_StartConversion(ADC1);
        read_rank(&txc, &rx);
        read_rank(&unused, &txi);
        while (LL_ADC_REG_IsConversionOngoing(ADC1)) {
        }
    }
    const float volts = VREF_V / (FULL_SCALE * (float)samples);
    return (analog_detectors_t){
        .rx_v = (float)rx * volts, .txc_v = (float)txc * volts, .txi_v = (float)txi * volts};
}

analog_usb_t analog_read_usb(void)
{
    LL_ADC_ClearFlag_JEOS(ADC1);
    LL_ADC_ClearFlag_JEOS(ADC2);
    LL_ADC_INJ_StartConversion(ADC1);
    while (!LL_ADC_IsActiveFlag_JEOS(ADC1) || !LL_ADC_IsActiveFlag_JEOS(ADC2)) {
    }
    return (analog_usb_t){.cc1_v = (float)ADC1->JDR1 * VREF_V / FULL_SCALE,
                          .cc2_v = (float)ADC2->JDR1 * VREF_V / FULL_SCALE};
}
