# Screen of the reader. The same code for the board and for the PC.
include(FetchContent)
FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG v9.6.1
    GIT_SHALLOW TRUE # its history is large
    SOURCE_SUBDIR none)
FetchContent_MakeAvailable(lvgl)

file(GLOB_RECURSE LVGL_SOURCES ${lvgl_SOURCE_DIR}/src/*.c)
add_library(lvgl STATIC ${LVGL_SOURCES})
target_include_directories(lvgl SYSTEM PUBLIC ${lvgl_SOURCE_DIR} ${lvgl_SOURCE_DIR}/include .)
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(lvgl PRIVATE -w)

add_library(sirfa_ui STATIC
    fonts/ui_font_16.c
    fonts/ui_font_20.c
    fonts/ui_font_26.c
    fonts/ui_font_42.c
    fonts/ui_font_icons.c
    src/catalog.c
    src/dialogs.c
    src/graph.c
    src/pages.c
    src/run_pages.c
    src/setting_fields.c
    src/strings.c
    src/ui.c
    src/widgets.c)
target_include_directories(sirfa_ui PUBLIC include PRIVATE src)
target_compile_definitions(sirfa_ui PRIVATE SIRFA_VERSION="${PROJECT_VERSION}")
target_link_libraries(sirfa_ui PUBLIC sirfa_core lvgl)
