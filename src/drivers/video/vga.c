/* Houston - VGA text mode console implementation */

#include "drivers/video/vga.h"
#include "arch/i386/io.h"

#define VGA_CURSOR_PORT_H  0x3D4
#define VGA_CURSOR_PORT_L  0x3D5

static uint32_t vga_cursor_pos = 0;

void vga_set_cursor(uint32_t pos) {
    if (pos >= VGA_ROWS * VGA_COLS) {
        pos = VGA_ROWS * VGA_COLS - 1;
    }

    outb(VGA_CURSOR_PORT_H, 14);
    outb(VGA_CURSOR_PORT_L, (uint8_t)(pos >> 8));

    outb(VGA_CURSOR_PORT_H, 15);
    outb(VGA_CURSOR_PORT_L, (uint8_t)pos);
}

uint32_t vga_get_cursor(void) {
    uint32_t pos = 0;

    outb(VGA_CURSOR_PORT_H, 14);
    pos = inb(VGA_CURSOR_PORT_L) << 8;

    outb(VGA_CURSOR_PORT_H, 15);
    pos |= inb(VGA_CURSOR_PORT_L);

    return pos;
}

static void vga_update_cursor(void) {
    vga_set_cursor(vga_cursor_pos);
}

void vga_goto(uint32_t row, uint32_t col) {
    if (row >= VGA_ROWS) row = VGA_ROWS - 1;
    if (col >= VGA_COLS) col = VGA_COLS - 1;
    vga_cursor_pos = row * VGA_COLS + col;
    vga_update_cursor();
}

void vga_putchar(char c) {
    volatile uint16_t *vga = VGA_VIDEO_MEM;

    switch (c) {
    case '\n':
        vga_cursor_pos = (vga_cursor_pos / VGA_COLS + 1) * VGA_COLS;
        break;

    case '\r':
        vga_cursor_pos -= vga_cursor_pos % VGA_COLS;
        break;

    case '\b':
        if (vga_cursor_pos > 0) {
            vga_cursor_pos--;
            vga[vga_cursor_pos] = (uint16_t)VGA_COLOR_LIGHT_GRAY << 8;
        }
        break;

    default:
        vga[vga_cursor_pos] = ((uint16_t)VGA_COLOR_LIGHT_GRAY << 8) | (uint8_t)c;
        vga_cursor_pos += 1;
        break;
    }

    /* Both a newline and a last-column write can advance past the screen. */
    if (vga_cursor_pos >= VGA_ROWS * VGA_COLS) {
        vga_scroll();
    }
    vga_update_cursor();
}

void vga_putstring(const char *s) {
    while (*s) {
        vga_putchar(*s);
        s++;
    }
}

void vga_clear(void) {
    volatile uint16_t *vga = VGA_VIDEO_MEM;
    uint32_t i;
    for (i = 0; i < VGA_ROWS * VGA_COLS; i++) {
        vga[i] = ((uint16_t)VGA_COLOR_LIGHT_GRAY << 8) | ' ';
    }
    vga_cursor_pos = 0;
    vga_update_cursor();
}

void vga_scroll(void) {
    volatile uint16_t *vga = VGA_VIDEO_MEM;
    uint32_t i;

    for (i = 0; i < (VGA_ROWS - 1) * VGA_COLS; i++) {
        vga[i] = vga[i + VGA_COLS];
    }

    for (i = (VGA_ROWS - 1) * VGA_COLS; i < VGA_ROWS * VGA_COLS; i++) {
        vga[i] = ((uint16_t)VGA_COLOR_LIGHT_GRAY << 8) | ' ';
    }

    vga_cursor_pos = (VGA_ROWS - 1) * VGA_COLS;
}
