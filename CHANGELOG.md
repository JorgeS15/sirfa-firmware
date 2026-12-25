# Changelog

## [0.1.0] - 2026-12-25

### Added
- Measurement logic, independent of the hardware: ADF4371 frequency plan and registers, HMC425A codes, AD8318 conversion, sweep with TX and RX level control.
- Power sequence and states of the RF chain (off, powering, ready, emitting, fault).
- Tag profiles with a checked storage format, and comparison by normalized cross-correlation (NCC).
- Register tag, Verify tag, manual tone and manual linear sweep, with the global settings.
- Simulated reader, PC tests and the `sirfa-sim` command line tool.
