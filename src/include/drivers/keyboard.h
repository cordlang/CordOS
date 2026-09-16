#ifndef CORDOS_KEYBOARD_H
#define CORDOS_KEYBOARD_H

#include "types.h"

void keyboard_init(void);
bool keyboard_has_char(void);
u32 keyboard_get_codepoint(void);
/* ASCII compatibility helper; non-ASCII codepoints become '?'. */
char keyboard_getchar(void);
bool keyboard_ctrl_down(void);
bool keyboard_gui_down(void);
/* Fase 14: IRQ1 activity under preempt. */
u32 keyboard_irq_count(void);

#endif
