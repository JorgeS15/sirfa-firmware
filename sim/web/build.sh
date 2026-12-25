#!/bin/sh
# Builds the simulator of the reader into one HTML file. Needs clang, wasm-ld, base64
# and the source of LVGL, which it downloads when the second argument is missing.
# Use: sim/web/build.sh OUTPUT.html [LVGL_FOLDER]
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?output file}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$root"
version=$(sed -n 's/^project(.* VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
lvgl=$2
if [ -z "$lvgl" ]; then
    lvgl=$tmp/lvgl
    # The same version as the board.
    tag=$(sed -n 's/^ *GIT_TAG \(v[0-9.]*\).*/\1/p' ui/CMakeLists.txt)
    git -c advice.detachedHead=false clone -q --depth 1 -b "$tag" https://github.com/lvgl/lvgl.git "$lvgl"
fi
mkdir "$tmp/lvgl.o"
build="clang --target=wasm32 -std=gnu11 -ffreestanding -isystem sim/web/libc \
    -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -Iui"
# -Oz: the size of the page matters more than the speed of the drawing.
find "$lvgl/src" -name '*.c' | nl -w1 -s' ' |
    xargs -P "$(nproc)" -L1 sh -c "$build -Oz -w -I$lvgl -I$lvgl/include -c \"\$1\" -o $tmp/lvgl.o/\$0.o"
$build -DSIRFA_VERSION="\"$version\"" -O2 -Wall -Wextra -nostdlib -fno-builtin-memcpy -fno-builtin-memset \
    -Icore/include -Isim -Iui/include -Iui/src -isystem "$lvgl" -isystem "$lvgl/include" \
    -Wl,--no-entry -Wl,--export=memory -Wl,--allow-undefined -Wl,-z,stack-size=131072 \
    -o "$tmp/sirfa.wasm" \
    core/src/ad8318.c core/src/adf4371.c core/src/aes_gcm.c core/src/attenuator.c \
    core/src/profile.c core/src/reader.c core/src/rf_chain.c core/src/settings.c \
    core/src/store.c core/src/sweep.c sim/sim_reader.c sim/sim_store.c \
    ui/src/*.c ui/fonts/*.c sim/web/libc/libc.c sim/web/web.c "$tmp"/lvgl.o/*.o
{ base64 -w0 "$tmp/sirfa.wasm"; echo; } > "$tmp/wasm.txt"
sed "s/@VERSION@/$version/" sim/web/page.html | sed -e "/@SITE_CSS@/{r sim/web/site.css
d
}" -e "/@WASM@/{r $tmp/wasm.txt
d
}" > "$out"
ls -l "$tmp/sirfa.wasm" "$out"
