# Memory of the tag profiles

Each profile takes one sector of 4 kB of the external flash (MX25LM51245G, 64 MB). The largest profile, with 2001 points, takes 4094 bytes. The flash has 16384 sectors. The simulated reader uses 16000 for profiles and leaves 384 (1.5 MB) for settings, calibration and images. The board can use the same split.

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

The STM32H7B3 has two blocks for AES. CRYP supports AES-GCM. OTFDEC decrypts the external memory in real time, but with AES-128 in counter mode, which does not detect changes. That is why the profiles use CRYP. The simulated reader uses a software AES-256-GCM with a public key.

What it does not cover:

- An old copy of a sector, written back to the same slot, is accepted.
- `PROFILE` sends the profile to the PC without encryption.
- The place of the key on the board is not decided yet, and the protection is only as good as that place. Proposal: keep it wrapped by the STSAFE-A110, as a local envelope (datasheet DS13039, section 3.2). The key of the envelope never leaves that chip. The STM32 still has to hold the two host keys that pair it with the STSAFE-A110, and the unwrapped key while it runs, so its own memory must be protected too.
- The report also plans signed profiles. A profile of 2001 points leaves 2 bytes free in the sector, so a signature would need another sector or fewer points.
