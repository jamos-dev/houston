#include <stdbool.h>
#include "kernel/shell/shell.h"
#include "arch/i386/cpu.h"
#include "drivers/input/keyboard.h"

/* Reserve one byte for the terminating NUL. */
#define SHELL_LINE_SIZE 128u

static char line_buffer[SHELL_LINE_SIZE];
static unsigned line_length;
static bool line_ready;

/* Count all input bytes, including those ignored by the line editor. */
static volatile char last_char;
static volatile uint32_t char_count;

static void shell_clear_line(void)
{
    line_length = 0;
    line_buffer[0] = '\0';
    line_ready = false;
}

void shell_init(void)
{
    shell_clear_line();
}

static void shell_process_char(char ch)
{
    if (ch == '\n') {
        line_ready = true;
    } else if (ch == '\b') {
        if (line_length > 0) {
            --line_length;
            line_buffer[line_length] = '\0';
        }
    } else if (ch >= ' ' && ch <= '~' && line_length < SHELL_LINE_SIZE - 1) {
        line_buffer[line_length++] = ch;
        line_buffer[line_length] = '\0';
    }
}

void shell_run(void)
{
    for (;;) {
        char ch;

        /* Keep IF clear from the empty check through the start of STI/HLT. */
        cpu_interrupts_disable();
        if (!keyboard_try_read(&ch)) {
            cpu_enable_and_halt();
            continue;
        }

        cpu_interrupts_enable();
        last_char = ch;
        ++char_count;
        shell_process_char(ch);
        if (line_ready) {
            /* Command processing will be added before clearing the line. */
            shell_clear_line();
        }
    }
}
