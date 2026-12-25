cmake_minimum_required(VERSION 3.22)
project(sirfa-firmware VERSION 0.10.1 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-Wall -Wextra -Wshadow -Wdouble-promotion)

option(SIRFA_SANITIZE "Address and undefined-behaviour checks (PC only)" OFF)
if(SIRFA_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

# Measurement logic. It does not depend on the hardware.
add_library(sirfa_core STATIC
    core/src/ad8318.c
    core/src/adf4371.c
    core/src/aes_gcm.c
    core/src/attenuator.c
    core/src/console.c
    core/src/profile.c
    core/src/reader.c
    core/src/rf_chain.c
    core/src/settings.c
    core/src/store.c
    core/src/sweep.c)
target_include_directories(sirfa_core PUBLIC core/include)
target_link_libraries(sirfa_core PUBLIC m)

option(SIRFA_SCREEN "Screen of the reader, which downloads LVGL" OFF)
if(SIRFA_SCREEN OR CMAKE_CROSSCOMPILING)
    add_subdirectory(ui)
endif()

if(CMAKE_CROSSCOMPILING)
    add_subdirectory(board)
    return()
endif()

# The rest runs on a PC.
find_package(Threads REQUIRED)

add_library(sirfa_sim STATIC sim/sim_reader.c sim/sim_store.c)
target_include_directories(sirfa_sim PUBLIC sim)
target_link_libraries(sirfa_sim PUBLIC sirfa_core)

add_executable(sirfa-sim tools/sirfa_sim.c)
target_compile_definitions(sirfa-sim PRIVATE SIRFA_VERSION="${PROJECT_VERSION}")
target_link_libraries(sirfa-sim PRIVATE sirfa_sim Threads::Threads)

enable_testing()
foreach(name adf4371 levels rf_chain profile store settings reader console)
    add_executable(test_${name} tests/test_${name}.c)
    target_link_libraries(test_${name} PRIVATE sirfa_sim)
    add_test(NAME ${name} COMMAND test_${name})
endforeach()

if(SIRFA_SCREEN)
    add_executable(test_ui tests/test_ui.c)
    target_compile_definitions(test_ui PRIVATE SIRFA_VERSION="${PROJECT_VERSION}")
    target_link_libraries(test_ui PRIVATE sirfa_sim sirfa_ui)
    # Leaves a picture of each page in the folder "screens" of the build.
    file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/screens)
    add_test(NAME ui COMMAND test_ui ${CMAKE_BINARY_DIR}/screens)
endif()
