# Libraries of the board, at fixed versions. CMake downloads them the first time.
include(FetchContent)

function(fetch_library name repository commit)
    # SOURCE_SUBDIR points nowhere: only the files are wanted, not their build.
    FetchContent_Declare(${name}
        GIT_REPOSITORY https://github.com/${repository}.git
        GIT_TAG ${commit}
        GIT_SUBMODULES ""
        SOURCE_SUBDIR none)
    FetchContent_MakeAvailable(${name})
    set(${name}_SOURCE_DIR "${${name}_SOURCE_DIR}" PARENT_SCOPE)
endfunction()

fetch_library(st_hal STMicroelectronics/stm32h7xx_hal_driver 65e5c7e40456f4d76d79f972738a16cb3a17762c)      # v1.11.7
fetch_library(st_device STMicroelectronics/cmsis_device_h7 277b283ad9ab79ea85ee42920e371b019d7defb0)      # v1.10.8
fetch_library(cmsis ARM-software/CMSIS_5 2b7495b8535bdcb306dac29b9ded4cfb679d7e5c)                      # 5.9.0
fetch_library(tinyusb hathach/tinyusb dae3f9a366bfcddbf9dcf1b48d7500286a849539)                          # 0.21.0
