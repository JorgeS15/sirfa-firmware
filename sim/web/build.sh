#!/bin/sh
# Builds the screen simulator into one HTML file. Needs clang, wasm-ld and base64.
# Use: sim/web/build.sh OUTPUT.html
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:?output file}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$root"
clang --target=wasm32 -std=gnu11 -O2 -ffreestanding -fno-builtin-memcpy -fno-builtin-memset \
    -Wall -Wextra -nostdlib -isystem sim/web/libc -Icore/include -Isim \
    -Wl,--no-entry -Wl,--export=memory -Wl,--allow-undefined -Wl,-z,stack-size=65536 \
    -o "$tmp/sirfa.wasm" \
    core/src/ad8318.c core/src/adf4371.c core/src/attenuator.c core/src/profile.c \
    core/src/reader.c core/src/rf_chain.c core/src/settings.c core/src/store.c core/src/sweep.c \
    sim/aes_gcm.c sim/sim_reader.c sim/sim_store.c sim/web/libc/libc.c sim/web/web.c
{ base64 -w0 "$tmp/sirfa.wasm"; echo; } > "$tmp/wasm.txt"
version=$(sed -n 's/^project(.* VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
sed "s/@VERSION@/$version/" sim/web/page.html | sed -e "/@WASM@/{r $tmp/wasm.txt
d
}" > "$out"
ls -l "$tmp/sirfa.wasm" "$out"
