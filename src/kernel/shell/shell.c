#include <stdbool.h>
#include <stddef.h>
#include "kernel/shell/shell.h"
#include "kernel/console/printk.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"
#include "lib/string.h"
#include "arch/i386/cpu.h"
#include "arch/i386/pit.h"
#include "arch/i386/reboot.h"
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

static void shell_cmd_help(int argc)
{
    if (argc != 1) {
        printk("Usage: help\n");
        return;
    }

    printk("Available commands:\n");
    printk("  help   - Show available commands\n");
    printk("  clear  - Clear the screen\n");
    printk("  ticks  - Show system tick count\n");
    printk("  mem    - Show memory statistics\n");
    printk("  reboot - Restart the system\n");
    printk("  halt   - Halt the CPU\n");
}

static void shell_cmd_clear(int argc)
{
    if (argc != 1) {
        printk("Usage: clear\n");
        return;
    }

    vga_clear();
}

static void shell_cmd_ticks(int argc)
{
    if (argc != 1) {
        printk("Usage: ticks\n");
        return;
    }

    printk("Ticks: %u\n", pit_get_ticks());
}

static void shell_cmd_mem(int argc)
{
    if (argc != 1) {
        printk("Usage: mem\n");
        return;
    }

    /* Sample both managers with IRQs masked, then restore IF before output. */
    heap_stats_t heap;
    uint32_t flags = cpu_interrupts_save();
    uint32_t capacity = pmm_get_total_frames();
    uint32_t used = pmm_get_used_frames();
    uint32_t free_frames = pmm_get_free_frames();
    bool heap_ok = heap_get_stats(&heap);
    cpu_interrupts_restore(flags);

    printk("\nPhysical Memory (PMM)\n");
    printk("  Frame size:       %u bytes\n", PMM_PAGE_SIZE);
    printk("  Bitmap capacity:  %u frames\n", capacity);
    printk("  Used/unavailable: %u frames\n", used);
    printk("  Free frames:      %u\n", free_frames);
    printk("  Free memory:      %u KiB\n", free_frames * (PMM_PAGE_SIZE / 1024u));

    printk("\nKernel Heap\n");
    if (!heap_ok) {
        printk("  Statistics unavailable\n");
        return;
    }
    printk("  Total:            %u bytes\n", (uint32_t)heap.total_bytes);
    printk("  Used payload:     %u bytes\n", (uint32_t)heap.used_bytes);
    printk("  Free payload:     %u bytes\n", (uint32_t)heap.free_bytes);
    printk("  Metadata:         %u bytes\n", (uint32_t)heap.metadata_bytes);
    printk("  Blocks:           %u\n", (uint32_t)heap.block_count);
    printk("  Free blocks:      %u\n", (uint32_t)heap.free_block_count);
}

static void shell_cmd_reboot(int argc)
{
    if (argc != 1) {
        printk("Usage: reboot\n");
        return;
    }

    printk("Rebooting...\n");
    cpu_reboot();
    printk("Reboot failed: controller busy\n");
}

static void shell_cmd_halt(int argc)
{
    if (argc != 1) {
        printk("Usage: halt\n");
        return;
    }

    printk("System halted.\n");
    cpu_interrupts_disable();
    cpu_halt();
}

static void shell_execute(int argc, char **argv)
{
    if (argc < 0) {
        printk("Too many arguments\n");
        return;
    }
    if (argc == 0) {
        return;
    }

    /* Include the terminator so a prefix cannot match a command. */
    if (strncmp(argv[0], "help", sizeof("help")) == 0) {
        shell_cmd_help(argc);
    } else if (strncmp(argv[0], "clear", sizeof("clear")) == 0) {
        shell_cmd_clear(argc);
    } else if (strncmp(argv[0], "ticks", sizeof("ticks")) == 0) {
        shell_cmd_ticks(argc);
    } else if (strncmp(argv[0], "mem", sizeof("mem")) == 0) {
        shell_cmd_mem(argc);
    } else if (strncmp(argv[0], "reboot", sizeof("reboot")) == 0) {
        shell_cmd_reboot(argc);
    } else if (strncmp(argv[0], "halt", sizeof("halt")) == 0) {
        shell_cmd_halt(argc);
    } else {
        printk("Unknown command: %s\n", argv[0]);
    }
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
            int argc = shell_parse_line(line_buffer, argv);
            shell_execute(argc, argv);
            shell_clear_line();
            shell_print_prompt();
        }
    }
}
