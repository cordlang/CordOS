# Cómo verificar CordOS

Desde la raíz, en Linux x86_64, usa GNU Make 4.3 o posterior, GCC con soporte
para generar objetos de 32 y 64 bits, binutils, ASan, UBSan, Python 3 y Pillow.
La ruta SVG usa CairoSVG. Sin él, la compilación usa los PNG del repositorio.
Para BIOS se usa NASM del sistema o la copia incluida para Linux x86_64.

```sh
make test
make -B -j4 test-all
```

El segundo comando incluye el primero y fuerza la reconstrucción de los objetos
versionados en `out/`. Usa una copia de trabajo limpia para evitar mezclar
artefactos con cambios de código. Ambos comandos deben terminar con código 0.
Si LeakSanitizer indica que el proceso está bajo ptrace, ejecuta
`ASAN_OPTIONS=detect_leaks=0 make -B -j4 test-all`. Esto mantiene las comprobaciones
de direcciones y comportamiento indefinido. Registra que no se verificaron fugas.

## Casos automáticos

| Prueba | Resultado esperado | Qué constituye un fallo |
|---|---|---|
| `tests/host/test_core.c` | Las rutinas de cadenas y UTF-8 pasan las comprobaciones existentes | Salida distinta de cero |
| `memory.c` | 100 ciclos de 64 reservas alineadas conservan el contenido. Al liberar, se recupera el saldo inicial. El heap crece con páginas simuladas | Datos alterados, contadores que derivan, aceptar tamaño cero o una petición imposible |
| `memory.c` | A 1000 Hz, cinco millones de ticks equivalen a cinco millones de ms. Una superficie acumula y recorta cambios hasta consumirlos | Tiempo truncado, cambios perdidos, rectángulos fuera de la superficie |
| `boot.c` | Se acepta una cadena terminada y se descartan etiquetas truncadas o de tamaño incoherente | Se entrega una etiqueta inválida al consumidor |
| `display.c` | Dibujo RGB de 16, 24 y 32 bits con 0, 1 y 2 píxeles de relleno por fila. La fila vecina y las guardas se conservan | Escrituras fuera del área, geometría inválida aceptada o color incorrecto |
| `display.c` | Iconos, dock y ventana de prueba caben en nueve modos, incluidos 640×480, 3840×2160 y 600×1920 | Elementos fuera de pantalla o ventana encima del dock |
| `login.c` | En 221 alturas de 400 a 2160 px, el reloj, el logo, el campo y los botones respetan los límites comprobados | Reloj sobre el logo o controles fuera del campo o pantalla |
| `images.py` | Dos ELF con cabeceras Multiboot alineadas y suma válida, MBR de 512 bytes con firma, segunda etapa de 64 sectores, 120 iconos y tres imágenes de marca con píxeles visibles | Cabecera ausente, tamaño equivocado o imagen transparente |

Los binarios C nuevos devuelven un código distinto de cero al fallar. En
`memory.c` y `display.c` corresponde a la línea de la comprobación. Los avisos de
ASan y UBSan también detienen la ejecución. Las páginas, bloqueos y UART del
host son simulados. Estas pruebas no miden concurrencia real ni validan el
arranque, la apariencia de cada píxel o los controladores físicos.

## Verificación en máquina virtual

Instala GRUB para PC, xorriso y QEMU. Ejecuta `make check`, `make smoke-usb`
y `make run`. Para VirtualBox usa `make run-vbox`. Para la demo de texto ejecuta
`make -B ARCH=i386 CC=gcc LD=ld run`. Usa discos desechables y guarda los
registros serie y capturas junto con el commit, hipervisor, resolución efectiva,
idioma y pasos exactos para reproducir cualquier fallo.

1. Confirma que x86_64 llega a la sesión y que i386 muestra la consola de texto.
   Un reinicio, una pantalla negra o un bloqueo requieren investigación.
2. Prueba 640×480, 800×600, 1366×768, 1920×1080 y 4K cuando el adaptador lo
   permita. Verifica la resolución efectiva en el registro del framebuffer.
   Revisa bordes, parpadeos, franjas y recortes en cada cambio de pantalla.
3. Recorre idioma, bienvenida, red, login y escritorio en español e inglés.
   Escribe una contraseña larga e incorrecta. Los puntos y el cursor deben
   respetar la flecha. Repite con teclado y ratón y verifica el foco.
4. Abre las aplicaciones del dock. Arrastra las ventanas a las cuatro esquinas,
   superpón dos y cierra la superior. Comprueba que el fondo se repinta, que
   los botones coinciden con sus zonas de clic y que el dock queda accesible.
5. Repite con red y USB conectados y desconectados. El escritorio debe seguir
   respondiendo. Documenta cualquier dispositivo sin soporte por separado.
