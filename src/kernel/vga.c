/* Houston - VGA text mode console implementation */

#include "vga.h"
#include "io.h"

/* VGA cursor registers */
#define VGA_CURSOR_PORT_H  0x3D4
#define VGA_CURSOR_PORT_L  0x3D5

/* Cursor position in character cells (0-1999) */
static unsigned int vga_cursor_pos = 0;

void vga_set_cursor(unsigned int pos) {
    /* Clamp to last valid character position on screen (row 24, col 79 = 1999) */
    if (pos > (VGA_ROWS * VGA_COLS) - 1) {
        pos = (VGA_ROWS * VGA_COLS) - 1;
    }

    /* Send high byte */
    outb(VGA_CURSOR_PORT_H, 14);
    outb(VGA_CURSOR_PORT_L, (pos >> 8) & 0xFF);

    /* Send low byte */
    outb(VGA_CURSOR_PORT_H, 15);
    outb(VGA_CURSOR_PORT_L, pos & 0xFF);
}

unsigned int vga_get_cursor(void) {
    unsigned int pos = 0;

    /* Read high byte */
    outb(VGA_CURSOR_PORT_H, 14);
    pos = inb(VGA_CURSOR_PORT_L) << 8;

    /* Read low byte */
    outb(VGA_CURSOR_PORT_H, 15);
    pos |= inb(VGA_CURSOR_PORT_L);

    return pos;
}

static void vga_update_cursor(void) {
    vga_set_cursor(vga_cursor_pos);
}

void vga_goto(unsigned int row, unsigned int col) {
    if (row >= VGA_ROWS) row = VGA_ROWS - 1;
    if (col >= VGA_COLS) col = VGA_COLS - 1;
    vga_cursor_pos = row * VGA_COLS + col;
    vga_update_cursor();
}

void vga_putchar(char c) {
    volatile unsigned short *vga = VGA_VIDEO_MEM;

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
            vga[vga_cursor_pos] = (unsigned short)VGA_COLOR_LIGHT_GRAY << 8;
        }
        break;

    default:
        if (vga_cursor_pos >= VGA_ROWS * VGA_COLS) {
            vga_scroll();
            /* Cursor should be at the beginning of the last line (row 24, col 0) */
            vga_cursor_pos = (VGA_ROWS - 1) * VGA_COLS;
        }
        vga[vga_cursor_pos] = ((unsigned short)VGA_COLOR_LIGHT_GRAY << 8) | (unsigned char)c;
        vga_cursor_pos += 1;
        break;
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
    volatile unsigned short *vga = VGA_VIDEO_MEM;
    for (unsigned int i = 0; i < VGA_ROWS * VGA_COLS; i++) {
        vga[i] = ((unsigned short)VGA_COLOR_BLACK << 8) | ' ';
    }
    vga_cursor_pos = 0;
    vga_update_cursor();
}

void vga_scroll(void) {
    volatile unsigned short *vga = VGA_VIDEO_MEM;
    unsigned int i;

    /* Shift all lines up by one */
    for (i = 0; i < (VGA_ROWS - 1) * VGA_COLS; i++) {
        vga[i] = vga[i + VGA_COLS];
    }

    /* Clear last line with spaces (not null characters) */
    for (i = (VGA_ROWS - 1) * VGA_COLS; i < VGA_ROWS * VGA_COLS; i++) {
        vga[i] = ((unsigned short)VGA_COLOR_BLACK << 8) | ' ';
    }

    /* After scrolling, cursor must be at the beginning of the last line */
    vga_cursor_pos = (VGA_ROWS - 1) * VGA_COLS;
}
