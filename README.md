# Elan 04f3:0c90 fingerprint reader on Linux

Getting the Elan Microelectronics `04f3:0c90` (ELAN:ARM-M4) fingerprint reader to work on Linux Mint / Ubuntu. Tested on an ASUS Vivobook 15 running Linux Mint 22.3.

Stock `libfprint` doesn't support this sensor. You need the patch from the `mlintangmz2765/libfprint-elan-04f3-0c90` GitHub repository (also submitted upstream as libfprint MR 641 on GitLab).

This repo provides:
- A copy-paste install guide for Ubuntu/Mint (including PAM setup).
- A documented fix for the `verify-no-match` error (you will likely run into this).
- Raw USB diagnostic tools to check the on-chip template storage, since `fprintd` abstracts away what the hardware is actually doing.

## What you need to know

- **Driver logic:** The sensor uses the `elanmoc` protocol but deviates in a few places (requires set-mode `0x00`, 11 enroll steps, and ignores specific commands like `43 21`).
- **Kernel:** Pure userspace over `libusb`. No kernel modules needed.
- **Storage:** Match-on-chip with 9 hardware slots. Templates live entirely on the sensor, not your drive.
- **Clearing the chip:** You cannot currently clear the chip from Linux. `remove_all` (`40 ff 98`) times out, and `delete` (`40 ff 13`) fails. Right now, only Windows Hello can clear it.
- **The `verify-no-match` bug:** If the chip has multiple templates for the same finger (e.g., from factory testing or a previous OS), the hardware decides which one to match against. If `fprintd` expects a different internal ID, authentication fails. The workaround is to enroll a finger that has *never* been saved to the chip before.

## Repo layout

```text
README.md
docs/
  INSTALL.md           Full Ubuntu/Mint setup guide
  TROUBLESHOOTING.md   Fixes for verify-no-match and "already open" errors
tools/
  elanmoc_count.c      Read-only check for how many templates are on the chip
  elanmoc_clear.c      WIP: raw send remove_all
  elanmoc_wipe.c       WIP: driver init + remove_all
  elanmoc_delete.c     WIP: delete template by user ID
```

## Using the diagnostic tools

These tools talk directly to the chip over `libusb`, replicating the libfprint `elanmoc` init sequence. It's the only way to bypass `fprintd` and see what's actually occupying the hardware slots.

Compile and run:

```bash
gcc -o count elanmoc_count.c $(pkg-config --cflags --libs libusb-1.0)
sudo systemctl stop fprintd
sudo ./count
sudo systemctl start fprintd
```

If the output says `40 08`, it means 8 out of 9 slots are full. If the chip is full and your authentication is failing, you are probably hitting the phantom template issue. Read `docs/TROUBLESHOOTING.md` for the workaround.

## License and credits

- Tools are derived from `libfprint` (LGPL-2.1-or-later). The repo shares this license.
- Patch and protocol reverse-engineering by mlintangmz2765.
- [libfprint](https://gitlab.freedesktop.org/libfprint/libfprint) — the
  `elanmoc` driver this all builds on
