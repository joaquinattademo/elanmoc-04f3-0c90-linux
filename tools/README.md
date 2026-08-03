# Tools: talk to the chip directly

`fprintd` hides what is really happening on the sensor. These small `libusb`
programs send the same commands libfprint's `elanmoc` driver uses, so you
can inspect the on-chip template storage yourself.

All of them need `libusb-1.0` headers:

```bash
sudo apt install -y libusb-1.0-0-dev
```

Build any tool like this:

```bash
gcc -o <name> <name>.c $(pkg-config --cflags --libs libusb-1.0)
```

**Always run them with `fprintd` stopped** so the daemon does not contend
for the device:

```bash
sudo systemctl stop fprintd
sudo ./<tool>
sudo systemctl start fprintd
```

These tools reset the USB device as part of initialization (same as the
driver's `open`), which can make a running `fprintd` session angry — hence
stopping it first.

## `elanmoc_count.c` — how many templates are on the chip (read-only)

The most useful tool. Reports the enrolled-template count:

```
$ sudo ./count
enrolled count: 40 08 (hex; byte1 = number of templates, 9 max)
```

`40 08` = 8 of 9 slots occupied. High count + failing finger = the chip is
full of templates Linux cannot delete (see `docs/TROUBLESHOOTING.md`).

## `elanmoc_wipe.c` — full driver init, then attempt remove_all

Runs the exact `dev_init` sequence from the driver (calibration wait until
`0x03`, set mode, firmware version, dimensions, enrolled count) and then
sends the vendor `remove_all` command (`40 ff 98`).

**On `04f3:0c90` this command times out** — the chip does not accept it.
That is a documented negative result; the tool exists so you can confirm
it on your own unit.

## `elanmoc_delete.c` — delete a template by user id

Sends the vendor delete command (`40 ff 13`) with a specific user id:

```bash
sudo ./elanmoc_delete "FP1-20260802-7-8665C0E3-root"
```

**On `04f3:0c90` this replies `40 ff` (error)** — delete is not accepted
either. Again, a documented negative result.

## `elanmoc_clear.c` — first prototype (remove_all + count)

Early prototype that resets the device, claims the interface, sets mode,
then sends `remove_all`. Superseded by `elanmoc_wipe.c` (which waits for
calibration correctly); kept for reference.

## Interpretation of replies

All these commands reply with a 2-byte header where byte 0 is `0x40` and
byte 1 is a status:

| Reply | Meaning |
|---|---|
| `40 00` | OK / success |
| `40 03` | ready (calibration) |
| `40 ff` | error (command rejected / not supported) |
| `40 07` / `40 08` etc. | enrolled count on the `40 ff 04` command |

## Why the raw protocol matches the driver

The commands and endpoints come straight from
`libfprint/libfprint/drivers/elanmoc/elanmoc.c` and `elanmoc.h`:

- EP `0x01` OUT = commands, EP `0x83` IN = replies to immediate commands
- `40 ff 00` calibration status, `40 ff 14 <mode>` set mode,
  `40 ff 04` enrolled count, `40 ff 98` remove all, `40 ff 13` delete
- The `wait-ready` loop retries calibration until byte 1 == `0x03`
