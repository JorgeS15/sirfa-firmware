# Changelog

## [0.15.0] - 2027-01-01

### Changed
- The program follows rev 0.16 of the motherboard, where the boost converter (LTC3122) sets its own frequency, 1 MHz. PC8 is free.

### Removed
- The 1 MHz clock BOOST_SYNC. Its 3.3 V level was below what the LTC3122 guarantees to read as high.

## [0.14.0] - 2026-12-31

### Changed
- The microcontroller is the STM32H7A3ZIT6Q instead of the STM32H7B3ZIT6Q: same pins and memory, without the blocks for AES and hash. The profiles are still encrypted, because the program already does it in software.

## [0.13.0] - 2026-12-31

### Changed
- The external flash is the W25Q256JV (32 MB) instead of the MX25LM51245G (64 MB). The memory now holds 8000 profiles instead of 16000, on the board and in the simulator, and the settings move to sectors 8190 and 8191.

## [0.12.1] - 2026-12-30

### Changed
- The documentation and the simulator follow rev 0.9 of the motherboard: power-good pull-ups at the enable lines, resistors of FILT_SEL, and the circuits of the switch and of the jack.

## [0.12.0] - 2026-12-30

### Added
- With the ON/OFF switch off, the reader stops, turns the RF chain off in the right order, saves the settings and only then turns itself off (`power_switch.c`). It needs the circuit of PWR_HOLD and PWR_OFF, which comes after rev 0.8 of the motherboard.

### Changed
- The jack is read from JACK_DET_N, low with the jack, which cannot feed the MCU while it is off.
- After an error of the CPU, the 3.3 V supplies also wait for the discharge of 5V_VCO.

## [0.11.0] - 2026-12-30

### Added
- `docs/power.md`: the power domains, the signals between them, the order of the supplies, the faults and what only the hardware can prevent.

### Changed
- When the RF chain turns off, the 3.3 V supplies wait 1.2 s for the discharge of 5V_VCO, to respect the limits of the ADF4371. A new start waits for the end of the shutdown.
- A supply that fails goes off at once, before the others.
- The simulator checks the order of the supplies when they turn off.

### Fixed
- The power-good line of a supply is ignored for the first 1 ms, because it can still be high from when the regulator was off.
- An error of the CPU also sets the lines to the synthesizer, attenuators and switches low.

## [0.10.3] - 2026-12-26

### Changed
- The link to the repository is now one of the tabs of the simulator page, also on small screens.

## [0.10.2] - 2026-12-25

### Changed
- The description of the protocol has the limits of all the settings and says when the reader saves them.

## [0.10.1] - 2026-12-25

### Changed
- The page of the simulator has the same look as the 3D view of the boards, links to it and to the RF budget, and is in English and Portuguese.

## [0.10.0] - 2026-12-25

### Added
- Home shows the version of the firmware, on the board and in the simulator.

## [0.9.0] - 2026-12-25

### Added
- Touch screen of the reader (`ui`), with LVGL: Home, Register tag, Verify tag, Manual control, Settings, results and keyboards, in English and Portuguese.
- Drivers of the display (LTDC and backlight) and of the touch controller GT911. The times of the panel still have to be confirmed with the module.
- `screen` preset and test, which uses the screen by touch and saves a picture of each page.

### Changed
- The web simulator runs the screen of the firmware, instead of a prototype drawn by the page.
- The pixel clock is 25.3 MHz.

## [0.8.1] - 2026-12-25

### Added
- Workflow that puts the simulator of the screen on GitHub Pages after each change to `main`.

## [0.8.0] - 2026-12-25

### Added
- Program for the SIRFA_MB board (STM32H7B3): clocks, power sequence with the I/O expander, ADF4371, attenuators, filter, detectors, external flash, USB serial port and watchdog. It compiles, but has not run on hardware yet. The screen comes next.
- Key of the profiles, made by each reader on its first start.
- The settings are kept in the external flash.
- `board` and `board-debug` presets, and a CI job that builds the firmware and keeps the `.elf`, `.bin` and `.hex` files.

### Changed
- AES-GCM is part of `core`, and its authentication works with 32-bit words.

## [0.7.1] - 2026-12-25

### Changed
- The default target of the RX detector is -54.5 dBm, the value of the RF budget tool, instead of -50 dBm.
- The fixed attenuation of TX is at least 6.5 dB, so that the amplifier stays below its P1dB when the AGC is off.

## [0.7.0] - 2026-12-25

### Added
- Identify: measures a tag once, compares it with all the profiles in the memory and returns the one that matches. `IDENTIFY` command, and `ambiguous` and `no_profiles` results.
- `identify_margin` setting, the smallest distance between the best profile and the second one.
- `privacy` setting, which hides the responses on the screen.

### Changed
- In the simulator of the screen, Verify tag compares with all the tags unless one profile is chosen, and Settings has two pages.

## [0.6.0] - 2026-12-25

### Added
- The AGC of TX and the one of RX can be turned off. The attenuators then stay at a fixed attenuation.
- Setting for the language of the screen, English or Portuguese.
- The simulator of the screen has the AGC, the output power and a button to change the language.

## [0.5.0] - 2026-12-25

### Added
- Expected time of Register, Verify and sweeps, with `point_us` and `sample_ns` in `HELLO` so that the PC shows the same value.
- Simulator of the 800 × 480 screen, as a web page that runs the firmware compiled to WebAssembly. The drawing of the screen is a prototype.

## [0.4.0] - 2026-12-25

### Added
- Settings for the number of sweeps of Verify (`verify_sweeps`) and for the smallest share of usable points (`min_usable_pct`).

## [0.3.0] - 2026-12-25

### Added
- Register measures the tag in three sweeps and saves the mean. The number of sweeps is a setting, from 1 to 10.
- Profiles are encrypted and authenticated with AES-GCM in the memory. `docs/storage.md` has the format.
- `*DAMAGED` event, for profiles that were damaged or changed.

### Changed
- The number of slots depends on the memory: 16000 in the simulated reader, instead of 64.
- `*START`, `*POINT`, `STATUS` and `PROFILE` have the number of the sweep or of sweeps at the end of the line.

## [0.2.0] - 2026-12-25

### Added
- Serial protocol for the PC, described in `docs/protocol.md`: RF chain, Register, Verify, tone, sweep, profiles and settings.
- `sirfa-sim serve`, which speaks the protocol on stdin and stdout, in real time.
- Memory for 64 profiles. The simulated one is lost when the program ends.

### Changed
- Register saves the profile by itself, and reports when the memory is full or fails.

## [0.1.0] - 2026-12-25

### Added
- Measurement logic, independent of the hardware: ADF4371 frequency plan and registers, HMC425A codes, AD8318 conversion, sweep with TX and RX level control.
- Power sequence and states of the RF chain (off, powering, ready, emitting, fault).
- Tag profiles with a checked storage format, and comparison by normalized cross-correlation (NCC).
- Register tag, Verify tag, manual tone and manual linear sweep, with the global settings.
- Simulated reader, PC tests and the `sirfa-sim` command line tool.
