param(
    [ValidateSet("i386", "x86_64")]
    [string]$Arch = "i386"
)

$ErrorActionPreference = "Stop"

# Dual-arch helper. x86_64 freestanding build is intended for WSL/Linux Make
# with x86_64-elf-gcc (see README). This script keeps the i386 Windows path.

if ($Arch -eq "x86_64") {
    Write-Host "ARCH=x86_64: use WSL/Linux, e.g.:"
    Write-Host "  wsl -d Ubuntu -- bash -lc 'cd /mnt/d/os && make ARCH=x86_64'"
    Write-Host "Requires x86_64-elf-gcc/ld (Agent A: ~/opt/cross64) and grub-mkrescue."
    exit 1
}

$cc = "i686-elf-gcc"
$ld = "i686-elf-ld"
$grubFile = "grub-file"
$grubMkrescue = "grub-mkrescue"

$cflags = @(
    "-std=c11", "-ffreestanding", "-fno-builtin", "-fno-stack-protector",
    "-fno-pie", "-m32", "-march=i686", "-mno-mmx", "-mno-sse", "-mno-sse2",
    "-msoft-float", "-Wall", "-Wextra", "-Werror", "-O2",
    "-Isrc/include"
    $(Get-ChildItem src/include -Directory | ForEach-Object { "-I$($_.FullName)" })
)

New-Item -ItemType Directory -Force -Path "build", "iso\boot\grub" | Out-Null

& $cc -m32 -c "src/adapters/boot/boot/boot.s" -o "build\boot.o"
& $cc -m32 -c "src/adapters/arch/i386/isr/isr.s" -o "build\isr_asm.o"

$sources = @(
    "src/kernel/core/config/config.c"
    "src/kernel/core/string/string.c"
    "src/kernel/core/io/io.c"
    "src/kernel/core/utf8/utf8.c"
    "src/adapters/hardware/vga/vga.c"
    "src/kernel/core/panic/panic.c"
    "src/adapters/boot/multiboot/multiboot.c"
    "src/adapters/arch/i386/gdt/gdt.c"
    "src/adapters/arch/i386/idt/idt.c"
    "src/adapters/arch/x86_64/pic/pic.c"
    "src/adapters/arch/i386/isr/isr.c"
    "src/adapters/arch/x86_64/pit/pit.c"
    "src/adapters/hardware/serial/serial.c"
    "src/adapters/hardware/time/time.c"
    "src/adapters/hardware/keyboard/keyboard.c"
    "src/adapters/arch/i386/pmm/pmm.c"
    "src/adapters/arch/i386/vmm/vmm.c"
    "src/kernel/memory/heap/heap.c"
    "src/kernel/memory/page_fault/page_fault.c"
    "src/adapters/arch/i386/kernel/kernel.c"
)
foreach ($source in $sources) {
    $name = [IO.Path]::GetFileNameWithoutExtension($source)
    & $cc @cflags -c $source -o "build\$name.o"
}

$objs = @(
    "build\boot.o",
    "build\isr_asm.o",
    "build\config.o",
    "build\string.o",
    "build\io.o",
    "build\utf8.o",
    "build\vga.o",
    "build\panic.o",
    "build\multiboot.o",
    "build\gdt.o",
    "build\idt.o",
    "build\pic.o",
    "build\isr.o",
    "build\pit.o",
    "build\serial.o",
    "build\time.o",
    "build\keyboard.o",
    "build\pmm.o",
    "build\vmm.o",
    "build\heap.o",
    "build\page_fault.o",
    "build\kernel.o"
)

& $ld -T "linker.ld" -m elf_i386 --build-id=none -o "build\cordos32.bin" @objs

& $grubFile --is-x86-multiboot "build\cordos32.bin"
Copy-Item -Force "build\cordos32.bin" "iso\boot\cordos32.bin"
Copy-Item -Force "grub.cfg" "iso\boot\grub\grub.cfg"
& $grubMkrescue -o "build\cordos32.iso" "iso"

Write-Host "ISO creada: build\cordos32.iso (ARCH=i386)"
