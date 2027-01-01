# Screen

The folder `ui` draws the 800 × 480 touch screen with [LVGL](https://lvgl.io) 9.6.1. It only knows the reader of `core`, so the same code runs in three places:

| Where | What moves the image and the touch |
|---|---|
| Board | `board/src/screen.c`, with `display.c` and `touch.c` |
| Web simulator | `sim/web/web.c` |
| PC test | `tests/test_ui.c` |

## Organization

```
ui.c              commands, following the reader, choice of the page
├─ pages.c        Home, Register, Verify, Manual control, Settings
├─ run_pages.c    measurement in progress and result
├─ dialogs.c      question, number pad, keyboard
├─ graph.c        response against frequency, up to two curves
├─ widgets.c      buttons, fields, colours
├─ setting_fields.c   the settings: text, unit, limits
├─ catalog.c      which slots of the memory have a profile
└─ strings.def    every text, in English and Portuguese
```

A touch only puts a command in a queue. `ui_poll()` takes the commands and calls the reader. Everything that uses the reader is therefore in one place, and `lv_timer_handler()` only draws. On the board, only `ui_poll()` holds the measurement lock.

A page is drawn again from the state of the reader when something changes. During a measurement, only the graph and the numbers change.

## Change something

- **A text:** `ui/src/strings.def`. Each line has the two languages.
- **A setting:** `ui/src/setting_fields.c`, after adding it to `settings_t` in `core`.
- **The letters:** `tools/make_fonts.py` makes the files of `ui/fonts` from the Inter typeface (SIL Open Font License, `ui/fonts/LICENSE.txt`). They only have the characters of the two languages.

Then look at the pages:

```
cmake --preset screen
cmake --build --preset screen
ctest --preset screen
```

The test uses the screen by touching its texts, checks that no text is cut or on top of another, and leaves a picture of each page in `build/screen/screens`.

## Display and touch on the board

The LTDC of the MCU reads one 16-bit image from the AXI SRAM, 61.6 times per second. LVGL draws strips of 40 lines in the DTCM, and `display.c` copies them to the image.

The touch controller GT911 shares the I2C1 bus with the I/O expander. `touch.c` asks it for news every 10 ms, and resets it if it stops answering.

| Value | Source |
|---|---|
| Pins | Schematic SIRFA_MB rev 0.16 and datasheet DS13195 |
| Brightness: more duty cycle, less light. DISP high turns the light on | Waveshare schematic of the module |
| Reset and address 0x5D of the touch controller | GT911 datasheet, page 10 |
| Touch registers | GT911 Programming Guide, Rev. 10 |
| Pixel clock, porches and pulses | **To confirm.** Typical values of the ST7262 (datasheet V0.3, section 7.3.4) |
| Clock edge at which the panel reads the data | **To confirm.** Examples of Waveshare for another display |

The documents of the module do not name the controller of its panel. The ST7262 is in the documents of another 4.3 inch, 800 × 480 display of Waveshare.
