// kernel/main.c - Main kernel entry point

#include <stdint.h>

// External functions
extern void framebuffer_puts(const char* s);
extern void framebuffer_putchar(char c);

// Kernel main function
void kernel_main(void) {
    // Clear screen first
    framebuffer_puts("\n\n\n");

    // Display welcome message
    framebuffer_puts("========================================");
    framebuffer_puts("Reissue Linux 0.0.1");
    framebuffer_puts("========================================");
    framebuffer_puts("");
    framebuffer_puts("Phase 1: UEFI Boot & Long Mode");
    framebuffer_puts("Status: COMPLETE");
    framebuffer_puts("");
    framebuffer_puts("Hello from Reissue Linux 0.0.1!");
    framebuffer_puts("");
    framebuffer_puts("Testing text output...");
    framebuffer_puts("ABCDEFGHIJKLMNOPQRSTUVWXYZ");
    framebuffer_puts("abcdefghijklmnopqrstuvwxyz");
    framebuffer_puts("0123456789");
    framebuffer_puts("!@#$%^&*()");
    framebuffer_puts("");
    framebuffer_puts("System initialized successfully!");
    framebuffer_puts("Now entering idle loop...");
    framebuffer_puts("");
    framebuffer_puts("Press Ctrl+A+C to exit QEMU");
    framebuffer_puts("");

    // Count iterations
    uint64_t counter = 0;

    // Idle loop
    while (1) {
        __asm__ volatile("hlt");

        counter++;

        // Print counter every 0x10000 iterations
        if ((counter & 0xFFFF) == 0) {
            framebuffer_puts("Tick: ");
            framebuffer_putchar('0' + ((counter >> 16) & 0xF));
            framebuffer_putchar('\n');
        }
    }
}