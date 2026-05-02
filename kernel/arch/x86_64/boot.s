; boot.s - Kernel entry point for x86_64
; This is the first code executed when Limine loads the kernel

section .text
global _start

extern kernel_main
extern framebuffer_init
extern framebuffer_puts

_start:
    ; Limine passes us:
    ; RDI = Boot info address
    ; RSP = Stack pointer (already set up by Limine)

    ; Save the boot info pointer for later use
    mov [boot_info_ptr], rdi

    ; Initialize the framebuffer
    call framebuffer_init

    ; Print startup message
    mov rdi, startup_msg
    call framebuffer_puts

    ; Jump to the kernel main function
    call kernel_main

    ; If we get here, kernel_main returned - hang
    cli
.hang:
    hlt
    jmp .hang

; Data
section .data
startup_msg:
    db "Reissue Linux 0.0.1 - Kernel starting...", 0

boot_info_ptr:
    dq 0