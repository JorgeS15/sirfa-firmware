# Program of the board

The folder `board` runs the measurement logic of `core` on the SIRFA_MB board, with an STM32H7B3ZIT6Q. It needs three signals that come after rev 0.8 of the board: JACK_DET_N, PWR_HOLD and PWR_OFF ([power.md](power.md#onoff-switch)).

**Nothing here has run on hardware yet.** The code compiles for the MCU and its logic is tested on a PC with the simulated reader. The section [First start](#first-start) says what to check when the board exists.

## Organization

```
main.c                        start, watchdog, main loop
├─ screen.c                  joins the screen of `ui` to the module
│  ├─ display.c              LTDC, image and backlight
│  └─ touch.c                GT911
└─ measure.c                  timer interrupt: runs everything below
   ├─ console, reader (core)  protocol and measurements
   ├─ reader_hal.c            sirfa/hal.h for this board
   │  ├─ supply.c             DC jack or USB-C, limit of the charger
   │  ├─ expander.c           PCAL6416A: enables and power-good of the regulators
   │  ├─ synth_bus.c          ADF4371
   │  └─ analog.c             detectors and CC lines, ADC1 and ADC2
   ├─ power_switch.c           ON/OFF switch
   ├─ storage.c               sirfa/store.h for this board, and the settings
   │  ├─ nor_flash.c          MX25LM51245G
   │  └─ device_key.c         key of the profiles, random numbers
   └─ usb_serial.c            serial port for the PC
```

`clock.c`, `gpio.c`, `i2c_bus.c`, `interrupts.c`, `fatal.c` and `syscalls.c` are shared. Each `.h` in `board/include` says how to use its module. `pins.h` has every pin with the net name of the schematic.

There is no operating system. The program has two parts:

| Part | Runs in | Does |
|---|---|---|
| Measurement | TIM6 interrupt, lowest priority | Supplies, USB, commands, sweeps, memory |
| Main loop | `main()` | Touch and screen, feeds the watchdog |

After each turn, the measurement waits at least as long as the turn took. The main loop keeps half of the CPU, and STOP works while the reader compares profiles. The main loop takes `measure_lock()` before it touches anything of the measurement.

| Interrupt | Priority | |
|---|---|---|
| SysTick | 0 (highest) | Time limits of the ST library |
| OTG_HS | 1 | USB |
| TIM6 | 15 (lowest) | Measurement |

## Clocks

The 25 MHz oscillator feeds the three PLLs. `clock.c` has the values.

| Clock | Frequency |
|---|---|
| CPU, AXI, AHB | 280 MHz |
| APB buses / their timers | 140 / 280 MHz |
| ADC1 and ADC2 | 25 MHz |
| USB | 48 MHz |
| Pixels of the display | 25.3 MHz |
| External flash | 70 MHz |
| I2C1 | just below 400 kHz |
| BOOST_SYNC | 1 MHz |

## Memory

| Area | Use |
|---|---|
| Internal flash, 0x08000000 | Program |
| Internal flash, last 8 kB (0x081FE000) | Key of the profiles |
| DTCM, 128 kB | Stack, and the strip that LVGL draws (64 kB) |
| AXI SRAM, 1 MB | Variables, heap (32 kB), memory of LVGL (64 kB) and one image of the display (768 kB) |
| External flash, sectors 0 to 15999 | Profiles, one in each sector |
| External flash, sectors 16382 and 16383 | Two copies of the settings |

A full erase of the MCU also erases the key. The profiles in the external flash can then never be read again.

The settings are saved 2 seconds after the last change, when no measurement is running.

## Protections

- At start, the reset of the I/O expander turns every regulator off before anything else.
- The RF chain only turns on with the DC jack, or with a USB-C source that offers 3 A. It turns off if the jack is unplugged.
- `core` checks the power-good lines while the chain is on and turns it off if one fails.
- No line to the RF board is high while its supply is off. [power.md](power.md) has the domains, the order of the supplies and the faults.
- The watchdog restarts the MCU after 4 seconds if either part of the program stops. `fatal.c` turns the supplies off first when the CPU finds an error.

## USB

The reader is a virtual serial port (CDC), with the product name "SIRFA reader" and the unique ID of the MCU as serial number. It appears about 1 second after the start, because the charger uses the USB lines first to identify the source. While no program has the port open (DTR off), the reader discards its output.

The numbers of the USB device, VID 0xCAFE and PID 0x4001, come from the examples of TinyUSB. They are for development only.

## Libraries

CMake downloads them at the versions fixed in `board/CMakeLists.txt` and `ui/CMakeLists.txt`: the HAL driver and the device files of the STM32H7 (ST), CMSIS (Arm), TinyUSB and LVGL.

## First start

Use a current-limited supply. Turn the reader on before connecting the programmer ([why](power.md#what-only-the-hardware-can-prevent)). In this order:

1. The program starts: `SysTick` counts and the clock is right (BOOST_SYNC, PC8, gives 1 MHz).
2. The PC finds the serial port, and `HELLO` answers.
3. All the regulators are off, and `RF ON` turns them on one by one. A fault names the one that failed. Then do the [measurements of the supplies](power.md#to-measure-on-the-first-board).
4. The ADF4371 locks on a manual tone. Check the frequency and level at the output.
5. The external flash answers: `PROFILES` returns `slots=16000` (0 if the flash or the key failed), and a registered tag is still there after a power cycle.
6. The detectors give stable readings. Compare them with a known power.
7. The display shows Home without flicker or shifted lines, and the buttons answer where they are drawn. [screen.md](screen.md) has the values to confirm.
8. Turn the switch off with the RF chain on: the display stays on for about 1 second and the reader goes off.
9. Pull the DC jack during a sweep: the RF chain must turn off.

These values are estimates and need a measurement:

| Value | Where | Reason |
|---|---|---|
| 1 ms from CE to the first command of the ADF4371 | `synth_bus.c` | The datasheet gives no time |
| 0.66 V and 1.23 V at the CC lines | `supply.c` | Notes of the USB sheet |
| 0.5 s without RF after the jack is unplugged | `supply.c` | The change of supply has not been measured |
| 1 s until the reader appears on the USB | `usb_serial.c` | Longest detection time of the charger |
| Sample point of the external flash | `nor_flash.c` | Depends on the traces |
