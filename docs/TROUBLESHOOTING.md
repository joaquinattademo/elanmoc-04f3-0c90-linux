# Troubleshooting: `verify-no-match` and other failures

This is the part that took the most time to figure out, so it is documented
separately and thoroughly.

## The core problem: on-chip templates that Linux cannot delete

This sensor is **match-on-chip**. When you touch the reader:

1. The chip itself compares your finger against **every template stored on
   the chip** (up to 9 slots).
2. It returns *which slot matched*.
3. The driver reads that slot's user id and hands it to `fprintd`.
4. `fprintd` compares it against the prints it stored on disk.

The templates live **on the chip, not on disk**. That means:

- Wiping Windows **does not** remove Windows Hello templates.
- Factory test templates (found on new machines) stay forever.
- **Linux cannot clear them**: the vendor's `remove_all` (`40 ff 98`)
  times out and `delete` (`40 ff 13`) replies `40 ff` on this sensor.
  Only Windows Hello can clear on-chip storage.

## Symptom: `Verify result: verify-no-match (done)`

Enrollment succeeded, but verifying the same finger always fails.

### Why it happens

If the chip holds **more than one template for the same finger**, the chip
decides which one to match against. When it returns a template that was
enrolled by *someone else* (a factory template, a previous OS, an earlier
test enrollment), the user id does not match the print `fprintd` stored, so
`fprintd` reports `verify-no-match` — even though the sensor physically
matched your finger.

Concretely, a `04f3:0c90` with 8/9 slots occupied and a right-index that
kept failing had **three** right-index templates on the chip:
one from the factory, one from an earlier test, one from the failing
`fprintd` enrollment.

### The fix

**Enroll a finger that has no other template on the chip.**

- Left-middle, left-ring and left-little are good candidates on most
  machines.
- Do **not** just re-enroll the same finger — that adds another competing
  template and almost always fails again.

### How to see how many templates are on the chip

`fprintd` will not tell you. Talk to the chip directly:

```bash
gcc -o count tools/elanmoc_count.c $(pkg-config --cflags --libs libusb-1.0)
sudo systemctl stop fprintd
sudo ./count
sudo systemctl start fprintd
```

Output `40 08` means **8 of 9 slots are occupied**. A high count + a
failing finger almost always means the failing finger has competing
templates.

### Removing the local record of a failed finger

`fprintd-delete <finger>` may report `No fingerprints to delete` because
this driver advertises no `STORAGE_DELETE` feature. The on-chip template
stays anyway. You can at least remove the local disk record so it stops
showing up in `fprintd-list`:

```bash
fprintd-list "$USER"                       # shows enrolled fingers
sudo ls -la /var/lib/fprint/"$USER"/elanmoc/*/   # find the file
sudo rm -f /var/lib/fprint/"$USER"/elanmoc/*/7   # example: slot file "7"
fprintd-list "$USER"
```

This does **not** free the on-chip slot — nothing in Linux can.

## Symptom: `failed to claim device: ... already open`

Another process holds the sensor. `fprintd` is a D-Bus service; if a
previous session (e.g. a `sudo` PAM prompt) left it mid-operation, a fresh
request can collide. Restart the daemon:

```bash
sudo systemctl restart fprintd
```

## Symptom: `Open failed with error: device sent more data than requested`

Transient USB overflow, usually right after a PAM/`sudo` session or a raw
USB probe. Same fix — restart `fprintd`. It is not a persistent problem.

## Symptom: `No devices available` after installing

`fprintd` is loading the *distribution* libfprint, not the patched one.

Check the drop-in is present and the daemon logs:

```bash
systemctl cat fprintd.service | grep LD_LIBRARY_PATH
journalctl -u fprintd -n 40
```

Re-run step 5 of `INSTALL.md`.

## Symptom: enrolling works, but the pattern "finger-not-centered" repeats

Enrollment is 11 stages. The sensor rejects touches that are not centered.
Just keep touching — slow, centered presses. It completes after enough
good stages.

## PAM: sudo asks for the password instead of the fingerprint

`pam_fprintd` is configured as *sufficient*: it tries the fingerprint
first and falls back to the password. If the fingerprint **never** matches,
sudo will always fall through to the password — which is the
`verify-no-match` problem above, not a PAM problem. Fix the enrollment,
not PAM.

## I have a different ELAN PID (04f3:0cXX)

The upstream repo's README explains how to adapt the patch: apply the
optional `0002` patch for raw reply logging, check whether your sensor
answers `40 ff 73` and `43 21`, and use `ELANMOC_MODE` to find the right
set-mode value. Start there.
