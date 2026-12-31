# Firmware for the SIRFA_MB board. Only with a cross compiler: preset "board".
enable_language(ASM)
include(${PROJECT_SOURCE_DIR}/cmake/fetch_library.cmake)

# Fixed versions, so that every build uses the same code.
fetch_library(st_hal STMicroelectronics/stm32h7xx_hal_driver 65e5c7e40456f4d76d79f972738a16cb3a17762c)  # v1.11.7
fetch_library(st_device STMicroelectronics/cmsis_device_h7 277b283ad9ab79ea85ee42920e371b019d7defb0)  # v1.10.8
fetch_library(cmsis ARM-software/CMSIS_5 2b7495b8535bdcb306dac29b9ded4cfb679d7e5c)  # 5.9.0
fetch_library(tinyusb hathach/tinyusb dae3f9a366bfcddbf9dcf1b48d7500286a849539)  # 0.21.0

set(HAL ${st_hal_SOURCE_DIR})
set(DEVICE ${st_device_SOURCE_DIR})

# Code of ST and TinyUSB. Its headers are "system" ones, so their warnings are hidden.
add_library(vendor STATIC
    ${DEVICE}/Source/Templates/system_stm32h7xx.c
    ${HAL}/Src/stm32h7xx_hal.c
    ${HAL}/Src/stm32h7xx_hal_adc.c
    ${HAL}/Src/stm32h7xx_hal_adc_ex.c
    ${HAL}/Src/stm32h7xx_hal_cortex.c
    ${HAL}/Src/stm32h7xx_hal_dma.c
    ${HAL}/Src/stm32h7xx_hal_exti.c
    ${HAL}/Src/stm32h7xx_hal_flash.c
    ${HAL}/Src/stm32h7xx_hal_flash_ex.c
    ${HAL}/Src/stm32h7xx_hal_gpio.c
    ${HAL}/Src/stm32h7xx_hal_i2c.c
    ${HAL}/Src/stm32h7xx_hal_i2c_ex.c
    ${HAL}/Src/stm32h7xx_hal_iwdg.c
    ${HAL}/Src/stm32h7xx_hal_ltdc.c
    ${HAL}/Src/stm32h7xx_hal_mdma.c
    ${HAL}/Src/stm32h7xx_hal_ospi.c
    ${HAL}/Src/stm32h7xx_hal_pwr.c
    ${HAL}/Src/stm32h7xx_hal_pwr_ex.c
    ${HAL}/Src/stm32h7xx_hal_rcc.c
    ${HAL}/Src/stm32h7xx_hal_rcc_ex.c
    ${HAL}/Src/stm32h7xx_hal_rng.c
    ${HAL}/Src/stm32h7xx_hal_rng_ex.c
    ${tinyusb_SOURCE_DIR}/src/tusb.c
    ${tinyusb_SOURCE_DIR}/src/common/tusb_fifo.c
    ${tinyusb_SOURCE_DIR}/src/device/usbd.c
    ${tinyusb_SOURCE_DIR}/src/class/cdc/cdc_device.c
    ${tinyusb_SOURCE_DIR}/src/portable/synopsys/dwc2/dcd_dwc2.c
    ${tinyusb_SOURCE_DIR}/src/portable/synopsys/dwc2/dwc2_common.c)
target_include_directories(vendor SYSTEM PUBLIC
    config
    ${HAL}/Inc
    ${DEVICE}/Include
    ${cmsis_SOURCE_DIR}/CMSIS/Core/Include
    ${tinyusb_SOURCE_DIR}/src)
target_compile_definitions(vendor PUBLIC STM32H7A3xxQ USE_HAL_DRIVER)
target_compile_options(vendor PRIVATE -w)

add_executable(sirfa-firmware
    ${DEVICE}/Source/Templates/gcc/startup_stm32h7a3xxq.s
    src/analog.c
    src/clock.c
    src/device_key.c
    src/display.c
    src/expander.c
    src/fatal.c
    src/gpio.c
    src/i2c_bus.c
    src/interrupts.c
    src/main.c
    src/measure.c
    src/nor_flash.c
    src/power_switch.c
    src/reader_hal.c
    src/screen.c
    src/storage.c
    src/supply.c
    src/synth_bus.c
    src/syscalls.c
    src/touch.c
    src/usb_descriptors.c
    src/usb_serial.c
    src/watchdog.c)
set_target_properties(sirfa-firmware PROPERTIES SUFFIX .elf)
target_include_directories(sirfa-firmware PRIVATE include)
target_compile_definitions(sirfa-firmware PRIVATE SIRFA_VERSION="${PROJECT_VERSION}")
target_link_libraries(sirfa-firmware PRIVATE sirfa_core sirfa_ui vendor)

set(LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/stm32h7a3zi.ld)
target_link_options(sirfa-firmware PRIVATE
    -T${LINKER_SCRIPT}
    -Wl,-Map=$<TARGET_FILE_DIR:sirfa-firmware>/sirfa-firmware.map
    -Wl,--print-memory-usage)
set_target_properties(sirfa-firmware PROPERTIES LINK_DEPENDS ${LINKER_SCRIPT})

# .bin and .hex for the programming tools
foreach(format binary ihex)
    set(extension $<IF:$<STREQUAL:${format},binary>,bin,hex>)
    add_custom_command(TARGET sirfa-firmware POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O ${format} $<TARGET_FILE:sirfa-firmware>
                $<TARGET_FILE_DIR:sirfa-firmware>/sirfa-firmware.${extension})
endforeach()
