# CordOS — Guía de desarrollador

Mapa del árbol, convenciones y cómo añadir syscalls o drivers. Arquitectura objetivo: **x86_64** (`ARCH=x86_64`). i386 se mantiene como demo congelada.

**Qué sigue no se decide aquí.** Fuente de verdad: [`ROADMAP.md`](ROADMAP.md).
ABI implementada: [`abi.md`](abi.md). Este mapa de rutas está atrasado respecto
al árbol (`src/kernel/`, `src/kernel/process/`, …).

Notas honestas (agosto 2026), sin inventar ABI:

- `mmap` es bump anónimo `PAGE_USER`. `PROT_WRITE` marca la hoja W; `PROT_WRITE|PROT_EXEC` es `-1`. NX (EFER.NXE) sigue abierto.
- `read`/`write`: fd 0 teclado, fd 1 VGA+serial, fd ≥ 2 → VFS. `open` reserva desde 2.
- `spawn`/`exec` (8/9) cargan ELF64. Un solo image window (`0x40000000`); sin CR3 por proceso.
- Hash de claves: FNV-1a + pepper, no un KDF.
- USB: EHCI control + bulk + isócrono. MSC/FAT y UVC están en el árbol.
  Pendrive/cámara = hardware del guest (QEMU `usb-storage` / webcam UVC).
  HID USB y xHCI siguen abiertos. ROADMAP Fases 21–23.

## Mapa de módulos (actual)

```text
src/
  kernel/                 Entrada, núcleo, memoria, procesos, archivos y red
  adapters/               Arranque, CPU, hardware, almacenamiento y red
  presentation/views/     Escritorio, login, sesión, onboarding y widgets
  presentation/graphics/  Dibujo, fuentes, superficies y composición
  presentation/shell/     Consola de emergencia e idiomas
  include/ports/          Contratos de red y dispositivos de bloques
  include/<módulo>/       Cabeceras públicas
user/apps/                Terminal y prueba de escritura en espacio de usuario
```

Cada carpeta agrupa una responsabilidad. Los archivos que comparten estado privado
se mantienen juntos, como los del escritorio. El núcleo consume los contratos
`ports/nic.h` y `ports/blk.h`. El enlazador incorpora sus implementaciones desde
`adapters/network/nic` y `adapters/storage/blk`. Para añadir otro dispositivo,
extiende el adaptador correspondiente y conserva la interfaz del puerto.

La migración es gradual. La entrada del kernel aún inicializa la interfaz y
algunos servicios consultan directamente PCI o la consola serie. Para comprobar
los cambios ejecuta `make -B out/cordos.bin check-host` desde la raíz.

Lista de `.o` pendientes de enlace: [`agent-notes/MAKE_OBJS.md`](../agent-notes/MAKE_OBJS.md).

## Convenciones

- Freestanding C11, sin libc host. Tipos en `types.h` (`u8`…`u64`, `bool`).
- Headers públicos en `src/include/`. Drivers nuevos preferidos bajo `src/adapters/hardware/`.
- Extender `kernel64.c` lo mínimo: preferir `foo_init(...)` y una sola llamada al final (orquestador / INT).
- **Makefile:** no editar a ciegas en paralelo; documentar objetos nuevos en `agent-notes/MAKE_OBJS.md` para que INT los enlace.
- Compilar mentalmente: `-m64 -ffreestanding -Isrc/include`.

## Añadir un driver

1. Crear `src/adapters/hardware/mi_drv/mi_drv.c` y `src/include/drivers/mi_drv.h`.
2. API típica: `void mi_drv_init(...);` + operaciones mínimas.
3. Añadir `build/mi_drv.o` a `MAKE_OBJS.md` (y regla de compilación si no cae en un patrón genérico).
4. Llamar `mi_drv_init` desde `kmain64` (o un `phaseN_init`) **solo** cuando INT integre.
5. Probar con `make` + `make run` en WSL.

Ejemplo actual: framebuffer — `fb_init(mb2_addr)` busca el tag Multiboot2 tipo 8; si existe y el addr es usable, pinta un pixel; si no, mensaje no-op.

## Añadir un syscall

Cuando exista la tabla (Fase 5 / contrato):

1. Reservar número en la tabla documentada (`docs/abi.md`) y en `src/kernel/process/syscall/syscall.c`.
2. Convención: `int 0x80`, `rax` = número, args en `rdi` / `rsi` / `rdx`.
3. Validar punteros de usuario cuando haya ring 3; hasta entonces el shell kernel puede llamar `syscall_dispatch` directo.
4. Stub user (si aplica): wrappers en `user/libnos/` o equivalente.
5. Criterio: un programa puede ejercer el syscall sin corromper el kernel.

Números: 0 `exit`, 1 `write`, 2 `read`, 3 `yield`, 4 `getpid`, 5 `mmap`
(bump; `PROT_WRITE|PROT_EXEC` → `-1`), 6 `open`, 7 `close`, 8 `spawn`, 9 `exec`.
Detalle y límites: [`abi.md`](abi.md).

## Multiboot2 y framebuffer

- Tag type `8` (`MULTIBOOT2_TAG_TYPE_FRAMEBUFFER`): ver `multiboot2.h` + `fb.h`.
- Sin request en el header Multiboot2 / `gfxpayload`, GRUB suele no entregar el tag → `fb_init` es no-op con mensaje (esperado).
- El identity map inicial (~1 GiB) puede no cubrir un FB en MMIO alto; el stub lo reporta y no escribe.

## Pruebas rápidas

```bash
make ARCH=x86_64
make run
```

Ver también [USER.md](USER.md).
