# SIRFA: reader firmware

[Versão portuguesa](README_pt.md)

**SIRFA** (*System of Interrogation via RF for Authentication*) is a portable reader that authenticates products by their spectral response. It sends one tone at a time between **4 and 8 GHz** through one antenna and measures the power received at a second antenna.

This repository holds the program of the STM32H7B3 microcontroller of the motherboard, and a simulated reader that runs on a PC.

**[Try the simulator of the reader](https://jorges15.github.io/sirfa-firmware/)** in the browser, with the real screen and logic of the firmware.

## About the project

SIRFA is an academic project, developed in the Project course unit of the Bachelor's degree in Electrical and Computer Engineering (Licenciatura em Engenharia Eletrotécnica e de Computadores) at the Escola de Tecnologia e Gestão (ESTG) of the Universidade de Leiria e Oeste (ULO), in the 2026/2027 academic year.

It is divided into four repositories:

| Repository | Contents | Online |
|---|---|---|
| [sirfa-hardware](https://github.com/JorgeS15/sirfa-hardware) | Schematics and printed circuit boards, in KiCad | [3D view of the boards](https://jorges15.github.io/sirfa-hardware/) |
| **sirfa-firmware** | Program of the microcontroller and simulated reader | [Simulator of the reader](https://jorges15.github.io/sirfa-firmware/) |
| [sirfa-software](https://github.com/JorgeS15/sirfa-software) | Windows program that controls the reader and exports the measurements |  |
| [sirfa-rf-budget](https://github.com/JorgeS15/sirfa-rf-budget) | Analysis tool used to dimension the TX and RX chains | [RF budget](https://jorges15.github.io/sirfa-rf-budget/) |

## Structure

| Folder | Contents |
|---|---|
| `core/` | Measurement logic, without any access to the hardware |
| `board/` | Program of the STM32H7B3: drivers, interrupts and linker script |
| `ui/` | Touch screen, in English and Portuguese |
| `sim/` | Simulated reader, with a virtual clock and checks of the power sequence |
| `tests/` | PC tests |
| `tools/` | `sirfa-sim`, and the script that makes the fonts |
| `cmake/` | Toolchain and download of the libraries |
| `docs/` | [Program of the board](docs/board.md), [power domains](docs/power.md), [touch screen](docs/screen.md), [serial protocol](docs/protocol.md) and [encrypted memory](docs/storage.md) of the tag profiles |

`core/include/sirfa/hal.h` lists everything that `core` needs from the hardware. The board and the simulated reader each provide it.

`core/include/sirfa/reader.h` is what the screens and the USB commands use: RF chain on and off, Register tag, Verify tag (one profile or all of them), manual tone, manual sweep and STOP. `console.h` puts the serial protocol on top of it. None of its functions block.

## Build and test on a PC

You need CMake 3.22 or later, Ninja and GCC or Clang (on Windows, MinGW-w64).

```
cmake --preset pc
cmake --build --preset pc
ctest --preset pc
```

In VS Code, open the folder, accept the recommended extensions and choose the preset "PC: simulated reader and tests".

## Try the simulated reader

```
build/pc/sirfa-sim sweep 4000 8000 10    # sweep in MHz, as CSV
build/pc/sirfa-sim verify 1 1            # register tag 1 and verify tag 1
build/pc/sirfa-sim verify 1 2            # register tag 1 and verify tag 2
build/pc/sirfa-sim serve                 # serial protocol on stdin and stdout
```

The tags and the path between the antennas are invented to exercise the code. The NCC values of the simulation do not predict those of the real reader.

## Build the simulator of the screen

The [online version](https://jorges15.github.io/sirfa-firmware/) follows the `main` branch. To build it:

```
mkdir -p build/web
sim/web/build.sh build/web/index.html
```

This needs clang and wasm-ld, on Linux, and Internet access to download LVGL. The result is one HTML file that opens in any browser. The logic (`core/`) and the drawing (`ui/`) are those of the board. The page shares its look (`sim/web/site.css`) with the 3D view of the boards, in sirfa-hardware.

## Build for the board

You also need the GNU Arm Embedded toolchain (`arm-none-eabi-gcc`), and Internet access the first time, to download the libraries.

```
cmake --preset board
cmake --build --preset board
```

If `arm-none-eabi-gcc` is not in the PATH, set the environment variable `ARM_TOOLCHAIN_BIN` to its folder. In VS Code, choose the preset "Board: firmware for the STM32H7B3".

The result is `sirfa-firmware.elf`, `.bin` and `.hex` in `build/board/board`. Each pull request also has them, in the artifacts of its checks. Program the `.hex` with STM32CubeProgrammer and an ST-LINK, **without a full chip erase**, which would delete the key of the stored profiles.

## Current status

- The program of the board compiles but has not run on hardware yet.
- The detectors use the typical slope and intercept of the AD8318 datasheet. There is no calibration yet.
- The Verify threshold (0.95) and the margin to the second profile (0.02) are placeholders until there are measurements of real tags.
- A sweep has up to 2001 points: 4 to 8 GHz in steps of 2 MHz.
- Frequencies follow a 10 kHz grid at the VCO, which makes them exact. The grid is 20 kHz on RF16 and 40 kHz on RF32.

## Author

Jorge Santos, ESTG, Universidade de Leiria e Oeste.

Supervisor: Professor Doutor Luís Miguel Moreira Mendes.
