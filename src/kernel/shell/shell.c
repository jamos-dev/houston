#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "kernel/shell/shell.h"
#include "kernel/console/printk.h"
#include "kernel/fs.h"
#include "kernel/fat16.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"
#include "lib/string.h"
#include "arch/i386/cpu.h"
#include "arch/i386/pit.h"
#include "arch/i386/reboot.h"
#include "drivers/ata.h"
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
static bool line_overflow;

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
    line_overflow = false;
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
    } else if (ch >= ' ' && ch <= '~') {
        if (line_length >= SHELL_LINE_SIZE - 1) {
            /* Backspace cannot recover discarded input. Reject this line on Enter. */
            line_overflow = true;
            return;
        }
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

static void shell_print_fs_error(enum fs_result result)
{
    const char *message;
    switch (result) {
    case FS_OK:
    case FS_END:
        return;
    case FS_ERR_INVALID_ARGUMENT: message = "Invalid argument"; break;
    case FS_ERR_INVALID_PATH:     message = "Invalid path"; break;
    case FS_ERR_NOT_FOUND:        message = "File not found"; break;
    case FS_ERR_NOT_DIRECTORY:    message = "Not a directory"; break;
    case FS_ERR_IS_DIRECTORY:     message = "Is a directory"; break;
    case FS_ERR_EXISTS:           message = "Already exists"; break;
    case FS_ERR_DIR_FULL:         message = "Directory full"; break;
    case FS_ERR_DEPTH_LIMIT:      message = "Depth limit exceeded"; break;
    case FS_ERR_FILE_TOO_LARGE:   message = "File too large"; break;
    case FS_ERR_NO_MEMORY:        message = "Out of memory"; break;
    default:                      message = "Unknown filesystem error"; break;
    }
    printk("Error: %s\n", message);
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
    printk("  mkdir  - Create a directory\n");
    printk("  touch  - Create an empty file\n");
    printk("  write  - Write text to an existing file\n");
    printk("  cat    - Display file contents\n");
    printk("  ls     - List directory contents\n");
    printk("  rm     - Remove a file\n");
    printk("  fat info - Show FAT16 volume geometry\n");
    printk("  fat ls   - List FAT16 root files\n");
    printk("  fat cat <name> - Display a FAT16 file (up to 4096 bytes)\n");
    printk("  fat touch <name> - Create an empty FAT16 file\n");
    printk("  fat create <name> <text...> - Create a FAT16 text file\n");
    printk("  fat write <name> <text...> - Overwrite a FAT16 file of the same size\n");
    printk("  fat rm <name> - Delete a FAT16 file\n");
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

static void shell_cmd_mkdir(int argc, char **argv)
{
    if (argc != 2) {
        printk("Usage: mkdir <path>\n");
        return;
    }

    shell_print_fs_error(fs_mkdir(argv[1]));
}

static void shell_cmd_touch(int argc, char **argv)
{
    if (argc != 2) {
        printk("Usage: touch <path>\n");
        return;
    }

    shell_print_fs_error(fs_create(argv[1]));
}

/* Replacing each run of spaces with one cannot exceed the parsed line.
 * Return the payload length without adding a terminator. */
static size_t shell_join_words(int count, char **words, char text[SHELL_LINE_SIZE])
{
    size_t length = 0;
    for (int i = 0; i < count; ++i) {
        if (i)
            text[length++] = ' ';
        size_t word_length = strlen(words[i]);
        memcpy(text + length, words[i], word_length);
        length += word_length;
    }
    return length;
}

static void shell_cmd_write(int argc, char **argv)
{
    if (argc < 3) {
        printk("Usage: write <path> <text...>\n");
        return;
    }

    char text[SHELL_LINE_SIZE];
    size_t length = shell_join_words(argc - 2, argv + 2, text);
    size_t written;
    shell_print_fs_error(fs_write(argv[1], 0, text, length, &written));
}

static void shell_cmd_cat(int argc, char **argv)
{
    if (argc != 2) {
        printk("Usage: cat <path>\n");
        return;
    }

    uint8_t buffer[128];
    size_t offset = 0;
    bool needs_newline = false;
    for (;;) {
        size_t bytes_read;
        enum fs_result result = fs_read(argv[1], offset, buffer, sizeof(buffer), &bytes_read);
        if (result != FS_OK || bytes_read == 0) {
            if (needs_newline) {
                vga_putchar('\n');
            }
            shell_print_fs_error(result);
            return;
        }

        /* Only LF may control the cursor. File data can contain embedded NULs. */
        for (size_t i = 0; i < bytes_read; ++i) {
            uint8_t c = buffer[i];
            vga_putchar(c == '\n' || (c >= ' ' && c <= '~') ? (char)c : '.');
        }
        needs_newline = buffer[bytes_read - 1] != '\n';
        offset += bytes_read;
    }
}

static void shell_cmd_ls(int argc, char **argv)
{
    if (argc > 2) {
        printk("Usage: ls [path]\n");
        return;
    }

    const char *path = argc == 1 ? "/" : argv[1];
    for (size_t index = 0; ; ++index) {
        struct fs_entry entry;
        enum fs_result result = fs_get_entry(path, index, &entry);
        if (result == FS_END) {
            if (index == 0) {
                printk("Empty directory\n");
            }
            return;
        }
        if (result != FS_OK) {
            shell_print_fs_error(result);
            return;
        }

        if (entry.type == FS_ENTRY_DIR) {
            printk("[DIR]  %s\n", entry.name);
        } else {
            printk("[FILE]  %s  %u bytes\n", entry.name, (unsigned)entry.size);
        }
    }
}

static void shell_cmd_rm(int argc, char **argv)
{
    if (argc != 2) {
        printk("Usage: rm <path>\n");
        return;
    }

    shell_print_fs_error(fs_remove(argv[1]));
}

static void shell_fat_ls(const struct fat16_bpb *bpb, const struct fat16_layout *layout)
{
    for (uint32_t i = 0; i < bpb->root_entries; ++i) {
        struct fat16_dir_entry entry;
        if (fat16_read_root_entry(bpb, layout, i, &entry) != FAT16_OK) {
            printk("Error: Cannot read FAT16 root directory\n");
            return;
        }
        if (entry.kind == FAT16_DIR_END)
            break;
        if (entry.kind != FAT16_DIR_FILE)
            continue;

        printk("%s", entry.name);
        /* The name array has room for a full 8.3 name and one separator. */
        for (size_t column = strlen(entry.name); column < sizeof(entry.name); ++column)
            vga_putchar(' ');
        printk("%u bytes\n", entry.size);
    }
}

static enum fat16_result shell_fat_cat(const struct fat16_bpb *bpb,
                                        const struct fat16_layout *layout,
                                        const char *name)
{
    /* The Shell is the only caller. Keep the whole file off the kernel stack. */
    static uint8_t buffer[4096];
    uint32_t count;
    enum fat16_result result = fat16_read_file(bpb, layout, name, buffer,
                                                sizeof(buffer), &count);
    if (result != FAT16_OK)
        return result;

    for (uint32_t i = 0; i < count; ++i) {
        uint8_t ch = buffer[i];
        if (ch != '\n' && (ch < ' ' || ch > '~'))
            ch = '.';
        vga_putchar((char)ch);
    }
    if (count && buffer[count - 1] != '\n')
        vga_putchar('\n');
    return FAT16_OK;
}

static void shell_cmd_fat(int argc, char **argv)
{
    bool info = argc == 2 && strncmp(argv[1], "info", sizeof("info")) == 0;
    bool list = argc == 2 && strncmp(argv[1], "ls", sizeof("ls")) == 0;
    bool cat = argc == 3 && strncmp(argv[1], "cat", sizeof("cat")) == 0;
    bool touch = argc == 3 && strncmp(argv[1], "touch", sizeof("touch")) == 0;
    bool create = argc >= 4 && strncmp(argv[1], "create", sizeof("create")) == 0;
    bool overwrite = argc >= 4 && strncmp(argv[1], "write", sizeof("write")) == 0;
    bool remove = argc == 3 && strncmp(argv[1], "rm", sizeof("rm")) == 0;
    bool modifying = touch || create || overwrite || remove;
    if (!info && !list && !cat && !modifying) {
        printk("Usage: fat info | fat ls | fat cat <name> | fat touch <name> | fat rm <name>\n");
        printk("       fat create <name> <text...> | fat write <name> <text...>\n");
        return;
    }
    static bool writes_blocked;
    if (modifying && writes_blocked) {
        printk("Error: FAT16 writes blocked until restart\n");
        return;
    }
    if (!ata_sector_count()) {
        printk("Error: ATA disk unavailable\n");
        return;
    }

    /* Read current geometry with PIT interrupts enabled for ATA timeouts. */
    struct fat16_bpb bpb;
    struct fat16_layout layout;
    enum fat16_result result = fat16_read_bpb(&bpb);
    if (result == FAT16_OK)
        result = fat16_compute_layout(&bpb, &layout);

    if (modifying && result == FAT16_OK) {
        char text[SHELL_LINE_SIZE];
        size_t length = 0;
        if (create || overwrite)
            length = shell_join_words(argc - 3, argv + 3, text);
        uint32_t written = 0;
        if (remove) {
            result = fat16_delete_file(&bpb, &layout, argv[2]);
        } else if (overwrite) {
            result = fat16_write_file(&bpb, &layout, argv[2], text, length, &written);
        } else {
            result = fat16_create_file(&bpb, &layout, argv[2], create ? text : NULL, length);
        }
        if (result == FAT16_OK)
            return;
        /* An I/O error can follow a completed transfer, even when no
         * bytes were confirmed. Do not retry on an uncertain volume. */
        if (result == FAT16_ERR_IO) {
            writes_blocked = true;
            if (overwrite)
                printk("Confirmed bytes written: %u of %u\n", written, (unsigned)length);
            printk("Error: FAT16 I/O failure. Check disk before restart\n");
            return;
        }
    }

    bool reading_file = cat && result == FAT16_OK;
    if (reading_file) {
        result = shell_fat_cat(&bpb, &layout, argv[2]);
        if (result == FAT16_OK)
            return;
    }

    const char *message;
    switch (result) {
    case FAT16_OK:
        if (list) {
            shell_fat_ls(&bpb, &layout);
            return;
        }
        printk("Filesystem: FAT16\n");
        printk("Total sectors: %u\n", bpb.total_sectors);
        printk("Bytes per sector: %u\n", (unsigned)bpb.bytes_per_sector);
        printk("Sectors per cluster: %u\n", (unsigned)bpb.sectors_per_cluster);
        printk("FAT copies: %u\n", (unsigned)bpb.fat_count);
        printk("Root entries: %u\n", (unsigned)bpb.root_entries);
        printk("Root LBA: %u\n", layout.root_start);
        printk("Data LBA: %u\n", layout.data_start);
        printk("Clusters: %u\n", layout.cluster_count);
        return;
    case FAT16_ERR_IO:
        message = reading_file ? "Cannot read FAT16 file" : "Cannot read boot sector";
        break;
    case FAT16_ERR_INVALID_NAME:  message = "Invalid FAT16 name"; break;
    case FAT16_ERR_READ_ONLY:     message = "FAT16 file is read-only"; break;
    case FAT16_ERR_SIZE_MISMATCH: message = "Text must match the file size"; break;
    case FAT16_ERR_NAME_EXISTS:   message = "FAT16 name already exists"; break;
    case FAT16_ERR_NO_SPACE:      message = "Not enough free FAT16 clusters"; break;
    case FAT16_ERR_ROOT_FULL:     message = "FAT16 root directory full"; break;
    case FAT16_ERR_LFN:           message = "Long FAT16 names unsupported"; break;
    case FAT16_ERR_NOT_FOUND:     message = "File not found"; break;
    case FAT16_ERR_BUFFER_TOO_SMALL: message = "File exceeds 4096 bytes"; break;
    case FAT16_ERR_FAT_MISMATCH:  message = "FAT copies disagree"; break;
    case FAT16_ERR_INVALID_LINK:  message = "Invalid cluster link"; break;
    case FAT16_ERR_CHAIN_SHORT:   message = "Cluster chain too short"; break;
    case FAT16_ERR_CHAIN_LONG:    message = "Cluster chain too long"; break;
    case FAT16_ERR_SIGNATURE:     message = "Invalid boot signature"; break;
    case FAT16_ERR_BPB:           message = "Invalid or unsupported BPB"; break;
    case FAT16_ERR_LAYOUT:        message = "Invalid volume layout"; break;
    case FAT16_ERR_FAT12_RANGE:   message = "Cluster count in FAT12 range"; break;
    case FAT16_ERR_FAT32_RANGE:   message = "Cluster count in FAT32 range"; break;
    case FAT16_ERR_FAT_TOO_SMALL: message = "FAT too small for cluster count"; break;
    default:                      message = "Internal FAT16 error"; break;
    }
    printk("Error: %s\n", message);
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
    } else if (strncmp(argv[0], "mkdir", sizeof("mkdir")) == 0) {
        shell_cmd_mkdir(argc, argv);
    } else if (strncmp(argv[0], "touch", sizeof("touch")) == 0) {
        shell_cmd_touch(argc, argv);
    } else if (strncmp(argv[0], "write", sizeof("write")) == 0) {
        shell_cmd_write(argc, argv);
    } else if (strncmp(argv[0], "cat", sizeof("cat")) == 0) {
        shell_cmd_cat(argc, argv);
    } else if (strncmp(argv[0], "ls", sizeof("ls")) == 0) {
        shell_cmd_ls(argc, argv);
    } else if (strncmp(argv[0], "rm", sizeof("rm")) == 0) {
        shell_cmd_rm(argc, argv);
    } else if (strncmp(argv[0], "fat", sizeof("fat")) == 0) {
        shell_cmd_fat(argc, argv);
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
            if (line_overflow) {
                printk("Error: Command line too long\n");
            } else {
                char *argv[SHELL_MAX_ARGS + 1];
                int argc = shell_parse_line(line_buffer, argv);
                shell_execute(argc, argv);
            }
            shell_clear_line();
            shell_print_prompt();
        }
    }
}
