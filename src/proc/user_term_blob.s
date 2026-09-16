.section .rodata
.global user_term_elf_start
.global user_term_elf_end
.align 8
user_term_elf_start:
.incbin "out/user_term.elf"
user_term_elf_end:
