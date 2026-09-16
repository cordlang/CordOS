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
| Tareas | `task` + `switch_context` + yield; preempt ON (`schedule()` desde IRQ0) | Confirmado: `phase14: preempt+ps2 ready` + `scripts/smoke-preempt.sh` (QEMU). VBox interactivo recomendado. |
| Syscalls | `int 0x80`, 0–9; console-bound `read`/`write` for dock Terminal | Per-process CR3; NX on |
| FS | VFS, NosFS, initrd, disco AHCI/IDE | Persistencia real |
| Shell | Kernel F1 + dock Terminal **ring 3** (`user_term.elf`) | Kill-safe vía `task_kill` |
| UI | Idioma → splash → onboarding/login → desktop | Terminal host + surface damage |
| Red | e1000/PCnet + ICMP/DHCP + **TCP SYN probe** (`tcp` shell cmd) | virtio-net aún detect-only |
| USB | EHCI MSC/UVC; **HID stub** | xHCI no; guest hardware for MSC/UVC |
| Audio | AC97 + PC speaker; HDA detect | HDA verbs TBD |
| SMP | `cpu_count_os = 1` | Stub a propósito |
| Claves | `users.db` **PBKDF2-HMAC-SHA256 (h2)**; h1 verify-only | — |
| Marca | Logo y UI propios | **0.1.0** / *instrumento*. **MIT `LICENSE`** |

**Hecho y cerrado:** Fases 0–11 del plan original (cimientos → x86_64 → tasks →
syscalls → FS → shell → boot BIOS opcional → devices stub → SMP stub → FB +
docs). El contrato [`phases/PHASES_4_11_CONTRACT.md`](phases/PHASES_4_11_CONTRACT.md)
es histórico.

**Parcial / avanzado:** Fase 12 (`LICENSE` MIT). Fase 13–15 (ELF, preempt,
Terminal ring 3). Fase 16 (BIOS documentado). Fase 17 (NX + ELF flags).
Fase 18 (TCP probe; SMP stub). Fases 20–24 en árbol; HID stub; MSC/UVC
necesitan hardware guest.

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
**Estado:** **hecha** (`LICENSE` MIT en la raíz)

| Pieza | Estado |
|---|---|
| Versión / codename / autor | Hecho |
| `LICENSE` en la raíz | **Hecho** (MIT / SPDX: MIT) |

**Hecho cuando:** hay un `LICENSE` en la raíz. **Cumplido.**

---

### Fase 13 — Un proceso ring 3 de verdad
**Prioridad:** P1  
**Estado:** hecha (ELF + spawn/exec + per-process CR3)

---

### Fase 14 — Preempt y teclado a la vez
**Prioridad:** P2  
**Estado:** **hecha en QEMU** (`phase14: preempt+ps2 ready`, `scripts/smoke-preempt.sh`).
Código ON; PS/2 IRQ1/12 contadores; mouse init log. Confirmación interactiva
en VirtualBox sigue recomendada cuando VBoxManage esté en PATH.

**Hecho cuando:** login y desktop responden con preempt ON. Criterio automatizado
en QEMU cumplido; VBox = prueba humana opcional.

---

### Fase 15 — Apps del dock en userland
**Prioridad:** P2  
**Estado:** **Terminal ring 3** (`user_term.elf`, console bind, `task_kill` al cerrar).
Otras apps del dock siguen ring 0.

**Hecho cuando:** Terminal sobrevive a kill del proceso. **Cumplido para Terminal.**

---

### Fase 16 — Boot autónomo
**Prioridad:** P4  
**Estado:** **documentado como producto** (`boot_protocol.md`, `USER.md`).
GRUB sigue siendo el default de `make` / `run-vbox.ps1` por comodidad.

---

### Fase 17 — Memoria y seguridad de kernel
**Prioridad:** P5 (fase); **P2 de hecho** para `prot` / W^X  
**Estado:** **NX + ELF flags hechos.** EFER.NXE; `PAGE_NX`; PT_LOAD honra
`PF_X`/`PF_W` (rechaza W+X); stack NX; `mmap` NX sin EXEC. Demand paging/COW
y SMAP siguen abiertos. Hash: **PBKDF2-HMAC-SHA256 (h2)**.

---

### Fase 18 — SMP y red (producto)
**Prioridad:** P5  
**Estado:** TCP SYN probe (`net_tcp_probe` / shell `tcp`). SMP stub.
virtio-net detect-only. Ping/DHCP siguen siendo el camino IP principal.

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
**Estado:** hecha en el compositor (ring 0).  
**Dependencias:** compositor actual. No exige ring 3 ni USB.

| Pieza | Hoy |
|---|---|
| Portapapeles | Ctrl+C / Ctrl+V en Terminal y Archivos |
| Captura | PrintScreen → `shot.bmp` (disco o RAM) |
| Notificaciones | Toast local |
| Bloqueo | Win+L; clave de la sesión |
| Arrastrar | Soltar un archivo de Archivos en la Terminal pega el nombre |

**Hecho cuando:** se copia texto, PrintScreen deja un archivo, lock vuelve al
desktop tras la clave. **Cumplido en código.**

---

### Fase 21 — USB de usuario (pendrive y HID)
**Prioridad:** P6  
**Estado:** MSC/BBB + FAT16/32 en código (`src/drivers/usb/msc.c`). HID USB no.  
**Dependencias:** EHCI (ya enumera). Isócrono no es de esta fase.

**Hecho cuando:** un USB mass-storage FAT aparece en Archivos. Detectar en serial
no cuenta. **Código listo; falta el palo en el guest.**

---

### Fase 22 — Audio
**Prioridad:** P6  
**Estado:** AC97 + volumen en Ajustes + PC speaker. HDA se detecta, no se
reproduce por verbs.  
**Dependencias:** 14.

**Hecho cuando:** el usuario oye el botón Probar (speaker siempre; AC97 si el
guest es AC97). QEMU: `make run` añade `-device AC97`.

---

### Fase 23 — Cámara (UVC)
**Prioridad:** P6  
**Estado:** app Cámara + EHCI isócrono + parseo UVC. Sin sensor el UI lo dice.
Capturar sin live hace PrintScreen (no finge un sensor).  
**Dependencias:** lista periódica EHCI (ahora se enciende al primer `usb_isoc_in`).

**Hecho cuando:** la ventana muestra el sensor UVC. Un icono no cuenta.
**Código listo; hace falta webcam USB 2.0 EHCI en el guest.**

---

### Fase 24 — Energía de máquina
**Prioridad:** P6  
**Estado:** batería ya no finge 100 %. Sleep = lock de sesión (no S3). Apagado UI
igual que antes.

**Hecho cuando:** la UI no miente sobre la batería. **Cumplido.** S3 resume sigue
abierto.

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

QEMU/VBox de prueba: `make run` monta `out/usb.img` (FAT16 + `hello.txt`) en EHCI.
Audio AC97. Webcam UVC si el hypervisor la pasa. El ratón de producto **sigue
siendo PS/2** hasta que HID USB tenga el mismo criterio que la Fase 14.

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
                   audio.c, usb/msc.c, usb/camera.c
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
| USB | EHCI control + bulk + isócrono; MSC/FAT y UVC en código | HID USB, xHCI; guest sin palo/cámara ≠ hecho |
| Audio | AC97 + PC speaker; volumen en Ajustes | HDA verbs; micrófono |
| Cámara | App + probe UVC + YUY2/MJPEG DC | Preview estable en todo sensor; videollamada |
| Portapapeles | Buffer de sesión; PrintScreen → `shot.bmp` | Nube / clipboards de otras VMs |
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
| Escritorio cotidiano | Copiar/pegar + captura + lock | Sí (ring 0) |
| USB de usuario | Pendrive en Archivos | Código sí; **hace falta el palo** |
| Audio | Se oye algo que el guest reprodujo | AC97/speaker sí; HDA no |
| Cámara | Preview UVC + foto a NosFS | Código sí; **hace falta sensor UVC** |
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
en las Fases **20–24**. 20 y 24 (batería honesta + lock) cumplen en el
compositor. 21–23 tienen drivers en el árbol; el criterio de hecho sigue
siendo el hardware del guest, no un preview fingido.
