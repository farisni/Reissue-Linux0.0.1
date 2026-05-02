// kernel/fb.c - Framebuffer text output
// Using Limine framebuffer protocol

#include <stdint.h>
#include <stddef.h>

// Limine framebuffer request structure
// This matches the Limine protocol specification
struct limine_framebuffer_request {
    uint64_t id[3];
    uint64_t revision;
    struct limine_framebuffer_response* response;
} __attribute__((aligned(16)));

struct limine_framebuffer_response {
    uint64_t framebuffer_count;
    uint64_t revision;
    struct limine_framebuffer* framebuffers[64];
};

struct limine_framebuffer {
    void* address;
    uint64_t width;
    uint64_t height;
    uint64_t pitch;
    uint16_t bpp;
    uint8_t memory_model;
    uint8_t red_mask_size;
    uint8_t red_mask_shift;
    uint8_t green_mask_size;
    uint8_t green_mask_shift;
    uint8_t blue_mask_size;
    uint8_t blue_mask_shift;
    uint8_t reserved[3];
    uint64_t edid_size;
    uint64_t edid;
} __attribute__((packed));

// Framebuffer request
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = {0x9d5827dcd991542d, 0xa3dd8b389f3a27c4, 0x8c694953b99399a8},
    .revision = 0
};

// Global framebuffer pointer
static struct limine_framebuffer* fb = NULL;

// Color constants
#define FB_COLOR_BLACK     0x00000000
#define FB_COLOR_WHITE     0x00FFFFFF
#define FB_COLOR_RED       0x00FF0000
#define FB_COLOR_GREEN     0x0000FF00
#define FB_COLOR_BLUE      0x000000FF
#define FB_COLOR_GRAY      0x00808080
#define FB_COLOR_LIGHTGRAY 0x00C0C0C0

// Current cursor position
static size_t cursor_x = 0;
static size_t cursor_y = 0;

// Get number of columns
static size_t get_cols(void) {
    if (!fb || fb->bpp < 32) return 80;  // Fallback
    return fb->width / 8;
}

// Get number of rows
static size_t get_rows(void) {
    if (!fb || fb->bpp < 32) return 25;  // Fallback
    return fb->height / 16;
}

// Put a pixel at (x, y)
static void put_pixel(size_t x, size_t y, uint32_t color) {
    if (!fb || fb->bpp < 32) return;
    if (x >= fb->width || y >= fb->height) return;

    uint32_t* pixel = (uint32_t*)((uintptr_t)fb->address + y * fb->pitch + x * 4);
    *pixel = color;
}

// Draw a character at (x, y) using simple 8x16 font
static void draw_char(size_t x, size_t y, char c, uint32_t fg, uint32_t bg) {
    // Simple 8x16 font for ASCII characters
    static const uint16_t font[128][8] = {
        [' '] = {0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
        ['A'] = {0x3C66, 0x667E, 0x6666, 0x6666, 0x663C, 0x0000, 0x0000, 0x0000},
        ['B'] = {0x7C66, 0x6666, 0x7C66, 0x6666, 0x667C, 0x0000, 0x0000, 0x0000},
        ['C'] = {0x3C66, 0x60C0, 0x60C0, 0x6066, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['D'] = {0x7860, 0x6060, 0x6066, 0x667C, 0x7860, 0x0000, 0x0000, 0x0000},
        ['E'] = {0x7E60, 0x607C, 0x6060, 0x6060, 0x7E00, 0x0000, 0x0000, 0x0000},
        ['F'] = {0x7E60, 0x607C, 0x6060, 0x6060, 0x6000, 0x0000, 0x0000, 0x0000},
        ['G'] = {0x3C66, 0x60C0, 0x60CE, 0x6666, 0x3E00, 0x0000, 0x0000, 0x0000},
        ['H'] = {0x6666, 0x6666, 0x7E66, 0x6666, 0x6666, 0x0000, 0x0000, 0x0000},
        ['I'] = {0x7E18, 0x1818, 0x1818, 0x1818, 0x7E00, 0x0000, 0x0000, 0x0000},
        ['J'] = {0x1E0C, 0x0C0C, 0xCCCC, 0xCCCC, 0x7800, 0x0000, 0x0000, 0x0000},
        ['K'] = {0x6666, 0x6678, 0x7070, 0x7866, 0x6666, 0x0000, 0x0000, 0x0000},
        ['L'] = {0x6060, 0x6060, 0x6060, 0x6060, 0x7E00, 0x0000, 0x0000, 0x0000},
        ['M'] = {0xC6E6, 0xF6FE, 0xD6C6, 0xC6C6, 0xC6C6, 0x0000, 0x0000, 0x0000},
        ['N'] = {0xE666, 0x767E, 0x3E36, 0x3666, 0x6666, 0x0000, 0x0000, 0x0000},
        ['O'] = {0x3C66, 0x66C6, 0xC6C6, 0xC666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['P'] = {0x7C66, 0x6666, 0x667C, 0x6060, 0x6000, 0x0000, 0x0000, 0x0000},
        ['Q'] = {0x3C66, 0x66C6, 0xC6DE, 0xD666, 0x3C06, 0x0000, 0x0000, 0x0000},
        ['R'] = {0x7C66, 0x6666, 0x667C, 0x7866, 0x6666, 0x0000, 0x0000, 0x0000},
        ['S'] = {0x3C66, 0x603C, 0x0606, 0x0666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['T'] = {0x7E18, 0x1818, 0x1818, 0x1818, 0x1800, 0x0000, 0x0000, 0x0000},
        ['U'] = {0x6666, 0x6666, 0x6666, 0x6666, 0x7E00, 0x0000, 0x0000, 0x0000},
        ['V'] = {0x6666, 0x6666, 0x6666, 0x3C3C, 0x1800, 0x0000, 0x0000, 0x0000},
        ['W'] = {0xC6C6, 0xC6C6, 0xD6D6, 0xFE7E, 0xEE66, 0x0000, 0x0000, 0x0000},
        ['X'] = {0xC6C6, 0x6C38, 0x3810, 0x386C, 0xC6C6, 0x0000, 0x0000, 0x0000},
        ['Y'] = {0x6666, 0x6666, 0x663C, 0x1818, 0x1800, 0x0000, 0x0000, 0x0000},
        ['Z'] = {0x7E06, 0x0C18, 0x3020, 0x6060, 0x7E00, 0x0000, 0x0000, 0x0000},
        ['0'] = {0x3C66, 0x666E, 0x7666, 0x6666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['1'] = {0x1818, 0x3818, 0x1818, 0x1818, 0x7E00, 0x0000, 0x0000, 0x0000},
        ['2'] = {0x3C66, 0x060C, 0x3060, 0x6066, 0x7E00, 0x0000, 0x0000, 0x0000},
        ['3'] = {0x3C66, 0x0606, 0x1C06, 0x0666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['4'] = {0x060C, 0x1830, 0x607E, 0x0606, 0x0600, 0x0000, 0x0000, 0x0000},
        ['5'] = {0x7E60, 0x607C, 0x0606, 0x0666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['6'] = {0x1C06, 0x0606, 0x3E66, 0x6666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['7'] = {0x7E66, 0x060C, 0x1818, 0x1818, 0x1800, 0x0000, 0x0000, 0x0000},
        ['8'] = {0x3C66, 0x663C, 0x6666, 0x6666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['9'] = {0x3C66, 0x6666, 0x3E06, 0x0666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['.'] = {0x0000, 0x0000, 0x0000, 0x0000, 0x0030, 0x0030, 0x0000, 0x0000},
        ['-'] = {0x0000, 0x0000, 0x3E00, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
        [':'] = {0x0000, 0x0030, 0x0030, 0x0000, 0x0030, 0x0030, 0x0000, 0x0000},
        ['/'] = {0x0606, 0x0C0C, 0x1838, 0x3030, 0x6060, 0x0000, 0x0000, 0x0000},
        ['\\']= {0x6060, 0x3030, 0x1838, 0x0C0C, 0x0606, 0x0000, 0x0000, 0x0000},
        ['!'] = {0x0000, 0x0018, 0x0018, 0x0018, 0x0018, 0x0018, 0x0000, 0x0018},
        ['?'] = {0x3C66, 0x0606, 0x0C18, 0x1800, 0x1800, 0x0000, 0x0000, 0x0000},
        [','] = {0x0000, 0x0000, 0x0000, 0x0000, 0x0030, 0x0030, 0x0060, 0x0000},
        ['('] = {0x0018, 0x000C, 0x0C0C, 0x0C0C, 0x0C0C, 0x000C, 0x0018, 0x0000},
        [')'] = {0x1800, 0x0C00, 0x0C0C, 0x0C0C, 0x0C0C, 0x000C, 0x1800, 0x0000},
        ['['] = {0x001E, 0x0018, 0x0018, 0x0018, 0x0018, 0x0018, 0x001E, 0x0000},
        [']'] = {0x001E, 0x0006, 0x0006, 0x0006, 0x0006, 0x0006, 0x001E, 0x0000},
        ['{'] = {0x000E, 0x000C, 0x0C3C, 0x0C0C, 0x3C0C, 0x000C, 0x000E, 0x0000},
        ['}'] = {0x0E00, 0x0C00, 0x3C0C, 0x0C0C, 0x0C3C, 0x000C, 0x0E00, 0x0000},
        ['<'] = {0x000C, 0x0030, 0x00C0, 0x0300, 0x00C0, 0x0030, 0x000C, 0x0000},
        ['>'] = {0x0060, 0x0018, 0x000C, 0x0006, 0x000C, 0x0018, 0x0060, 0x0000},
        ['\'']= {0x0018, 0x0018, 0x0018, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
        ['"'] = {0x3636, 0x3636, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
        ['#'] = {0x3636, 0x7F36, 0x3636, 0x367F, 0x3636, 0x0000, 0x0000, 0x0000},
        ['$'] = {0x3C66, 0x607C, 0x0606, 0x0666, 0x3C00, 0x0000, 0x0000, 0x0000},
        ['%'] = {0x0036, 0x3618, 0x0600, 0x1800, 0x1836, 0x3600, 0x0000, 0x0000},
        ['&'] = {0x1E30, 0x301C, 0x3636, 0x1E06, 0x3E00, 0x0000, 0x0000, 0x0000},
        ['*'] = {0x3E66, 0x3C18, 0x3C66, 0x3E00, 0x0000, 0x0000, 0x0000, 0x0000},
        ['+'] = {0x0018, 0x0018, 0x7E18, 0x0018, 0x0000, 0x0000, 0x0000, 0x0000},
        ['='] = {0x0000, 0x3E00, 0x003E, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
        ['@'] = {0x3C66, 0x7E60, 0x6E6E, 0x6060, 0x3E00, 0x0000, 0x0000, 0x0000},
        ['^'] = {0x1818, 0x0C00, 0x0600, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
        ['~'] = {0x0000, 0x3E6C, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
    };

    // Handle unprintable or unsupported characters
    if (c < 0 || c >= 128 || font[c][0] == 0) {
        c = '?';
    }

    // Draw the 8x16 character
    for (size_t row = 0; row < 16; row++) {
        uint16_t font_row = font[c][row];
        for (size_t col = 0; col < 8; col++) {
            uint32_t color = (font_row & (0x8000 >> col)) ? fg : bg;
            put_pixel(x + col, y + row, color);
        }
    }
}

// Scroll the screen
static void scroll(void) {
    size_t rows = get_rows();

    // Move everything up one row
    if (fb && fb->bpp >= 32) {
        for (size_t y = 0; y < (rows - 1) * 16; y++) {
            uint32_t* src = (uint32_t*)((uintptr_t)fb->address + (y + 16) * fb->pitch);
            uint32_t* dst = (uint32_t*)((uintptr_t)fb->address + y * fb->pitch);
            for (size_t x = 0; x < fb->width; x++) {
                dst[x] = src[x];
            }
        }

        // Clear the last row
        for (size_t y = (rows - 1) * 16; y < rows * 16; y++) {
            uint32_t* dst = (uint32_t*)((uintptr_t)fb->address + y * fb->pitch);
            for (size_t x = 0; x < fb->width; x++) {
                dst[x] = FB_COLOR_BLACK;
            }
        }
    }

    cursor_y--;
}

// Clear the framebuffer
void framebuffer_clear(void) {
    if (!fb || fb->bpp < 32) return;

    for (size_t y = 0; y < fb->height; y++) {
        for (size_t x = 0; x < fb->width; x++) {
            put_pixel(x, y, FB_COLOR_BLACK);
        }
    }

    cursor_x = 0;
    cursor_y = 0;
}

// Put a character to the framebuffer
void framebuffer_putchar(char c) {
    if (!fb || fb->bpp < 32) return;

    size_t cols = get_cols();
    size_t rows = get_rows();

    if (c == '\n') {
        cursor_x = 0;
        cursor_y++;
    } else if (c == '\r') {
        cursor_x = 0;
    } else if (c == '\b') {
        if (cursor_x > 0) {
            cursor_x--;
            draw_char(cursor_x * 8, cursor_y * 16, ' ', FB_COLOR_LIGHTGRAY, FB_COLOR_BLACK);
        }
    } else if (c == '\t') {
        cursor_x = (cursor_x + 8) & ~7;
    } else if (c >= ' ') {
        draw_char(cursor_x * 8, cursor_y * 16, c, FB_COLOR_LIGHTGRAY, FB_COLOR_BLACK);
        cursor_x++;
    }

    // Handle scrolling
    if (cursor_x >= cols) {
        cursor_x = 0;
        cursor_y++;
    }

    if (cursor_y >= rows) {
        scroll();
    }
}

// Put a null-terminated string to the framebuffer
void framebuffer_puts(const char* s) {
    if (!s) return;

    while (*s) {
        framebuffer_putchar(*s);
        s++;
    }
}

// Initialize the framebuffer
void framebuffer_init(void) {
    // Get framebuffer from Limine
    struct limine_framebuffer_response* response = framebuffer_request.response;

    if (!response || response->framebuffer_count < 1) {
        // No framebuffer available - hang
        while (1) {
            __asm__ volatile("hlt");
        }
    }

    fb = response->framebuffers[0];

    // Clear the screen
    framebuffer_clear();
}