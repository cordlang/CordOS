<p align="center">
  <img src="assets/logo/cordos_logo_black.svg#gh-light-mode-only" width="148" alt="CordOS">
  <img src="assets/logo/cordos_logo_white.svg#gh-dark-mode-only" width="148" alt="CordOS">
</p>

<h1 align="center">CordOS</h1>

<p align="center">
  <strong>Un sistema operativo propio, de cero, con escritorio gráfico.</strong><br>
  Kernel freestanding en C11. Sin Linux, sin Windows, sin macOS.
</p>

<p align="center">
  <code>x86_64</code>
  &nbsp;·&nbsp;
  <code>C11</code>
  &nbsp;·&nbsp;
  <code>Multiboot2</code>
  &nbsp;·&nbsp;
  <code>ES / EN</code>
</p>

<p align="center">
  <a href="#arrancar">Arrancar</a>
  ·
  <a href="#qué-hay-dentro">Módulos</a>
  ·
  <a href="#documentación">Docs</a>
</p>

---

## Qué es

CordOS es un kernel **x86_64** compilado como software `freestanding`: escribe el framebuffer, atiende el teclado y el ratón, y pinta su propia interfaz. Arranca con GRUB (Multiboot2), anima el logotipo, permite elegir idioma, pide sesión y abre un escritorio con ventanas, dock y Spotlight.

No es un fork. No reutiliza drivers ni syscalls de otro sistema. Lo que corre en la máquina es código de este árbol.

## Lo que ya corre

| Superficie | Qué ves |
|---|---|
| **Sesión** | Animación → idioma → inicio de sesión → escritorio |
| **Apps** | Archivos, Terminal, Ajustes, Acerca de, Actividad, Cámara |
| **Escritorio** | Dock, Spotlight, portapapeles, PrintScreen, lock (Win+L / Ctrl+L) |
| **Kernel** | PMM, VMM, heap, tareas, syscalls, VFS / NosFS |
| **Disco** | Persistencia en AHCI / IDE (no es un truco de VirtualBox) |
| **Idioma** | Español e inglés en UI y shell |

Cuenta de desarrollo: usuario `admin`, contraseña `admin`.

## Escritorio y apariencia

Pulsa el logotipo en el dock para ver las aplicaciones. La lupa y Ctrl+Espacio
abren Spotlight. Los tres botones de cada ventana permiten minimizar, maximizar
o restaurar y cerrar. Vuelve a abrir la aplicación para recuperar una ventana
minimizada.

En Ajustes, pulsa una miniatura o usa las flechas izquierda y derecha para
elegir Oscuro o Claro. El menú contextual del escritorio también ofrece los
dos temas. Cada tema incluye un paisaje. El medio de arranque empieza en
oscuro salvo que se indique `theme=light` en la línea Multiboot2. Una vez
montado el disco se carga la preferencia guardada.

En Archivos escribe para filtrar por nombre, usa Retroceso para borrar y
las flechas arriba y abajo para recorrer los resultados. Inicio muestra la
raíz del volumen. Texto e Imágenes filtran por extensión. El explorador muestra
hasta 16 entradas con su tamaño en bytes y una vista previa de texto.

## Arrancar

En Windows, con WSL y VirtualBox, basta un comando. Reconstruye la ISO y abre la VM:

```powershell
.\run-vbox.ps1
```

La ISO queda en `dist/cordos.iso`. El serial del kernel, en `out/serial.log`.

<details>
<summary><strong>Compilar a mano, QEMU y demo i386</strong></summary>

<br>

Toolchain 64: `x86_64-elf-gcc` / `x86_64-elf-ld` (recomendado en `~/opt/cross64`). En Windows el build x86_64 va por WSL.

```bash
make -B                       # x86_64 → dist/cordos.iso
make -B test-all              # pruebas en host, kernels x86_64 e i386 y BIOS
make check                    # Multiboot2 + tests de host
make run                      # QEMU (ciclos rápidos / serial)
make run-vbox                 # Linux con VBoxManage en PATH
make ARCH=i386                # demo 32-bit congelada
```

PowerShell solo para la demo i386: `.\build.ps1` y `.\run.ps1`.

BIOS experimental: `make mbr && make disk && make run-bios` (hace falta `nasm`). Detalle en [`docs/boot_protocol.md`](docs/boot_protocol.md).

**VirtualBox:** firmware BIOS, VBoxSVGA, ≥128 MiB VRAM, ratón PS/2. Clic para capturar el puntero; **Right Ctrl** lo suelta. Si la imagen se ve pequeña, **Host+F** a pantalla completa.

Guía completa: [`docs/USER.md`](docs/USER.md).

</details>

## Qué hay dentro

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

`out/` son artefactos intermedios. El entregable es `dist/cordos.iso`.

Consulta la [guía de pruebas](test/README.md) para verificar memoria, arranque e interfaz.

## Documentación

| | |
|---|---|
| [`docs/USER.md`](docs/USER.md) | Compilar, VirtualBox, QEMU, idioma |
| [`docs/DEV.md`](docs/DEV.md) | Mapa de módulos, syscalls, drivers |
| [`docs/UI_PLAN.md`](docs/UI_PLAN.md) | UX: arranque → login → Home |
| [`docs/ROADMAP.md`](docs/ROADMAP.md) | Plan vivo (canónico). 0–11 cerradas. Preempt+Terminal ring3+NX+PBKDF2+TCP probe hechos. Horizon: SMP AP, xHCI/HDA verbs. |
| [`docs/abi.md`](docs/abi.md) | ABI de syscalls |
| [`docs/nosfs.md`](docs/nosfs.md) | Sistema de archivos |

## Principios

1. **Desde cero** — kernel propio, ABI propia, FS propio.
2. **Freestanding** — sin libc del anfitrión; solo lo que implementamos.
3. **Incremental** — cada fase deja algo arrancable.
4. **Honesto** — GRUB y el toolchain son andamiaje; el producto no es Linux.

---

<p align="center">
  <img src="assets/logo/cordos_logo_black.svg#gh-light-mode-only" width="40" alt="">
  <img src="assets/logo/cordos_logo_white.svg#gh-dark-mode-only" width="40" alt="">
  <br>
  <sub>CordOS — construido desde el metal.</sub>
</p>
