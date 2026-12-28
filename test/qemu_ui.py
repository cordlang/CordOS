"""Boot a disposable Spanish live session and retain screenshots for review."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import time

from PIL import Image

out = Path("out/qemu-ui")
out.mkdir(parents=True, exist_ok=True)
log = out / "serial.log"
log.write_text("")


def monitor(command):
    vm.stdin.write(command + "\n")
    vm.stdin.flush()


def wait_for(marker):
    for _ in range(300):
        if vm.poll() is not None:
            break
        if marker in log.read_bytes():
            return
        time.sleep(.1)
    raise RuntimeError(f"Missing {marker!r}, see {log}")


def screen(name, keys=""):
    for key in keys.split():
        monitor("sendkey " + key + " 60")
        time.sleep(.2)
    time.sleep(1)
    path = out / (name + ".png")
    path.unlink(missing_ok=True)
    monitor(f"screendump {path} -f png")
    for _ in range(50):
        time.sleep(.1)
        if path.exists() and path.read_bytes().endswith(b"IEND\xaeB`\x82"):
            break
    with Image.open(path) as image:
        if image.size != (640, 480) or image.convert("RGB").getbbox() is None:
            raise RuntimeError(f"Wrong mode or black frame at {name}")


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp) / "iso"
    grub = root / "boot/grub"
    grub.mkdir(parents=True)
    (root / "boot/cordos.bin").write_bytes(Path("out/cordos.bin").read_bytes())
    (grub / "grub.cfg").write_text("""set timeout=0
insmod all_video
set gfxmode=640x480x32
set gfxpayload=keep
terminal_output gfxterm
menuentry CordOS {
 multiboot2 /boot/cordos.bin gfx=640x480
 boot
}
""")
    iso = Path(tmp) / "live.iso"
    subprocess.run([*shlex.split(os.getenv("GRUB_MKRESCUE", "grub-mkrescue")),
                    "-o", iso, root], check=True)
    with subprocess.Popen([
        *shlex.split(os.getenv("QEMU", "qemu-system-x86_64")),
        "-m", "512", "-boot", "d", "-cdrom", iso, "-vga", "std",
        "-display", "none", "-serial", f"file:{log}", "-monitor", "stdio",
        "-no-reboot", "-nic", "none"
    ], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True) as vm:
        try:
            wait_for(b"phase14: preempt+ps2 ready")
            time.sleep(6)
            screen("01-language")
            screen("02-welcome", "ret")
            screen("03-user", "ret")
            screen("04-password", "t e s t ret")
            screen("05-network", "a b c ret")
            screen("06-account", "ret")
            screen("07-login", "ret")
            wait_for(b"boot: session UI")
            screen("08-desktop", "a b c ret")
            screen("09-search", "ctrl-spc")
            screen("10-terminal", "t e r ret")
            wait_for(b"CordOS term (ring 3)")
            screen("11-echo", "e c h o spc t e s t ret")
            wait_for(b"> test\r")
            if b"unknown; try help" in log.read_bytes():
                raise RuntimeError("Shell received an unexpected command")
            screen("12-return", "esc")
            screen("13-search", "ctrl-spc")
            screen("14-settings", "s e t ret")
        finally:
            if vm.poll() is None:
                vm.terminate()
                try:
                    vm.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    vm.kill()
print(f"Live session and echo passed. Review screenshots in {out}")
