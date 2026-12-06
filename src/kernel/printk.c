/* Houston - Formatted console output implementation */

#include "printk.h"
#include "vga.h"
#include "io.h"

/* Use standard variadic argument macros from <stdarg.h>.
 * GCC provides these for freestanding i386 without libc.
 */
#include <stdarg.h>

/* Write a single character via printk */
static void printk_putchar(char c) {
    vga_putchar(c);
}

/* Write a string via printk */
static void printk_putstring(const char *s) {
    while (*s) {
        printk_putchar(*s);
        s++;
    }
}

/* Convert a digit to character */
static char hex_digit(unsigned int n) {
    if (n <= 9) return '0' + n;
    return 'a' + (n - 10);
}

/* Print hex number with fixed width */
static void printk_hex(unsigned int value, unsigned int digits) {
    char buf[9];
    int i;
    for (i = digits - 1; i >= 0; i--) {
        buf[digits - 1 - i] = hex_digit((value >> (i * 4)) & 0xF);
    }
    buf[digits] = '\0';
    printk_putstring(buf);
}

/* Print decimal number (unsigned).
 * Start writing at index 9, leave buf[10] as '\0'.
 * This prevents the first digit from overwriting the terminator.
 */
static void printk_decimal(unsigned int value) {
    char buf[11];
    int i = 9;

    buf[10] = '\0';

    do {
        buf[i--] = '0' + (value % 10);
        value /= 10;
    } while (value > 0);

    printk_putstring(&buf[i + 1]);
}

/* Print signed decimal number.
 * GCC passes int as 4 bytes on i386, so we read as unsigned int
 * and handle sign manually.
 */
static void printk_signed(int value) {
    if (value < 0) {
        printk_putchar('-');
        printk_decimal((unsigned int)(-value));
    } else {
        printk_decimal((unsigned int)value);
    }
}

/* Print a pointer/address */
static void printk_ptr(void *ptr) {
    printk_putstring("0x");
    printk_hex((unsigned int)ptr, 8);
}

/* Formatted print */
int printk(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);

    while (*fmt) {
        if (*fmt == '%') {
            fmt++;
            switch (*fmt) {
            case 's': {
                const char *s = va_arg(ap, const char *);
                printk_putstring(s ? s : "(null)");
                break;
            }
            case 'd': {
                int val = va_arg(ap, int);
                printk_signed(val);
                break;
            }
            case 'u': {
                unsigned int val = va_arg(ap, unsigned int);
                printk_decimal(val);
                break;
            }
            case 'x': {
                unsigned int val = va_arg(ap, unsigned int);
                printk_hex(val, 8);
                break;
            }
            case 'p': {
                void *ptr = va_arg(ap, void *);
                printk_ptr(ptr);
                break;
            }
            case '%': {
                printk_putchar('%');
                break;
            }
            default: {
                printk_putchar('?');
                printk_putchar(*fmt);
                break;
            }
            }
        } else {
            printk_putchar(*fmt);
        }
        fmt++;
    }

    va_end(ap);
    return 0;
}
