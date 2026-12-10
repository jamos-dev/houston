/* Houston - Formatted console output implementation */

#include "printk.h"
#include "vga.h"
#include "io.h"

#include <stdarg.h>

static void printk_putchar(char c) {
    vga_putchar(c);
}

static void printk_putstring(const char *s) {
    while (*s) {
        printk_putchar(*s);
        s++;
    }
}

static char hex_digit(unsigned int n) {
    if (n <= 9) return '0' + n;
    return 'a' + (n - 10);
}

static void printk_hex(unsigned int value, unsigned int digits) {
    char buf[9];
    int i;
    for (i = digits - 1; i >= 0; i--) {
        buf[digits - 1 - i] = hex_digit((value >> (i * 4)) & 0xF);
    }
    buf[digits] = '\0';
    printk_putstring(buf);
}

static void printk_decimal_padded(unsigned int value, unsigned int digits) {
    char buf[11];
    int i;
    unsigned int tmp = value;
    int count = 0;

    if (tmp == 0) {
        count = 1;
    } else {
        while (tmp > 0) {
            count++;
            tmp /= 10;
        }
    }

    for (i = digits - 1; i >= count; i--) {
        buf[digits - 1 - i] = '0';
    }
    for (; i >= 0; i--) {
        buf[digits - 1 - i] = '0' + (value % 10);
        value /= 10;
    }
    buf[digits] = '\0';
    printk_putstring(buf);
}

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

static void printk_signed(int value) {
    if (value < 0) {
        printk_putchar('-');
        printk_decimal((unsigned int)(-value));
    } else {
        printk_decimal((unsigned int)value);
    }
}

static void printk_ptr(void *ptr) {
    printk_putstring("0x");
    printk_hex((unsigned int)ptr, 8);
}

int printk(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);

    while (*fmt) {
        if (*fmt == '%') {
            fmt++;

            unsigned int width = 0;
            int has_width = 0;
            while (*fmt >= '0' && *fmt <= '9') {
                has_width = 1;
                width = width * 10 + (*fmt - '0');
                fmt++;
            }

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
                if (has_width && width > 0) {
                    printk_decimal_padded(val, width);
                } else {
                    printk_decimal(val);
                }
                break;
            }
            case 'x': {
                unsigned int val = va_arg(ap, unsigned int);
                unsigned int digits = has_width ? width : 8;
                printk_hex(val, digits);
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
