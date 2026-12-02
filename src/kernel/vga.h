/* Houston - VGA text mode console header */

#ifndef VGA_H
#define VGA_H

/* VGA text mode memory */
#define VGA_VIDEO_MEM  ((volatile unsigned short *)0xB8000)

/* VGA dimensions */
#define VGA_COLS  80
#define VGA_ROWS  25

/* Color attributes */
#define VGA_COLOR_BLACK       0x0
#define VGA_COLOR_BLUE        0x1
#define VGA_COLOR_GREEN       0x2
#define VGA_COLOR_CYAN        0x3
#define VGA_COLOR_RED         0x4
#define VGA_COLOR_MAGENTA     0x5
#define VGA_COLOR_BROWN       0x6
#define VGA_COLOR_LIGHT_GRAY  0x7
#define VGA_COLOR_DARK_GRAY   0x8
#define VGA_COLOR_LIGHT_BLUE  0x9
#define VGA_COLOR_LIGHT_GREEN 0xA
#define VGA_COLOR_LIGHT_CYAN  0xB
#define VGA_COLOR_LIGHT_RED   0xC
#define VGA_COLOR_LIGHT_MAGENTA 0xD
#define VGA_COLOR_LIGHT_BROWN 0xE
#define VGA_COLOR_WHITE       0xF

/* Background shift */
#define VGA_COLOR_BG(color)   ((color) << 4)

/* Foreground + background */
#define VGA_COLOR(fg, bg)     (((fg) << 4) | (bg))

/* Cursor position */
void vga_set_cursor(unsigned int pos);
unsigned int vga_get_cursor(void);

/* Character output */
void vga_putchar(char c);
void vga_putstring(const char *s);

/* Screen management */
void vga_clear(void);
void vga_scroll(void);

/* Cursor position */
void vga_goto(unsigned int row, unsigned int col);

#endif /* VGA_H */
