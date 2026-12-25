# Memory of the tag profiles

Each profile takes one sector of 4 kB of the external flash (MX25LM51245G, 64 MB). The largest profile, with 2001 points, takes 4094 bytes. The flash has 16384 sectors. The first 16000 are for profiles. The last two hold the settings, and the rest is free.

| Offset | Size | Content | Encrypted |
|---|---|---|---|
| 0 | 4 | `SRFP` | no |
| 4 | 1 | Format version, 1 | no |
| 5 | 1 | Number of sweeps averaged | no |
| 6 | 2 | Number of points, n | no |
| 8 | 12 | Nonce, random, new in each save | no |
| 20 | 24 | Name | yes |
| 44 | 12 | Unique ID of the reader | yes |
| 56 | 8 | Start frequency, Hz | yes |
| 64 | 8 | Step, Hz | yes |
| 72 | 2 | TX level, 0.01 dBm (-32768 = made without the TX AGC) | yes |
| 74 | 2 | Conversions averaged at each point | yes |
| 76 | 2 n | Response of each point, 0.01 dB (-32768 = no reading) | yes |
| 76 + 2 n | 16 | AES-GCM tag | |

Numbers are little endian.

## Encryption

AES-GCM encrypts the profile and also detects any change to it. The tag covers the first 8 bytes and the number of the slot too, so a profile copied to another slot is refused. A profile from the flash of another reader is also refused, if each reader has its own key.

The code is AES-256-GCM in software (`core/src/aes_gcm.c`), the same on the board and on the PC, and it is checked against OpenSSL. The simulated reader uses a public key.

The STM32H7B3 also has two blocks for AES. CRYP supports AES-GCM and can replace the software later, which would make Identify faster with many profiles. OTFDEC decrypts the external memory in real time, but with AES-128 in counter mode, which does not detect changes, so it does not fit.

## Key

Each reader makes its own key on the first start, with the random number generator of the MCU, and keeps it in the last sector of the internal flash. It is made only if that sector is blank. If the sector has damaged data, the reader offers no slots instead of making another key, because a new key would make the stored profiles unreadable for good.

With the read protection of the MCU (RDP) at level 0, as it is during development, anyone with a debugger can read the key. A product needs that protection on.

Proposal for later: keep the key wrapped by the STSAFE-A110, as a local envelope (datasheet DS13039, section 3.2). The key of the envelope never leaves that chip. The STM32 still has to hold the two host keys that pair it with the STSAFE-A110, and the unwrapped key while it runs, so its own memory must be protected too.

What it does not cover:

- An old copy of a sector, written back to the same slot, is accepted.
- `PROFILE` sends the profile to the PC without encryption.
- The report also plans signed profiles. A profile of 2001 points leaves 2 bytes free in the sector, so a signature would need another sector or fewer points.

## Settings

The settings use 80 bytes with a version, a sequence number and a CRC-32, without encryption. Two copies take turns, so a power failure while saving leaves the previous one. A damaged copy, or one of another version, is ignored, and without a good copy the reader uses the default settings.
