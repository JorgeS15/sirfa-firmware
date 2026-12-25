# sirfa-firmware

Firmware of the SIRFA reader (System of Interrogation via RF for Authentication). It runs on the STM32H7B3 of the [SIRFA_MB board](https://github.com/JorgeS15/sirfa-hardware).

**[Try the simulator of the reader](https://jorges15.github.io/sirfa-firmware/)**, with the real screen and logic of the firmware, in the browser.

This version has the measurement logic, the [serial protocol](docs/protocol.md) for the PC, the [encrypted memory](docs/storage.md) of the tag profiles, the [program of the board](docs/board.md) and a simulated reader that runs on a PC. The [touch screen](docs/screen.md) is the same on the board and in the simulator. The program of the board compiles but has not run on hardware yet.

## Build and test on a PC

You need CMake 3.22 or later, Ninja and GCC or Clang (on Windows, MinGW-w64).

```
cmake --preset pc
cmake --build --preset pc
ctest --preset pc
```

In VS Code, open the folder, accept the recommended extensions and choose the preset "PC: simulated reader and tests".

## Build for the board

You also need the GNU Arm Embedded toolchain (`arm-none-eabi-gcc`), and Internet access the first time, to download the libraries.

```
cmake --preset board
cmake --build --preset board
```

If `arm-none-eabi-gcc` is not in the PATH, set the environment variable `ARM_TOOLCHAIN_BIN` to its folder. In VS Code, choose the preset "Board: firmware for the STM32H7B3".

The result is `sirfa-firmware.elf`, `.bin` and `.hex` in `build/board/board`. Each pull request also has them, in the artifacts of its checks. Program the `.hex` with STM32CubeProgrammer and an ST-LINK, **without a full chip erase**, which would delete the key of the stored profiles.

## Try the simulated reader

```
build/pc/sirfa-sim sweep 4000 8000 10    # sweep in MHz, as CSV
build/pc/sirfa-sim verify 1 1            # register tag 1 and verify tag 1
build/pc/sirfa-sim verify 1 2            # register tag 1 and verify tag 2
build/pc/sirfa-sim serve                 # serial protocol on stdin and stdout
```

The tags and the path between the antennas are invented to exercise the code. The NCC values of the simulation do not predict those of the real reader.

## Simulator of the screen

The [online version](https://jorges15.github.io/sirfa-firmware/) follows the `main` branch.

To build it:

```
mkdir -p build/web
sim/web/build.sh build/web/index.html
```

This needs clang and wasm-ld, on Linux, and Internet access to download LVGL. The result is one HTML file that opens in any browser. The logic (`core`) and the drawing (`ui`) are those of the board. The page shares its look (`sim/web/site.css`) with the 3D view of the boards, in sirfa-hardware.

[docs/screen.md](docs/screen.md) explains how the screen is organized and tested.

## Folders

| Folder | Content |
|---|---|
| `core` | Measurement logic, without any access to the hardware |
| `board` | Program of the STM32H7B3: drivers, interrupts and linker script |
| `ui` | Touch screen, in English and Portuguese |
| `cmake` | Toolchain and download of the libraries |
| `sim` | Simulated reader, with a virtual clock and checks of the power sequence |
| `tests` | PC tests |
| `tools` | `sirfa-sim`, and the script that makes the fonts |

`core/include/sirfa/hal.h` lists everything that `core` needs from the hardware. The board and the simulated reader each provide it.

`core/include/sirfa/reader.h` is what the screens and the USB commands use: RF chain on and off, Register tag, Verify tag (one profile or all of them), manual tone, manual sweep and STOP. `console.h` puts the serial protocol on top of it. None of its functions block.

## Limits of this version

- The detectors use the typical slope and intercept of the AD8318 datasheet. There is no calibration yet.
- The Verify threshold (0.95) and the margin to the second profile (0.02) are placeholders until there are measurements of real tags.
- A sweep has up to 2001 points: 4 to 8 GHz in steps of 2 MHz.
- Frequencies follow a 10 kHz grid at the VCO, which makes them exact. The grid is 20 kHz on RF16 and 40 kHz on RF32.
