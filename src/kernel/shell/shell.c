#include <stdbool.h>
#include <stddef.h>
#include "kernel/shell/shell.h"
#include "arch/i386/cpu.h"
#include "drivers/input/keyboard.h"
#include "drivers/video/vga.h"

#define SHELL_PROMPT "Houston> "

/* Reserve one byte for the terminating NUL. */
#define SHELL_LINE_SIZE 128u
/* Count the command name as the first argument. */
#define SHELL_MAX_ARGS 16

static char line_buffer[SHELL_LINE_SIZE];
static unsigned line_length;
static bool line_ready;

/* Count all input bytes, including those ignored by the line editor. */
static volatile char last_char;
static volatile uint32_t char_count;
/* Temporary parser result for GDB until command dispatch is available. */
static volatile int last_argc;

static void shell_print_prompt(void)
{
    vga_putstring(SHELL_PROMPT);
}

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
        vga_putchar('\n');
        line_ready = true;
    } else if (ch == '\b') {
        if (line_length > 0) {
            --line_length;
            line_buffer[line_length] = '\0';
            vga_putchar('\b');
        }
    } else if (ch >= ' ' && ch <= '~' && line_length < SHELL_LINE_SIZE - 1) {
        line_buffer[line_length++] = ch;
        line_buffer[line_length] = '\0';
        vga_putchar(ch);
    }
}

/* Split a writable C string in place. argv needs SHELL_MAX_ARGS + 1 slots.
 * On overflow return -1 and expose no partial command.
 */
static int shell_parse_line(char *line, char **argv)
{
    int argc = 0;

    while (*line != '\0') {
        if (*line == ' ') {
            ++line;
            continue;
        }
        if (argc == SHELL_MAX_ARGS) {
            argv[0] = NULL;
            return -1;
        }

        argv[argc++] = line;
        while (*line != '\0' && *line != ' ') {
            ++line;
        }
        if (*line == ' ') {
            *line++ = '\0';
        }
    }
    argv[argc] = NULL;
    return argc;
}

void shell_run(void)
{
    vga_putchar('\n');
    shell_print_prompt();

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
            char *argv[SHELL_MAX_ARGS + 1];
            last_argc = shell_parse_line(line_buffer, argv);
            shell_clear_line();
            shell_print_prompt();
        }
    }
}
