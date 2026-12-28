#!/bin/bash
# Headless smoke: serial GRUB so QEMU -display none actually reaches kmain.
set -euo pipefail
cd "$(dirname "$0")/.."
python3 scripts/mkfat16.py out/usb.img
if ! command -v qemu-system-x86_64 >/dev/null; then
  echo "NO_QEMU"
  exit 2
fi
mkdir -p out/smokeiso/boot/grub
cp -f out/cordos.bin out/smokeiso/boot/cordos.bin
cp -f scripts/grub-serial.cfg out/smokeiso/boot/grub/grub.cfg
grub-mkrescue -o out/smoke.iso out/smokeiso -- -volid CORDOS >/tmp/grub-smoke.log 2>&1
rm -f /tmp/cordos-serial.log
set +e
timeout 22 qemu-system-x86_64 -m 256 -cdrom out/smoke.iso -boot order=d \
  -audiodev none,id=snd -device AC97,audiodev=snd \
  -device usb-ehci,id=ehci \
  -drive if=none,id=stick,format=raw,file=out/usb.img \
  -device usb-storage,drive=stick,bus=ehci.0 \
  -serial file:/tmp/cordos-serial.log -display none -no-reboot
echo "QEMU_EXIT:$?"
set -e
cp -f /tmp/cordos-serial.log out/serial-usb.log 2>/dev/null || true
if [[ ! -s /tmp/cordos-serial.log ]]; then
  echo "NO_SERIAL"
  ls -l /tmp/cordos-serial.log out/smoke.iso || true
  exit 1
fi
echo "=== serial (usb/audio/msc/camera) ==="
grep -E 'msc:|audio:|usb:|camera:|CordOS boot' /tmp/cordos-serial.log | head -60
echo "=== bytes $(wc -c < /tmp/cordos-serial.log) ==="
