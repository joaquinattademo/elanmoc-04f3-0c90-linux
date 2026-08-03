# ELAN 04f3:0c90 fingerprint reader on Linux

Everything needed to get the **Elan Microelectronics `04f3:0c90` (ELAN:ARM-M4)**
fingerprint reader working on **Linux Mint / Ubuntu** — verified on an
**ASUS Vivobook 15** running Linux Mint 22.3 (Cinnamon).

This sensor is not supported by stock `libfprint`. It needs the community
patch in [`mlintangmz2765/libfprint-elan-04f3-0c90`](https://github.com/mlintangmz2765/libfprint-elan-04f3-0c90)
(the same patch was submitted upstream as
[libfprint MR 641](https://gitlab.freedesktop.org/libfprint/libfprint/-/merge_requests/641)).

This repository adds what the patch alone does not explain:

- a **step-by-step, copy-paste installation guide** for Mint/Ubuntu, including
  PAM and login setup
- the **troubleshooting for `verify-no-match`**, the single most confusing
  failure you will hit with this sensor
- **raw USB diagnostic tools** (in [`tools/`](tools/)) to inspect the
  on-chip template storage, because `fprintd` hides what is really going on

## Quick summary of findings

| Topic | Finding |
|---|---|
| Driver | `04f3:0c90` speaks the `elanmoc` protocol but deviates in 5 ways; needs the patch (set-mode `0x00`, 11 enroll steps, no `43 21`, `40 ff 12`, `40 ff 03`) |
| Kernel | No kernel module needed. Pure userspace via `libusb`. |
| Storage | Match-on-chip sensor with **9 on-chip slots**. Templates live on the chip, not on disk. |
| **Clearing** | **The chip cannot be cleared from Linux.** `remove_all` (`40 ff 98`) times out, `delete` (`40 ff 13`) replies `40 ff`. Only Windows Hello can clear it. |
| **verify-no-match** | Caused by multiple templates for the *same finger* on the chip (factory leftovers, prior OS enrolls). The chip decides which one to match against; `fprintd` then sees a user id that does not match its stored print. |
| **Workaround** | Enroll a finger that has **no other template** on the chip. Do not re-enroll a finger that previously failed. |

## Repository layout

```
README.md              this guide
docs/
  INSTALL.md           full copy-paste install for Mint/Ubuntu
  TROUBLESHOOTING.md   verify-no-match, "already open", common errors
tools/
  elanmoc_count.c      read-only: report how many templates are on the chip
  elanmoc_clear.c      raw send remove_all + enrolled count (early prototype)
  elanmoc_wipe.c       full driver-init sequence then remove_all
  elanmoc_delete.c     delete a template by user id (vendor command)
```

## Getting started

Head to **[docs/INSTALL.md](docs/INSTALL.md)** for the full installation.

If your sensor enrolled fine but **verify returns `verify-no-match`**, read
**[docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)** first — that is the
one that trips everyone up.

## Tools

The tools talk to the chip directly over `libusb` and mirror the exact
command sequences from libfprint's `elanmoc` driver. They are the only way
to see how many templates are actually stored on the chip:

```bash
gcc -o count elanmoc_count.c $(pkg-config --cflags --libs libusb-1.0)
sudo systemctl stop fprintd
sudo ./count
sudo systemctl start fprintd
```

Output `40 08` means **8 of 9 slots are occupied**. If that count is high
and you have failing fingers, the chip is full of templates Linux cannot
delete — see the troubleshooting doc.

## License

The C tools are derived from the protocol implementation in
[libfprint](https://gitlab.freedesktop.org/libfprint/libfprint), which is
**LGPL-2.1-or-later**. This repository is therefore also **LGPL-2.1-or-later**.

The installation guide and this documentation are released under the same
terms.

## Credits

- [mlintangmz2765](https://github.com/mlintangmz2765) — reverse-engineered
  the protocol differences and wrote the `04f3:0c90` patch
- [libfprint](https://gitlab.freedesktop.org/libfprint/libfprint) — the
  `elanmoc` driver this all builds on
