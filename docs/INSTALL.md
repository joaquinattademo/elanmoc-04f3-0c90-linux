# Installation guide (Linux Mint / Ubuntu)

Verified on: **Linux Mint 22.3 Cinnamon** (Ubuntu 24.04 base), kernel 6.8,
with `libfprint-2-2 1:1.94.7+tod1` and `fprintd 1.94.3`.

Everything here is reversible. Nothing owned by `dpkg` is touched.

## 0. Check your device

```bash
lsusb | grep 04f3
```

You need `04f3:0c90` (or read `docs/TROUBLESHOOTING.md` for adapting to a
different ELAN PID).

## 1. Install build dependencies

```bash
sudo apt update
sudo apt install -y build-essential git meson ninja-build pkg-config \
  python3 libglib2.0-dev libgusb-dev libgirepository1.0-dev libusb-1.0-0-dev \
  libnss3-dev libssl-dev
```

## 2. Get the patch and build a patched libfprint

```bash
git clone https://github.com/mlintangmz2765/libfprint-elan-04f3-0c90.git ~/libfprint-elan-04f3-0c90
```

The repo ships `scripts/build.sh` which clones libfprint master, applies the
patch, and builds into `~/libfprint-src/build/` — **without touching the
system library**:

```bash
~/libfprint-elan-04f3-0c90/scripts/build.sh
```

## 3. Test the sensor before installing anything

This requires you physically at the laptop (you touch the sensor).

```bash
sudo ~/libfprint-elan-04f3-0c90/scripts/enroll.sh
```

- Pick the finger number shown in the prompt (e.g. `6` for right index) and
  press Enter.
- Touch the sensor **11 times** when prompted.

Then verify it:

```bash
sudo ~/libfprint-elan-04f3-0c90/scripts/identify.sh
```

Run it twice: once with the enrolled finger (must match), once with a
different finger (must **not** match).

> **If identify always succeeds even with a different finger, or if
> fprintd verify fails later — read `docs/TROUBLESHOOTING.md` first.**
> This sensor stores templates on-chip and cannot be cleared from Linux.

## 4. Install to a private prefix (not /usr, not /usr/local)

Only the `fprintd` service needs the patched library. Install it into
`/opt` so nothing else on the system is affected, then point just `fprintd`
at it via a systemd drop-in.

```bash
cd ~/libfprint-src
meson setup build-install . \
    --prefix=/opt/libfprint-elanmoc --libdir=lib \
    -Ddrivers=elanmoc -Ddoc=false -Dinstalled-tests=false -Dgtk-examples=false
ninja -C build-install
sudo ninja -C build-install install
```

> `-Ddrivers=elanmoc` keeps the build small and avoids pulling in OpenSSL.
> If you have *other* fingerprint hardware too, drop that option.

## 5. Point fprintd at the patched library

```bash
sudo mkdir -p /etc/systemd/system/fprintd.service.d
sudo tee /etc/systemd/system/fprintd.service.d/10-elanmoc.conf >/dev/null <<'EOF'
[Service]
Environment=LD_LIBRARY_PATH=/opt/libfprint-elanmoc/lib
EOF
sudo systemctl daemon-reload
sudo systemctl restart fprintd
```

Check that the daemon now sees the sensor:

```bash
fprintd-list "$USER"
```

If it still says `No devices available`, it is loading the distribution
library — look at `journalctl -u fprintd -n 40`.

## 6. Enable PAM (login, sudo, lock screen)

```bash
sudo pam-auth-update --enable fprintd
```

The profile inserts `pam_fprintd` as *sufficient*, so your password still
works as a fallback.

## 7. Enroll a finger with fprintd

**Pick a finger that has no other template on the chip.** See
`docs/TROUBLESHOOTING.md` for why this matters.

```bash
fprintd-enroll -f left-middle-finger
```

Then verify from a terminal **before logging out**:

```bash
fprintd-verify
sudo -k && sudo true
```

If `fprintd-verify` reports `verify-no-match`, read the troubleshooting doc —
do **not** just re-enroll the same finger.

## 8. Log in

Log out. The Cinnamon login screen should now offer fingerprint
authentication (usually a prompt that appears next to the password field).
Your enrolled finger works for login, sudo, and the lock screen.

## Undo (rollback)

```bash
sudo pam-auth-update --disable fprintd
sudo rm -rf /etc/systemd/system/fprintd.service.d/10-elanmoc.conf
sudo systemctl daemon-reload
sudo rm -rf /opt/libfprint-elanmoc
sudo systemctl restart fprintd
```

On-chip templates are **not** removed by this — Linux cannot delete them.
`fprintd` metadata lives in `/var/lib/fprint/<user>` and can be removed by
hand.

## What to expect after a system upgrade

An `apt upgrade` of `libfprint` does **not** overwrite `/opt`, so the setup
survives. If fingerprint login suddenly stops working, check
`journalctl -u fprintd -n 40` and confirm the drop-in is still present:

```bash
systemctl cat fprintd.service | grep LD_LIBRARY_PATH
```

Once your distribution ships libfprint with the `04f3:0c90` support (after
MR 641 lands upstream), remove this whole setup and use the packaged
library.
