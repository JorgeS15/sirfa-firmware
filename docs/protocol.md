# Serial protocol, version 1

The PC and the reader exchange lines of ASCII text that end in `\n`. The reader ignores `\r`. A line from the PC has at most 127 characters. On the board the link is the USB serial port, where the baud rate does not matter. `sirfa-sim serve` speaks the same protocol on stdin and stdout.

Every command gets one reply, `OK` or `ERR`. Lines that start with `*` are events. They can come at any time, also between a command and its reply. Send the next command only after the reply to the last one.

Programs must ignore events they do not know and extra fields at the end of a line, because later versions may add them. A change that breaks this document changes the protocol number in `HELLO`.

## Commands

| Command | Reply or effect |
|---|---|
| `HELLO` | `OK protocol=1 firmware=<version> reader=<24 hex digits> simulated=<0 or 1> point_us=<us> sample_ns=<ns>`. An `*RF` event follows |
| `STATUS` | `OK rf=<state> fault=<fault> rail=<rail> task=<task> result=<result> points=<done> total=<all> sweep=<number> sweeps=<all>` |
| `RF ON` | Starts the power sequence. `*RF` tells when it is ready |
| `RF OFF` | Stops the measurement and turns the RF chain off |
| `RF CONFIRM` | Clears a fault. The RF chain stays off |
| `STOP` | Stops the measurement or the list that is being sent |
| `REGISTER <name>` | Measures a tag, in `register_sweeps` sweeps, and saves the mean. The name has 1 to 23 characters and can have spaces |
| `IDENTIFY` | Measures a tag once, in `verify_sweeps` sweeps over the range of Register, and looks for it in all the profiles |
| `VERIFY <slot>` | Measures a tag, in `verify_sweeps` sweeps, and compares the mean with a profile |
| `TONE <output> <hz>` | One frequency, until `STOP` |
| `SWEEP <output> <start_hz> <stop_hz> <step_hz> <dwell_us>` | Linear sweep, not saved. The dwell time only counts on RF8, RF16 and RF32 |
| `PROFILES` | `OK slots=<slots>`, one `*PROFILE` or `*DAMAGED` for each used slot, and `*END` |
| `PROFILE <slot>` | `OK slot=<slot> points=<n> start_hz=<hz> step_hz=<hz> sweeps=<n>`, one `*DATA` for each point, and `*END` |
| `DELETE <slot>` | Deletes a profile |
| `GET` | `OK` and all the settings, as `key=value` |
| `SET <key> <value> [<key> <value> ...]` | Changes settings, all or none |

Commands are in capital letters. Frequencies are whole numbers in Hz. Slots count from 0, and `PROFILES` tells how many there are.

| Output | Range | Grid |
|---|---|---|
| `TX` | 4 to 8 GHz | 10 kHz |
| `RF8` | 62.5 MHz to 8 GHz | 10 kHz |
| `RF16` | 8 to 16 GHz | 20 kHz |
| `RF32` | 16 to 32 GHz | 40 kHz |

The start and the step must be multiples of the grid, and a sweep has at most 2001 points. Below 4 GHz some tones off the grid also work.

| Error | Meaning |
|---|---|
| `ERR arg` | An argument is missing, wrong or out of range |
| `ERR state` | Not possible now: the RF chain is not ready, or something is still running |
| `ERR data` | The slot has no intact profile, or the memory failed |
| `ERR unknown` | The command does not exist |

## Events

| Event | Meaning |
|---|---|
| `*RF <state> <fault> <rail>` | The RF chain changed state |
| `*START <task> <total> <start_hz> <step_hz> <output> <sweeps>` | A measurement started, from the PC or on the screen. `total` is the number of points of one sweep |
| `*POINT <index> <hz> <tx_dbm> <reflected_dbm> <rx_dbm> <response_db> <flags> <sweep>` | One point. The index starts again in each sweep, and sweeps count from 1. Without a reading, the four levels are `nan` |
| `*DONE <task> <result>` | The measurement ended. `register done` adds `slot=<slot>`. `verify pass` and `verify fail` add `ncc=<value> compared=<points>`. `identify pass`, `fail` and `ambiguous` add `slot=<best> ncc=<value> second_slot=<slot or -1> second_ncc=<value> compared=<profiles> skipped=<profiles>` |
| `*PROFILE <slot> <points> <start_hz> <step_hz> <this or other> <name>` | A stored profile, made by this reader or by another one |
| `*DAMAGED <slot>` | The slot has a profile that is damaged or was changed. It can only be deleted |
| `*DATA <index> <hz> <response_db or nan>` | One point of a stored profile |
| `*END` | End of the list |

If the PC does not read fast enough, `*POINT` events are lost and the index skips. The profile is complete in the reader and `PROFILE <slot>` gives all its points. If the RF chain changes state several times meanwhile, only the last state is sent. The other events are not lost.

`response_db` is `rx_dbm` minus `tx_dbm`. It includes the gain of the RX chain and there is no calibration yet, so it is a relative magnitude.

## Identify

The tag is measured once and the RF output goes silent. Then the reader compares the measurement with one profile at a time, so there are no events between the last `*POINT` and `*DONE`. The pause grows with the number of profiles and `STOP` works during it.

Only profiles with the `start_hz`, the `step_hz` and the number of points of the settings are compared. The other profiles, the damaged ones and those with too few points in common are counted in `skipped`.

- `pass`: the best profile reaches `verify_threshold` and is at least `identify_margin` above the second one. `slot` is the tag.
- `ambiguous`: the best profile reaches the threshold, but the second one is closer than the margin.
- `fail`: no profile reaches the threshold.
- `no_profiles`: there was no profile to compare with.

## Expected time

`point_us` is the typical time of a point without the readings, and `sample_ns` the time of one reading.

- TX: sweeps × points × (`point_us` + readings × `sample_ns` / 1000), in microseconds
- RF8, RF16 and RF32: points × (`point_us` + dwell time)

Register uses `register_sweeps` and `register_samples`. Verify uses `verify_sweeps`, `verify_samples` and the points of the profile. Identify uses the same two settings and the points of Register, without the time to compare. `SWEEP` is one sweep with `register_samples`.

## Words

| Field | Values |
|---|---|
| State | `off`, `powering`, `ready`, `emitting`, `fault` |
| Fault | `none`, `supply`, `rail`, `lock` |
| Rail | `none`, `buck`, `ldo1`, `ldo2`, `ldo3`, `ldo4`, `ldo5`, `ldo6` |
| Task | `none`, `register`, `verify`, `tone`, `sweep`, `identify` |
| Result | `none`, `done`, `pass`, `fail`, `no_data`, `stopped`, `rf_fault`, `lock_lost`, `not_saved`, `ambiguous`, `no_profiles` |

`no_data` means that fewer than `min_usable_pct` of the points could be used. `not_saved` means that the memory is full or failed.

The flags of a point are the sum of:

| Value | Meaning |
|---|---|
| 1 | The synthesizer locked |
| 2 | No lock after two attempts |
| 4 | TX level outside the window of the AGC |
| 8 | RX level outside the window of the AGC |
| 16 | A detector is outside its specified range. The point is not used in profiles |

## Settings

`start_hz`, `stop_hz`, `step_hz`, `register_samples`, `register_sweeps` (1 to 10), `verify_threshold`, `verify_samples`, `verify_sweeps` (1 to 10), `min_usable_pct` (50 to 100), `tx_target_dbm` (-20 to 13), `rx_target_dbm` (-55 to -5), `rf_idle_minutes` (0 to 60, 0 keeps the RF chain on), `brightness_pct` (5 to 100), `tx_agc`, `tx_att_db`, `rx_agc`, `rx_att_db`, `language`, `identify_margin` (0 to 1, 0 turns the check off), `privacy`

With `tx_agc` at 1, the TX attenuator follows the detector to reach `tx_target_dbm` at the antenna. At 0 it stays at `tx_att_db` (6.5 to 31.5 dB, steps of 0.5) and the level changes with the frequency. `rx_agc`, `rx_target_dbm` and `rx_att_db` (0 to 63 dB, steps of 1) do the same for RX. `tx_dbm` in `*POINT` is always the measured level. `language` is the one of the screen: 0 for English and 1 for Portuguese. `privacy` at 1 hides the responses on the screen only: the events and `PROFILE` do not change.

The reader saves them in the external flash 2 seconds after the last change, when no measurement is running, and keeps them after a restart. The simulated reader starts with the defaults.

## Example

```
> HELLO
< OK protocol=1 firmware=0.10.2 reader=000000000000000000000000 simulated=1 point_us=3275 sample_ns=1000
< *RF off none none
> RF ON
< OK
< *RF powering none none
< *RF ready none none
> REGISTER Tag 1
< OK
< *START register 401 4000000000 10000000 TX 3
< *RF emitting none none
< *POINT 0 4000000000 12.99 3.01 -19.04 -32.03 1 1
  ...
< *DONE register done slot=0
< *RF ready none none
```
