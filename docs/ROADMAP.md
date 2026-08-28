# CordOS — Roadmap

Plan vivo del sistema. Fuente de verdad para **qué sigue**, no un diario de
agentes. Contratos viejos (Fases 3 y 4–11) están **cerrados**; no abrir trabajo
nuevo contra ellos.

Complementos: [`UI_PLAN.md`](UI_PLAN.md) (UX), [`VISUAL_ROADMAP.md`](VISUAL_ROADMAP.md)
(motion / frame time), [`abi.md`](abi.md) (syscalls), [`USER.md`](USER.md) (cómo arrancar).

---

## 1. Principios

| Principio | Significado |
|---|---|
| Desde cero | Kernel propio, ABI propia, FS propio. |
| Freestanding | Sin libc del anfitrión. CordOS **es** el anfitrión. |
| Incremental | Cada hito deja `.\run-vbox.ps1` arrancable. |
| Independencia | GRUB y el toolchain son andamiaje; el producto no los necesita para siempre. |
| Honesto | El escritorio es OS real y aún corre en ring 0. No fingir userland. |

**No es** un fork de Linux/Windows/macOS, ni userspace sobre otro kernel.

**Sí usa hoy:** GRUB/Multiboot2, QEMU/VirtualBox, `x86_64-elf-*` en el host.

---

## 2. Dónde estamos (agosto 2026)

CordOS es un **sistema operativo gráfico x86_64**. Arranca, pide sesión y deja
un escritorio con ventanas, dock y Spotlight. El kernel, el VFS y la UI viven
en el mismo `cordos.bin`.

| Capa | Estado | Caveat que importa |
|---|---|---|
| Arranque | GRUB + Multiboot2 (**default**). BIOS MBR experimental | El default **sigue siendo GRUB** |
| CPU / IRQ | GDT, IDT, PIC, PIT, PS/2 teclado+ratón | APIC / IPI no |
| Memoria | PMM, VMM, heap, kselftest al boot | Sin COW ni demand paging |
| Tareas | `task` + `switch_context` + yield; preempt ON en código (`schedule()` desde IRQ0) | **Falta confirmar PS/2 teclado/ratón en VirtualBox** |
| Syscalls | `int 0x80`, números 0–9, copy user exige `PAGE_USER` | `mmap` bump; `prot` R/W y W^X en la hoja (NX hw abierto). `read`/`write` multiplexan fds VFS (≥2); spawn/exec cargan ELF |
| FS | VFS, NosFS, initrd, disco AHCI/IDE | Persistencia real, no truco de VBox |
| Shell | Kernel-mode, ES/EN, F1 emergencia | No es un proceso usuario |
| UI | Idioma → splash → onboarding/login → desktop | Apps del dock = código kernel (ring 0) |
| Red | PCI, virtio-net, WLAN host path | **Detectar ≠ stack usable** |
| USB | EHCI: enum + control + bulk | **Sin isócrono.** Sin MSC (pendrive), HID USB ni UVC. xHCI = mensaje, no driver |
| Audio | No hay driver | Ni AC97 ni HDA. Un beep del PIT no cuenta |
| Cámara | No | UVC necesita isócrono USB. Videollamada = red + codec, no esta capa |
| Portapapeles / captura | No | El compositor no copia ni hace PrintScreen |
| SMP | `cpu_count_os = 1` | **Stub a propósito** |
| Claves | `users.db` con hash | **FNV-1a + pepper**, no un KDF |
| Marca | Logo y UI propios | Versión **0.1.0** / codename *instrumento*. Sin `LICENSE` en la raíz |

**Hecho y cerrado:** Fases 0–11 del plan original (cimientos → x86_64 → tasks →
syscalls → FS → shell → boot BIOS opcional → devices stub → SMP stub → FB +
docs). El contrato [`phases/PHASES_4_11_CONTRACT.md`](phases/PHASES_4_11_CONTRACT.md)
es histórico.

**Parcial:** Fase 12 (falta `LICENSE`). Fase 13 (ELF + `spawn`/`exec`; un image
window). Fase 14 (preempt en código; falta VBox). Fase 15 (fds VFS en
read/write; Terminal del dock sigue ring 0). Fase 17 (hoja `prot`/W^X en
`sys_mmap`; NX hw y flags ELF PT_LOAD abiertos). Fases 20–24 (clipboard,
USB útil, audio, cámara, ACPI) **abiertas**: no hay código de producto.

---

## 3. Prioridades (ahora)

Cuando haya conflicto de tiempo, este orden gana:

1. **P0 — No romper el producto.** `make` + `.\run-vbox.ps1` llega a login/desktop. Serial en `out/serial.log`.
2. **P1 — Userland de verdad.** `user_hello.elf` ya escribe y sale (`SYS_SPAWN`). Falta la Terminal del dock en ring 3.
3. **P2 — El kernel como kernel.** Confirmar preempt + PS/2 en VirtualBox.
4. **P3 — Disco y ABI sin inflar.** Persistencia, loader ELF, spawn y fds VFS ya existen. **NX / flags ELF** siguen abiertos (Fase 17).
5. **P4 — Autonomía.** Bootloader propio como camino documentado. **Hoy el default sigue siendo GRUB.**
6. **P5 — Escala.** SMP AP, red usable, W^X / SMAP, vsync / modo juego ([`VISUAL_ROADMAP.md`](VISUAL_ROADMAP.md)).
7. **P6 — Periféricos de un OS de escritorio.** Portapapeles, captura, pendrive,
   audio, cámara. **Después** de 14/15, no en lugar de. Una webcam en el dock
   con todo el UI en ring 0 no es producto.

**Seguridad (P2 de hecho, Fase 17 en el plan):** honrar `mmap` `prot` y W^X.
No perderlo detrás de “mmap anónimo real”. Hash FNV-1a: antes de “usuarios reales”.

La GUI **ya no es opcional**. El pulido visual (reloj `dt`, damage rects) es P5
respecto al aislamiento, no respecto a “¿tenemos desktop?”.

Cámara, micrófono y “funciones de un OS de verdad” **no adelantan** a confirmar
preempt en VBox ni a sacar la Terminal del dock a ring 3. Se planifican aquí
(Fases 20–24) para no improvisarlas el día que alguien las pida.

---

## 4. Fases 0–11 (archivo)

Resumen. El detalle de módulos está en el árbol `src/`.

| Fase | Qué era | Estado |
|---|---|---|
| 0 | types, string, io, vga, panic, multiboot | Cerrada |
| 1 | GDT, IDT, PIC, PIT, teclado | Cerrada |
| 2 | PMM/VMM/heap i386 | Cerrada (demo `ARCH=i386`) |
| 3 | Long mode, `ARCH=x86_64` default | Cerrada |
| 4 | Tasks + switch | Cerrada en cooperativo; preempt es Fase 14 |
| 5 | Syscalls 0–5 + ABI | Cerrada; 6–7 open/close VFS; mmap bump (Fase 13/17) |
| 6 | Initrd + VFS + NosFS + disco | Cerrada (criterio original superado) |
| 7 | Shell usable | Cerrada en kernel-mode |
| 8 | MBR + stage2 | Cerrada experimental (`make run-bios`) |
| 9 | Serial, PCI, virtio-net, pipes stub | Cerrada como detect; red no es producto |
| 10 | Spinlock + smp stub | Cerrada; 2 CPUs **no** |
| 11 | FB + docs + UI de producto | Cerrada y **ampliada**: compositor, login, desktop |

No reabrir 0–11 para features nuevas. Eso va a 12+.

---

## 5. Fases abiertas (el trabajo)

Cada fase: objetivo, prioridad, piezas, criterio de hecho. Una a la vez.
Dependencia: no saltar a 18 (SMP) ni a 21–23 (USB/audio/cámara) sin 14
(preempt estable en VBox). No fingir cámara sin lista periódica USB.

### Fase 12 — Marca y contrato de producto
**Prioridad:** P0  
**Estado:** hecha salvo `LICENSE` en la raíz

`config.c` es **0.1.0** / *instrumento* / Owell Andry. Acerca de usa `version_os`.

| Pieza | Estado |
|---|---|
| Versión / codename / autor | Hecho |
| `LICENSE` en la raíz | **Abierto.** El autor elige SPDX. Este archivo no inventa el texto ni el archivo. |

**Hecho cuando:** hay un `LICENSE` en la raíz con la licencia que elija el autor.

---

### Fase 13 — Un proceso ring 3 de verdad
**Prioridad:** P1  
**Estado:** ELF + `SYS_SPAWN`/`SYS_EXEC` (8/9). Un solo image window (sin CR3 por proceso).

`user_hello.elf` (linkado en `0x40000000`) se embebe en el kernel. Tras el
scheduler, `user_smoke()` lo lanza con `SYS_SPAWN` (blob), entra con `iretq`,
hace `write`+`exit`. `SYS_MMAP` asigna páginas `PAGE_USER` desde `0x41000000`.
El trampoline a mano queda de fallback. Un path VFS o `NULL`/`hello` carga
el mismo loader (`elf64_load`).

`sys_mmap` honra `PROT_WRITE` en la hoja y rechaza W+X. NX (EFER.NXE) y
`ph->flags` de ELF siguen en Fase 17.

| Módulo | Piezas | Notas |
|---|---|---|
| `mmap` bump | `SYS_MMAP` anónimo | Hecho. Hoja R/W + W^X en `sys_mmap` |
| Loader | ELF64 ET_EXEC x86_64 | `src/proc/elf64.c` — PT_LOAD aún se mapea W |
| `spawn` / `exec` | Syscalls 8 y 9 | Hecho — un ELF ring-3 a la vez |
| libc user | `user/libnos` | `write`/`exit`/`spawn`/`exec` |
| Aislamiento | Fault CPL3 mata la tarea | `page_fault.c` |

**Hecho cuando (criterio ELF, ya cumplido):** `user_hello.elf` hace `write`+`exit`
y el desktop sigue, lanzado por `SYS_SPAWN`.

**No es criterio de esta fase:** NX hardware, `ph->flags` ELF, ni la Terminal
del dock en ring 3.

---

### Fase 14 — Preempt y teclado a la vez
**Prioridad:** P2  
**Estado:** código ON (`schedule()` desde IRQ0 + tarea `tick`); **falta confirmar PS/2 teclado y ratón en VirtualBox**  
**Dependencias:** Fase 4 (switch). EOI del PIC va **antes** del handler; `schedule()` hace `sti` al retomar.

El freeze histórico: switch a mitad de IRQ0 sin `iret` dejaba `IF=0` (interrupt gate) y el teclado moría. Hoy el PIC ya no queda enmascarado esperando el EOI, y la tarea retomada vuelve con IF=1. Eso está en el árbol. **No cuenta como hecho** hasta que alguien teclee y mueva el ratón en VBox con preempt ON.

| Pieza | Estado |
|---|---|
| IRQ0 | `scheduler_on_tick` → `schedule()` — en código |
| Compañera | tarea `tick` (`hlt` + yield) para que el RR tenga a quién saltar — en código |
| Prueba VBox | **Abierta.** Teclear y mover el ratón en login/desktop con preempt ON |

**Hecho cuando:** login `admin`/`admin` y el desktop responden al teclado y al
ratón PS/2 en VirtualBox con preempt ON. QEMU serial no sustituye esa prueba.

---

### Fase 15 — Apps del dock en userland
**Prioridad:** P2  
**Estado:** abierta (syscalls de spawn/fds hechas; el dock sigue ring 0)  
**Dependencias:** 13 (ELF) + 14 (preempt usable)

`open` reserva fds ≥ 2. `read`/`write` multiplexan esos fds (0 = teclado,
1 = VGA+serial). `SYS_SPAWN` / `SYS_EXEC` cargan un ELF. Archivos, Terminal,
Ajustes y Acerca de siguen siendo funciones del kernel (ring 0).

| Pieza | Qué hacer | Hoy |
|---|---|---|
| `read` / `write` | Multiplexar fds VFS (los que devuelve `open`) | **Hecho** (`fd>=2`) |
| `spawn` / `exec` | Syscalls 8 y 9 | **Hecho** — un ELF ring-3 a la vez |
| Terminal | El builtin del dock lanza un proceso, no `shell_run()` en ring 0 | Ring 0 |
| Compositor | Superficie por proceso **o** un servidor gráfico mínimo | Un paso; no Wayland |
| Fallback | F1 sigue siendo shell kernel | Válvula de escape |

**Hecho cuando:** Archivos o Terminal sobreviven a un kill del proceso;
logout no requiere reboot. El dock deja de ser “todo ring 0” para esa app.

---

### Fase 16 — Boot autónomo
**Prioridad:** P4  
**Estado:** abierta. **GRUB sigue siendo el boot default** (`make` / `.\run-vbox.ps1`).  
**Dependencias:** kernel estable (12–14 preferible)

| Pieza | Qué hacer |
|---|---|
| Default | Un `make run-bios` (o UEFI) documentado como camino de producto |
| Protocolo | [`boot_protocol.md`](boot_protocol.md) = lo que Stage2 entrega |
| GRUB | Fallback de desarrollo, no la historia del README |

**Hecho cuando:** se puede decir “arranca sin GRUB” en [`USER.md`](USER.md) sin
la palabra experimental, y el desktop es el mismo.

---

### Fase 17 — Memoria y seguridad de kernel
**Prioridad:** P5 (fase); **P2 de hecho** para `prot` / W^X  
**Estado:** abierta. El bump de `mmap` **no** cierra esta fase.  
**Dependencias:** 13 (user mappings reales)

| Pieza | Hoy | Notas |
|---|---|---|
| `mmap` `prot` | Hoja R/W + W+X → `-1` en `sys_mmap` | NX (EFER.NXE) y ELF `PT_LOAD` flags siguen abiertos |
| W^X | ELF PT_LOAD también se mapea W (`ph->flags` ignorado) | Páginas no W+X en kernel y user |
| Demand paging / COW | Un fault CPL3 mata la tarea | — |
| SMAP / UMIP | No | Si el CPU guest lo ofrece |
| Hash de claves | **FNV-1a + pepper** (`src/fs/userdb.c`) | No es un KDF. Antes de “usuarios reales” |

**Hecho cuando:**

- `mmap(..., prot)` deja páginas según `prot` (R/W); W+X es `-1`. **NX hardware
  y flags ELF PT_LOAD** siguen abiertos.
- Un programa user no puede leer identity kernel; [`abi.md`](abi.md) describe el modelo.
- Nadie llama “usuarios reales” al login mientras el secreto sea FNV-1a + pepper.
  El reemplazo es un KDF de verdad (el autor elige cuál). Este roadmap no finge
  que el hash actual sirva.

---

### Fase 18 — SMP y red (producto)
**Prioridad:** P5  
**Estado:** abierta. SMP es **stub** (`cpu_count_os = 1`). Red: detectar ≠ stack.  
**Dependencias:** 14 (preempt estable), IPI TLB en `vmm64.c`

| Pieza | Criterio |
|---|---|
| AP bring-up | `cpu_count_os > 1` con QEMU/VBox `-smp 2` |
| TLB shootdown | Dejar de ser “local only” |
| Red | Ping o TCP mínimo documentado como camino de usuario; WLAN host **no** cuenta como stack guest |

**Hecho cuando:** dos núcleos ejecutan tareas; **o** (si se parte la fase) hay
un camino de red que un usuario puede seguir en [`USER.md`](USER.md).

---

### Fase 19 — Motion y frame time
**Prioridad:** P5 (producto se siente OS; no bloquea 13–15)  
**Dependencias:** desktop actual  
**Plan detallado:** [`VISUAL_ROADMAP.md`](VISUAL_ROADMAP.md)

Orden allí: **V1** (`ui_tick` / hover `dt`) → **V3** (wallpaper frozen +
`present_rect`) → **V2** (páginas / open window) → V4 vsync / modo juego.

Page-flip en el LFB de VBox **no** es el camino; ya se intentó.

**Hecho cuando:** V1 cumple el criterio de ese doc (hover aceite, F1 intacto).

---

### Fase 20 — Escritorio cotidiano
**Prioridad:** P6 (se siente OS; **no** adelanta a 14/15)  
**Estado:** abierta. Cero código.  
**Dependencias:** compositor actual. No exige ring 3 ni USB.

Lo que un usuario espera el primer día **sin** hardware extra: copiar, pegar,
capturar la pantalla, un aviso, bloquear la sesión. El dock hoy es Archivos,
Terminal, Ajustes, Acerca de, Actividad — todo ring 0. Estas piezas viven en
el compositor / sesión, no en un stack USB.

| Pieza | Qué es | Qué no es |
|---|---|---|
| Portapapeles | Un buffer de sesión (texto; luego un bitmap) | Nube, historial infinito, Universal Clipboard |
| Captura | PrintScreen → archivo en NosFS | Grabar vídeo, codec H.264 |
| Notificaciones | Toast local (USB montado, captura lista) | Push, cuentas, banner web |
| Bloqueo | Vuelve a login sin reboot; sesión intacta | KDF nuevo (eso es Fase 17) |
| Arrastrar | Soltar un archivo de Archivos en una ventana | OLE / drag entre máquinas |

**Hecho cuando:** se copia texto en Terminal o Archivos y se pega en otro sitio
de la misma sesión; PrintScreen deja un archivo visible en Archivos; lock
vuelve al login y el desktop sigue al desbloquear. F1 intacto.

---

### Fase 21 — USB de usuario (pendrive y HID)
**Prioridad:** P6  
**Estado:** abierta. Hoy EHCI enumera y hace control + bulk (`src/drivers/usb/ehci.c`).
La lista periódica está apagada (`PERIODIC = 0`). xHCI se detecta y se ignora.  
**Dependencias:** 14 (IRQs estables). Bulk ya existe; isócrono **no** es de esta fase.

| Pieza | Criterio |
|---|---|
| Mass storage (MSC / BBB) | Un pendrive aparece en Archivos; leer/escribir NosFS o FAT de solo lectura (el autor elige; documentar en USER.md) |
| HID USB | Teclado o ratón USB además del PS/2. El producto **sigue** pidiendo PS/2 en VBox hasta que HID esté probado |
| Hotplug | Conectar/quitar se ve en serial y, si Fase 20 existe, en un toast |
| xHCI | Fuera. Un guest solo-xHCI no es criterio de hecho |

**Hecho cuando:** en QEMU o VBox, un USB mass-storage monta y un archivo se
abre desde Archivos. Detectar el dispositivo en serial **no** cuenta.

---

### Fase 22 — Audio
**Prioridad:** P6  
**Estado:** abierta. No hay driver. `power.c` no es audio.  
**Dependencias:** 14. Codec guest: **AC97 o Intel HDA** (QEMU `-device AC97` /
ich9-hda, o el HDA de VBox). Un camino basta.

| Pieza | Criterio |
|---|---|
| Salida | Un tono o un WAV pequeño se oye en el host |
| Volumen | Ajustes tiene mute / nivel; teclas de volumen si el teclado las manda |
| Micrófono | Captura a un buffer; un VU en Ajustes o Cámara. **Después** de salida |
| Mixing | Un canal. No pipewire, no Bluetooth A2DP |

**Hecho cuando:** el usuario oye algo que el guest reprodujo, documentado en
[`USER.md`](USER.md). El PIT / PC speaker **no** cierra la fase.

---

### Fase 23 — Cámara (UVC)
**Prioridad:** P6  
**Estado:** abierta. Cero UVC. EHCI no hace isócrono.  
**Dependencias:** 21 (USB estable) **y** lista periódica EHCI. Fase 22 (mic) es
independiente: foto ≠ vídeo con sonido.

Stack honesto:

1. EHCI periodic / isócrono (hoy `PERIODIC = 0`, solo async).
2. Clase USB Video (UVC): negociar un formato.
3. MVP de imagen: **MJPEG o YUY2**. Sin H.264, sin ISP, sin autofocus de lujo.
4. App **Cámara** en el dock: preview en una ventana + captura a NosFS.
5. Guest de prueba: QEMU `usb-ehci` + webcam UVC, o passthrough USB en VBox.
   El ratón del producto sigue siendo PS/2 (USER.md).

| Pieza | Qué es | Qué no es |
|---|---|---|
| Preview | Frames al compositor, ≤ 30 fps VGA/720p si el guest aguanta | Efectos, beauty, AR |
| Foto | Un archivo en Archivos | Galería cloud |
| Varias cámaras | La primera que enumere UVC | Selector de dispositivo de producto |
| Videollamada | — | Red (Fase 18) + codec + audio. **Otra fase, más tarde** |

**Hecho cuando:** la ventana Cámara muestra el sensor del guest y una captura
queda en NosFS. Un placeholder / wallpaper con icono de cámara **no** cuenta.

---

### Fase 24 — Energía de máquina
**Prioridad:** P6  
**Estado:** abierta. `machine_power_off` habla puertos ACPI de QEMU/VBox;
batería es **100 % fingido**; no hay S3.  
**Dependencias:** desktop (apagar ya está en UI).

| Pieza | Criterio |
|---|---|
| Apagado | Ya hay camino UI; no reabrir salvo que falle en VBox |
| Reposo S3 | Suspend / resume y el desktop sigue (QEMU `-M q35` o equivalente documentado) |
| Batería | Porcentaje real vía ACPI si el guest lo ofrece; si no, no mostrar “100 %” como si hubiera medido |
| Brillo | Solo si hay registro GPU/ACPI útil; en VBox a menudo no. No fingir slider |

**Hecho cuando:** o bien S3 resume en un hypervisor documentado, o bien la UI
deja de mentir sobre la batería. No hace falta las dos piezas a la vez.

---

### Fuera de alcance (hasta que entren aquí con fase y prioridad)

No son “el siguiente commit” ni se implementan por sorpresa:

- Bluetooth, AirDrop, colas de impresión, escáner TWAIN
- GPU 3D / Vulkan / “el juego usa la GPU” (eso es [`VISUAL_ROADMAP.md`](VISUAL_ROADMAP.md) V4+)
- Multi-monitor, teclado en pantalla, IME CJK
- Videollamada, mensajes, cuentas cloud
- WebCam como login (Face ID). El login sigue siendo clave (y FNV-1a no es KDF)

---

## 6. Próximos 8 hitos (orden de ataque)

| # | Hito | Fase | Pri |
|---|---|---|---|
| 1 | `LICENSE` en la raíz (el autor elige SPDX; no inventar el archivo) | 12 | P0 — **abierto** |
| 2 | Cargar y correr `user_hello.elf` | 13 | P1 — **hecho** (`SYS_SPAWN`) |
| 3 | `SYS_MMAP` bump anónimo `PAGE_USER` | 13 | P1 — **hecho el bump**; hoja `prot` en árbol; NX → hito 6 |
| 4 | Confirmar preempt IRQ0 + PS/2 teclado/ratón en **VirtualBox** | 14 | P2 — código ON; **falta VBox** |
| 5 | `read`/`write` sobre fds VFS; `spawn`/`exec` como syscall | 15 | P2 — **hecho** (Terminal dock sigue ring 0) |
| 6 | NX / flags ELF PT_LOAD (W^X hardware) | 17 | P2 seguridad / P5 fase |
| 7 | Terminal del dock = proceso ring 3 | 15 | P2 |
| 8 | V1: reloj `dt` **o** boot sin GRUB como default documentado **o** `-smp 2` real | 19 / 16 / 18 | P4–P5 |

Siguiente código: **hito 4** (confirmar preempt en VBox: teclado y ratón PS/2),
luego **hito 7** (Terminal del dock en ring 3). El desktop sigue siendo ring 0
hasta esa pieza de Fase 15.

Cámara, audio y pendrive **no** entran en esta tabla. Van a [§6.1](#61-horizonte-de-escritorio-después-de-14--15).

---

## 6.1 Horizonte de escritorio (después de 14 / 15)

Funciones naturales de un OS. Orden de ataque **cuando** 14 esté confirmado
en VBox y la Terminal del dock sea (o esté en camino a ser) un proceso.

| Orden | Función | Fase | Por qué ese orden |
|---|---|---|---|
| A | Portapapeles + PrintScreen + lock | 20 | Cero hardware nuevo; se siente OS al día siguiente |
| B | Pendrive en Archivos | 21 | EHCI ya hace bulk; MSC es el USB que más se usa |
| C | Altavoces + volumen | 22 | Un codec guest; el micrófono después |
| D | Cámara UVC (preview + foto) | 23 | Exige isócrono, que 21 aún no pide |
| E | HID USB, S3, batería honesta | 21 / 24 | Ratón USB no sustituye la prueba PS/2 de la Fase 14 |
| — | Videollamada, Bluetooth, imprimir | — | Red + stacks que no existen. No planificar código |

QEMU/VBox de prueba (cuando toque, no ahora): webcam UVC o `-device usb-storage`;
audio AC97/HDA. El camino de producto del ratón **sigue siendo PS/2** hasta que
HID USB tenga el mismo criterio de hecho que la Fase 14.

---

## 7. Árbol real (`src/`)

```text
src/
  boot/            Multiboot, boot64.s
  arch/x86_64/     GDT, IDT, ISR, PIC, PIT, switch, syscall_entry
  arch/i386/       demo congelada
  kernel/          kmain64, config, string, panic, kselftest
  mm/              PMM, VMM, heap, page_fault
  proc/            task, sched, syscall, smp, ipc, user smoke
  drivers/         fb, teclado, ratón, PCI, AHCI, ATA, serial, net, USB/EHCI
                   (audio, UVC, MSC: no hay fuentes)
  fs/              vfs, nosfs, initrd, persist, userdb
  ui/              gfx, login, desktop, session, widgets
  shell/           emergencia + i18n
  include/<mod>/   headers públicos
user/
  libnos/          stubs syscall usuario
  test_write.c     / user_hello
docs/              este archivo, USER, DEV, ABI, UI, visual
```

ISO: `dist/cordos.iso`. Intermedios: `out/`.

---

## 8. Decisiones

| Tema | Cerrado | Abierto |
|---|---|---|
| Arch principal | **x86_64**. i386 = demo | — |
| Boot de desarrollo | GRUB + VBox (**sigue siendo el default**) | ¿BIOS o UEFI como default de producto? |
| FS | NosFS + initrd overlay | Layout on-disk a largo plazo |
| Ejecutables | ELF64 + `spawn`/`exec` (un image window) | CR3 por proceso; `.nos` después |
| `mmap` | Bump anónimo; hoja `prot` / W^X en `sys_mmap` | NX hw y flags ELF PT_LOAD (Fase 17) |
| GUI | Compositor 2D propio; no GTK/Qt | Servidor gráfico vs blit in-process; dock aún ring 0 |
| Red | Detectar virtio / WLAN host | Stack IP en guest (detectar ≠ producto) |
| USB | EHCI control + bulk; enum al boot | MSC, HID, isócrono, xHCI, UVC (Fases 21 / 23) |
| Audio | — | Un codec guest AC97 o HDA (Fase 22) |
| Cámara | — | UVC + periodic EHCI. Videollamada ≠ esta fila (Fase 18+) |
| Portapapeles | — | Buffer de sesión (Fase 20); no nube |
| SMP | 1 CPU de verdad (stub) | AP + IPI |
| Claves | FNV-1a + pepper, documentado | Sustituir por un KDF **antes** de “usuarios reales” |
| Licencia | — | `LICENSE` en la raíz; el autor elige SPDX |

Actualizar esta tabla al cerrar una fila.

---

## 9. Listo por capa (definición actual)

| Capa | Listo cuando… | ¿Ya? |
|---|---|---|
| Kernel mínimo | Arranca freestanding | Sí |
| Kernel interactivo | Teclado + timer + excepciones | Sí |
| Kernel con memoria | Heap + paginación | Sí |
| Producto gráfico | Login → desktop en VBox | Sí |
| Un ELF ring 3 | `write`+`exit` y el desktop sigue | Sí (`SYS_SPAWN`; un image window) |
| `mmap` usable | Anónimo **y** hoja `prot` / W^X | Bump sí; hoja sí; **NX hw no** |
| Kernel multiproceso | Switch **y** preempt usable en VBox | Switch sí; preempt ON en código (**confirmar PS/2**) |
| Sistema usable | Programas usuario + archivos por fds | spawn/fds sí; dock Terminal no |
| Escritorio cotidiano | Copiar/pegar + captura + lock | No |
| USB de usuario | Pendrive en Archivos | No (EHCI enumera; MSC no) |
| Audio | Se oye algo que el guest reprodujo | No |
| Cámara | Preview UVC + foto a NosFS | No |
| Usuarios reales | KDF, no FNV-1a + pepper | No |
| Sistema autónomo | Arranque propio + instalable | No (GRUB default) |
| Sistema serio | SMP + red + W^X | No |

---

## 10. Cómo usar este archivo

1. Un hito de la [§6](#6-próximos-8-hitos-orden-de-ataque) por tanda.
   Periféricos (cámara, audio, USB) solo desde [§6.1](#61-horizonte-de-escritorio-después-de-14--15)
   cuando 14/15 no estén bloqueando.
2. Nombrar la fase (`Fase 14`, …) en el cambio.
3. No reabrir 0–11. No tratar [`UI_PLAN.md`](UI_PLAN.md) “Ola 1” como trabajo
   de framebuffer: eso ya arranca.
4. Trabajo visual nuevo → [`VISUAL_ROADMAP.md`](VISUAL_ROADMAP.md) (V1, V3, …).
5. **Reparto:** kernel (`spawn`, fds VFS, `prot`/W^X, KDF) en C; UI y motion
   aparte; USB/audio/cámara = drivers + una app de dock, no un “plugin” host.
   Este archivo es el contrato; no diluir el hueco en otro doc.
6. Si aparece un frente nuevo, **añadirlo aquí con prioridad** antes de
   implementarlo. Cámara y audio ya tienen fase (23 / 22): no abrir un doc
   paralelo que las marque hechas.

---

## 11. Resumen

**0–11 están hechas.** Fase 13 dejó un ELF ring 3 que nace por `SYS_SPAWN`.
Eso no es userland de producto: un solo image window, dock aún ring 0. El
hueco que sigue es: **¿preempt convive con PS/2 en VirtualBox?** y después
**¿puede la Terminal del dock ser un proceso, romperse y dejar el escritorio
en pie?**

`sys_mmap` honra la hoja `prot` y rechaza W+X; **NX hardware** sigue abierto.
FNV-1a no cierra usuarios. GRUB sigue siendo el default. SMP y red siguen
en stub / detect.

El horizonte de un OS de escritorio (clipboard, pendrive, audio, cámara) está
en las Fases **20–24**. No hay código. No se finge preview ni volumen.
