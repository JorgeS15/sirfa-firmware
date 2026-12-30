# Power domains

The RF board is off most of the time, while the MCU of the motherboard stays on. This page lists every signal between the two, what the program does so that no signal feeds a circuit without supply, and what only the hardware can prevent.

The nets come from the schematics SIRFA_MB rev 0.9 and SIRFA_RF rev 0.29, and the limits from the datasheet of each part. **Nothing here has been measured yet.**

## Domains

| Domain | Regulator | On |
|---|---|---|
| +3V3_D: MCU, flash, I/O expander, STSAFE, display | TPS63021 | With the ON/OFF switch, or while the MCU holds PWR_HOLD high |
| +3V3_AUX: USB mux, input limit | MCP1703A | With the DC jack or USB, even with the switch off |
| VBUCK, 3.9 V | TPS63020 | RF chain on |
| VBOOST, 6.6 V | LTC3122 | RF chain on |
| 3V3_SYN, 3V3_CTRL | LDO1, LDO2, from VBUCK | RF chain on |
| -2V5 | LTC1983 and LDO3, from VBUCK | RF chain on |
| 5V_VCO, 5V_DET, 6V_AMP | LDO4, LDO5, LDO6, from VBOOST | RF chain on |

Pull-down resistors keep every enable line low while the MCU is without supply, in reset or not programmed.

## Signals between domains

| Signal | From / to | Limit with the supply off | What keeps it safe |
|---|---|---|---|
| SYN_CE, CS, SCLK, SDIO | MCU / ADF4371, 3V3_SYN | Supply + 0.3 V | Low while 3V3_SYN is off. CE and CS go high after its power-good |
| TX_ATT1-6, RX_ATT1-6 | MCU / HMC425A, 3V3_CTRL | Supply + 0.5 V | Low while 3V3_CTRL is off. 100 ohm in series |
| FILT_SEL | MCU / ADRF5019, 3V3_CTRL | Supply + 0.3 V, 3 mA | Low while 3V3_CTRL is off. 1 kohm in series, as the datasheet asks, and 10 kohm pull-down on the side of the MCU |
| DET_x_EN | I/O expander / AD8318, 5V_DET | Supply | Low while 5V_DET is off. 10 kohm pull-down |
| SYN_MUXOUT, DET_x_VOUT, DET_x_TEMP | RF board / MCU | Does not apply: the MCU is on whenever the RF board is | Inputs of the MCU |
| LDO1, 2, 4, 5 and 6_PG | Regulators / I/O expander | Does not apply | Open-drain, 100 kohm pull-up to the enable line of the same regulator |
| LDO3_PG, BUCK_PG | Regulators / I/O expander, MCU | 22 V (LT3093), 7 V (TPS63020) | Open-drain, 100 kohm pull-up to +3V3_D |
| BOOST_SYNC | MCU / LTC3122, VSYS | 6 V | The LTC3122 has supply whenever the MCU has |
| JACK_DET_N, PWR_OFF | MOSFETs / MCU | Does not apply | Pull-ups to +3V3_D: no voltage while the MCU is off |
| ILIM_x, USB_CCx | +3V3_AUX or USB / MCU | 4.0 V on FT pins | Resistors in series: 5.6 kohm or more |

## Turning on

Each step waits for the power-good line of the one before. BOOST and the charge pump have no such line and wait 5 ms.

1. VBUCK, VBOOST
2. 3V3_SYN, 3V3_CTRL
3. 5V_VCO, 5V_DET
4. Charge pump, -2V5. The ADRF5019 asks for its negative supply after the positive one.
5. CE and SPI of the ADF4371, and its lock
6. Detectors
7. 6V_AMP, with the attenuators at maximum

The power-good output of the LT3045 does not work while the regulator is off, so its pull-up goes to the enable line and the signal is low until the regulator turns on. The pull-up rises together with the enable, before the output has any voltage, so the program ignores the signal for the first 1 ms. A low signal with the regulator off also says nothing about a voltage on its output.

## Turning off

1. CE low, which ends the RF signal. SPI, attenuator and FILT_SEL lines low.
2. Detectors, 6V_AMP, -2V5, 5V_DET, 5V_VCO and VBOOST off.
3. 1.2 s without anything else. A new start waits too.
4. 3V3_CTRL, 3V3_SYN and VBUCK off.

The wait is for the ADF4371: VCC_VCO may never be more than 2.8 V above the 3.3 V supplies. With no other load, the 153 kohm of the LDO4 divider discharge the 11 uF of 5V_VCO from 5 V to 2.8 V in 0.98 s.

## Faults

| Event | Response |
|---|---|
| Power-good missing after 100 ms, or lost later | The failed supply goes off at once, the others in the order above. The chain stays off until the user confirms |
| Jack unplugged, or USB source below 3 A | Same order, same confirmation |
| ADF4371 without lock | Same order, same confirmation |
| I/O expander does not answer | It counts as power-good lost. The reset of the expander turns the regulators off |
| Error of the CPU (`fatal.c`) | All the lines to the RF board low, VBOOST off, VBUCK off 1.2 s later, restart by the watchdog |
| Program stopped | The watchdog restarts the MCU after 4 s, and the pull-downs turn VBUCK and VBOOST off |

In the last case all the supplies fall together and nothing controls the order.

## ON/OFF switch

The switch does not cut +3V3_D by itself. Two diodes (BAT54C) join the switch and PWR_HOLD (PC9) at the enable pin of the regulator, and a MOSFET (BSS138) tells the MCU on PWR_OFF (PA10) that the switch is off. The MCU then:

1. stops the measurement and turns the RF chain off in the order above, which takes 1.2 s
2. saves the settings, if they changed
3. sets PWR_HOLD low, and +3V3_D goes off

If the program stops, the restart by the watchdog releases PWR_HOLD.

## DC jack

A MOSFET (BSS138) inverts JACK_DET. Its output, JACK_DET_N (PD7), has the pull-up at +3V3_D, so the jack cannot feed the MCU while the reader is off.

JACK_DET also moves the USB data lines from the charger to the MCU, even with the reader off. This stays: the charger would otherwise identify a PC on the USB and could limit the input to 500 mA.

## What only the hardware can prevent

- **Programmer with the reader off.** SWDIO and SWCLK accept up to 4.0 V without supply, but the datasheet of the MCU requires all its supply pins to be powered. NRST also goes to the external flash, which only accepts its supply + 0.5 V, and pin 1 of J3 is +3V3_D itself. Turn the reader on before connecting the programmer, and disconnect it before turning the reader off.
- **PC and DC jack connected with the reader off.** The USB data lines reach the MCU without supply. Their level stays below the 4.0 V limit of the pins.
- **Jack unplugged with the RF chain on.** Without a battery or USB, the energy ends before the 1.2 s. 3V3_SYN can fall before 5V_VCO and pass the 2.8 V limit of the ADF4371. Turn the RF chain off first.
- **A supply fed from outside.** No line shows the MCU a voltage on a regulator that is off.

## To measure on the first board

With the RF chain off and the MCU on:

1. The voltage of each supply of the RF board. Any voltage that stays shows a path through a signal.
2. The lines of the first table that must be low.

With an oscilloscope, while the chain turns off:

3. 5V_VCO minus 3V3_SYN: never above 2.8 V. Repeat with the ON/OFF switch and with the jack unplugged.
4. The time that 5V_VCO really takes to fall, to shorten the 1.2 s (`VCO_DISCHARGE_US` in `rf_chain.c`).
