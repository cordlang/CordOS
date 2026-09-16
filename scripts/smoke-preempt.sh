#!/bin/bash
# Fase 14: prove preempt ON and PS/2 handlers ready under QEMU (serial).
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="${HOME}/opt/cross64/bin:${PATH}"

if ! command -v qemu-system-x86_64 >/dev/null; then
  echo "NO_QEMU"
  exit 2
fi

make -C "$(pwd)" out/cordos.bin ARCH=x86_64
python3 tools/gen_asset_placeholders.py >/dev/null 2>&1 || true

mkdir -p out/smokeiso/boot/grub
cp -f out/cordos.bin out/smokeiso/boot/cordos.bin
cp -f scripts/grub-serial.cfg out/smokeiso/boot/grub/grub.cfg
grub-mkrescue -o out/smoke-preempt.iso out/smokeiso -- -volid CORDOS \
  >/tmp/grub-preempt.log 2>&1

rm -f /tmp/cordos-preempt.log
set +e
timeout 18 qemu-system-x86_64 -m 256 -cdrom out/smoke-preempt.iso -boot order=d \
  -serial file:/tmp/cordos-preempt.log -display none -no-reboot
set -e
cp -f /tmp/cordos-preempt.log out/serial-preempt.log

echo "=== preempt serial ==="
grep -E 'scheduler: preempt|phase14:|mouse: ps/2|VMM64.*NXE|CordOS boot' \
  out/serial-preempt.log | head -40 || true

if ! grep -q 'scheduler: preempt ON' out/serial-preempt.log; then
  echo "FAIL: preempt ON missing"
  exit 1
fi
if ! grep -q 'phase14: preempt+ps2 ready' out/serial-preempt.log; then
  echo "FAIL: phase14 ready missing"
  exit 1
fi
if ! grep -q 'handlers=ok' out/serial-preempt.log; then
  echo "FAIL: phase14 handlers line missing"
  exit 1
fi
if ! grep -q 'NXE OK' out/serial-preempt.log; then
  echo "FAIL: NXE not enabled"
  exit 1
fi

echo "PASS: preempt ON + PS/2 handlers + NXE (QEMU serial)"
echo "NOTE: mouse init log may precede serial_init; phase14 counters prove IRQ path."
echo "NOTE: confirm teclado/ratón interactivo also on VirtualBox when available."
exit 0
