/* Memory of the STM32H7A3ZI (datasheet DS13195, section 3.3). */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)     : ORIGIN = 0x08000000, LENGTH = 2048K - 8K
    KEY (r)        : ORIGIN = 0x081FE000, LENGTH = 8K    /* device_key.c */
    DTCM (rw)      : ORIGIN = 0x20000000, LENGTH = 128K  /* stack and drawing */
    AXI_SRAM (rwx) : ORIGIN = 0x24000000, LENGTH = 1024K /* variables, heap and image */
}

IMAGE_SIZE = 800 * 480 * 2; /* one 16-bit image of the display */
HEAP_SIZE = 32K;
STACK_MIN = 16K;

_estack = ORIGIN(DTCM) + LENGTH(DTCM);

SECTIONS
{
    .isr_vector :
    {
        KEEP(*(.isr_vector))
        . = ALIGN(8);
    } > FLASH

    .text :
    {
        *(.text .text.* .glue_7 .glue_7t)
        *(.rodata .rodata.*)
        . = ALIGN(8);
    } > FLASH

    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH
    .ARM.exidx :
    {
        __exidx_start = .;
        *(.ARM.exidx* .gnu.linkonce.armexidx.*)
        __exidx_end = .;
    } > FLASH

    .init_array :
    {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array*))
        PROVIDE_HIDDEN(__preinit_array_end = .);
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE_HIDDEN(__init_array_end = .);
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array))
        PROVIDE_HIDDEN(__fini_array_end = .);
        . = ALIGN(8);
    } > FLASH

    /* Memory of the LTDC. Not cleared at start. */
    .image (NOLOAD) :
    {
        *(.image)
        . = IMAGE_SIZE; /* counted from the start of the section */
    } > AXI_SRAM

    .data :
    {
        . = ALIGN(8);
        _sdata = .;
        *(.data .data.*)
        . = ALIGN(8);
        _edata = .;
    } > AXI_SRAM AT > FLASH
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) :
    {
        _sbss = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(8);
        _ebss = .;
    } > AXI_SRAM

    .heap (NOLOAD) :
    {
        _heap_start = .;
        . += HEAP_SIZE;
        _heap_end = .;
    } > AXI_SRAM

    .dtcm (NOLOAD) :
    {
        *(.dtcm)
        . = ALIGN(8);
    } > DTCM

    .stack (NOLOAD) :
    {
        . += STACK_MIN;
    } > DTCM

    .ARM.attributes 0 : { *(.ARM.attributes) }
}
