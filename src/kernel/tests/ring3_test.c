/* Houston - Verify user faults and timer entry from Ring 3. */

#include "kernel/tests/ring3_test.h"
#include "arch/i386/paging.h"
#include "arch/i386/pic.h"
#include "arch/i386/pit.h"
#include "arch/i386/gdt.h"
#include "arch/i386/tss.h"
#include "arch/i386/cpu.h"
#include "arch/i386/user_mode.h"
#include "kernel/memory/user_stack.h"
#include "kernel/console/printk.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/vmm.h"
#include "lib/string.h"
#include "drivers/video/vga.h"

/* First page above the supervisor identity mapping. */
#define USER_CODE_BASE PAGING_USER_START

/* NASM labels delimit the complete position-independent image in .rodata. */
extern const uint8_t user_test_start[], user_test_hlt[], user_test_end[];
extern const uint8_t user_test_cli[], user_test_sti[], user_test_cr3[];
extern const uint8_t user_test_in[], user_test_load_dx[], user_test_ds[];
extern const uint8_t user_test_kernel_read[], user_test_heap_write[], user_test_code_write[];
extern const uint8_t user_test_guard_write[], user_test_directory_read[];
extern const uint8_t user_test_message[], user_test_syscall[], user_test_denied_int[];
extern const uint8_t user_test_wait_irq[], user_test_resumed[], user_test_return_hlt[];
extern uint32_t ring3_test_read_ss(void);
extern char _boot_stack_pointer, _kernel_start, _kernel_end;

/* i386 page fault error bits: protection violation, write, user access. */
#define PF_PROTECTION (1u << 0)
#define PF_WRITE      (1u << 1)
#define PF_USER       (1u << 2)

struct fault_test {
    const char *name;
    const uint8_t *fault;
    const uint8_t *resume;
    uint32_t vector;
    uint32_t error;
    uint32_t address;
};

static const struct fault_test tests[] = {
    {"HLT", user_test_hlt, user_test_cli, IDT_VECTOR_GENERAL_PROTECT, 0, 0},
    {"CLI", user_test_cli, user_test_sti, IDT_VECTOR_GENERAL_PROTECT, 0, 0},
    {"STI", user_test_sti, user_test_cr3, IDT_VECTOR_GENERAL_PROTECT, 0, 0},
    {"Read CR3", user_test_cr3, user_test_in, IDT_VECTOR_GENERAL_PROTECT, 0, 0},
    {"Port input", user_test_in, user_test_load_dx, IDT_VECTOR_GENERAL_PROTECT, 0, 0},
    {"Kernel DS", user_test_ds, user_test_kernel_read, IDT_VECTOR_GENERAL_PROTECT,
     GDT_DATA * sizeof(struct gdt_entry), 0},
    {"Kernel read", user_test_kernel_read, user_test_heap_write, IDT_VECTOR_PAGE_FAULT,
     PF_USER | PF_PROTECTION, (uintptr_t)&_kernel_start},
    {"Heap write", user_test_heap_write, user_test_code_write, IDT_VECTOR_PAGE_FAULT,
     PF_USER | PF_WRITE | PF_PROTECTION, 0}, /* Control block allocated at runtime. */
    {"Code write", user_test_code_write, user_test_guard_write, IDT_VECTOR_PAGE_FAULT,
     PF_USER | PF_WRITE | PF_PROTECTION, USER_CODE_BASE + PAGING_PAGE_SIZE - sizeof(uint32_t)},
    {"Guard write", user_test_guard_write, user_test_directory_read, IDT_VECTOR_PAGE_FAULT,
     PF_USER | PF_WRITE, USER_STACK_BOTTOM - sizeof(uint32_t)},
    {"Directory read", user_test_directory_read, NULL, IDT_VECTOR_PAGE_FAULT,
     PF_USER | PF_PROTECTION, PAGING_RECURSIVE_DIR_ADDR}
};

static uint32_t current_test;
#define IRQ0_COUNT 1000u
static uint32_t ticks_before_irq;
static uint32_t irq_count;
static enum { TEST_FAULTS, WAIT_IRQ, WAIT_RETURN, WAIT_SYSCALL } phase;
static struct interrupt_frame expected_context;
/* SS:[ESP-8] in the user image. The top word still holds the arithmetic result. */
static volatile uint32_t *const loop_target =
    (volatile uint32_t *)(USER_STACK_TOP - 2 * sizeof(uint32_t));
#define EFLAGS_DF (1u << 10)
#define EFLAGS_RF (1u << 16)
static volatile uint32_t *heap_probe;
#define HEAP_MARKER 0xA5A5A5A5u
#define STACK_MARKER 0x51ACCAFEu

/* The linker reserves the boot stack from _kernel_end to _boot_stack_pointer.
 * Live frames change on each fault. Only mark the unused low boundary. */
static volatile uint32_t *const stack_floor = (volatile uint32_t *)&_kernel_end;

/* Keep snapshots off the boot stack, which is reused on every TSS entry. */
static const uint32_t regions[] = {0, USER_CODE_BASE, USER_STACK_BOTTOM, HEAP_BASE};
#define REGION_COUNT (sizeof(regions) / sizeof(regions[0]))
static page_directory_t saved_directory;
static page_table_t saved_tables[REGION_COUNT];
static uint32_t saved_free, saved_used;
static uint8_t saved_heap[HEAP_PAGE_COUNT * PAGING_PAGE_SIZE];

static bool save_memory_state(void)
{
    memcpy(saved_heap, (const void *)HEAP_BASE, sizeof(saved_heap));
    saved_free = pmm_get_free_frames();
    saved_used = pmm_get_used_frames();
    saved_directory = *paging_get_directory();
    for (unsigned i = 0; i < REGION_COUNT; ++i) {
        volatile page_table_t *table = paging_get_table(paging_directory_index(regions[i]));
        if (!table) {
            return false;
        }
        saved_tables[i] = *table;
    }
    return true;
}

/* The CPU may set A/D on present entries. An absent entry must stay exact. */
static bool entry_unchanged(uint32_t before, uint32_t after)
{
    uint32_t automatic = (before & PAGING_PRESENT) ? PAGING_ACCESSED | PAGING_DIRTY : 0;
    return (after & before) == before && ((before ^ after) & ~automatic) == 0;
}

static bool mappings_unchanged(void)
{
    volatile page_directory_t *dir = paging_get_directory();
    for (unsigned i = 0; i < PAGING_DIRECTORY_ENTRIES; ++i) {
        if (!entry_unchanged(saved_directory.entries[i], dir->entries[i])) {
            printk("[RING3 TEST] Changed PDE %u\n", i);
            return false;
        }
    }
    for (unsigned i = 0; i < REGION_COUNT; ++i) {
        uint32_t index = paging_directory_index(regions[i]);
        volatile page_table_t *table = paging_get_table(index);
        if (!table) {
            return false;
        }
        for (unsigned j = 0; j < PAGING_TABLE_ENTRIES; ++j) {
            if (!entry_unchanged(saved_tables[i].entries[j], table->entries[j])) {
                printk("[RING3 TEST] Changed PDE %u PTE %u\n", index, j);
                return false;
            }
        }
    }
    return true;
}

static uint32_t fault_address(const struct fault_test *test)
{
    return test->fault == user_test_heap_write ? (uintptr_t)heap_probe : test->address;
}

static uint32_t user_address(const uint8_t *label)
{
    return USER_CODE_BASE + ((uintptr_t)label - (uintptr_t)user_test_start);
}

static bool prepare_user_code(size_t size)
{
    uint32_t index = paging_directory_index(USER_CODE_BASE);
    if (!size || size > PAGING_PAGE_SIZE || paging_get_directory()->entries[index] != 0) {
        return false;
    }

    uint32_t frame = pmm_alloc_frame();
    if (frame == PMM_INVALID_FRAME) {
        return false;
    }
    if (!vmm_map_page(USER_CODE_BASE, frame, PAGING_USER)) {
        if (!pmm_free_frame(frame)) {
            printk("[RING3 TEST] Frame release failed\n");
        }
        return false;
    }

    /* CR0.WP is clear in Houston. Ring 0 can populate a user read-only page. */
    void *page = (void *)(uintptr_t)USER_CODE_BASE;
    memset(page, 0, PAGING_PAGE_SIZE);
    memcpy(page, user_test_start, size);
    return true;
}

static bool verify_user_code(size_t size)
{
    const uint32_t index = paging_directory_index(USER_CODE_BASE);
    pde_t pde = paging_get_directory()->entries[index];
    const uint32_t permissions = PAGING_PRESENT | PAGING_USER | PAGING_WRITABLE;
    if ((pde & (permissions | PAGING_PDE_PS)) != permissions) {
        return false;
    }
    volatile page_table_t *table = paging_get_table(index);
    if (!table || (table->entries[0] & permissions) != (PAGING_PRESENT | PAGING_USER)) {
        return false;
    }

    const volatile uint8_t *page = (const volatile uint8_t *)(uintptr_t)USER_CODE_BASE;
    for (size_t i = 0; i < PAGING_PAGE_SIZE; ++i) {
        if (page[i] != (i < size ? user_test_start[i] : 0)) {
            return false;
        }
    }
    return true;
}

static bool user_stack_intact(void)
{
    /* PUSH EAX left 30 in the last word. POP ECX did not erase it. */
    const volatile uint32_t *stack = (const volatile uint32_t *)(uintptr_t)USER_STACK_BOTTOM;
    const unsigned words = USER_STACK_SIZE / sizeof(*stack);
    for (unsigned i = 0; i < words; ++i) {
        uint32_t expected = i == words - 1 ? 30u : 0u;
        if (phase == WAIT_IRQ && i == words - 2) {
            expected = user_address(user_test_wait_irq);
        }
        /* After the final return, four 16-bit stores replace the low target half
         * and the six bytes below it. The upper half of the target was 0x0040. */
        if (phase == WAIT_RETURN) {
            const uint32_t selector = GDT_USER_DATA_SELECTOR;
            if (i == words - 2) {
                expected = (user_address(user_test_resumed) & 0xFFFF0000u) | selector;
            } else if (i == words - 3) {
                expected = (selector << 16) | selector;
            } else if (i == words - 4) {
                expected = selector << 16;
            }
        }
        if (stack[i] != expected) {
            printk("[RING3 TEST] Changed user stack word %u\n", i);
            return false;
        }
    }
    return true;
}

static bool memory_intact(void)
{
    if (!mappings_unchanged()) {
        return false;
    }
    if (pmm_get_free_frames() != saved_free || pmm_get_used_frames() != saved_used) {
        printk("[RING3 TEST] PMM counters changed\n");
        return false;
    }
    if (*heap_probe != HEAP_MARKER || *stack_floor != STACK_MARKER) {
        printk("[RING3 TEST] Heap or boot stack marker changed\n");
        return false;
    }
    if (!verify_user_code((uintptr_t)user_test_end - (uintptr_t)user_test_start)) {
        printk("[RING3 TEST] User code changed\n");
        return false;
    }

    const volatile uint8_t *heap = (const volatile uint8_t *)HEAP_BASE;
    for (unsigned i = 0; i < sizeof(saved_heap); ++i) {
        if (heap[i] != saved_heap[i]) {
            printk("[RING3 TEST] Changed heap byte %u\n", i);
            return false;
        }
    }
    return user_stack_intact();
}

void ring3_run_tests(void)
{
    size_t size = (uintptr_t)user_test_end - (uintptr_t)user_test_start;
    uint32_t free = pmm_get_free_frames();
    if (!prepare_user_code(size)) {
        printk("[RING3 TEST] FAIL: code preparation\n");
        return;
    }
    /* One data frame and one private page table remain mapped until halt. */
    if (pmm_get_free_frames() + 2 != free || !verify_user_code(size)) {
        printk("[RING3 TEST] FAIL: code verification\n");
        return;
    }
    /* Keep this payload allocated until halt. Heap operations require non-IRQ context. */
    heap_probe = kmalloc(sizeof(*heap_probe));
    if (!heap_probe) {
        printk("[RING3 TEST] FAIL: heap control block\n");
        return;
    }
    *heap_probe = HEAP_MARKER;
    *stack_floor = STACK_MARKER;
    if (!save_memory_state()) {
        printk("[RING3 TEST] FAIL: memory snapshot\n");
        return;
    }
    printk("[RING3 TEST] User RO at 0x%08x, %u bytes: PASS\n", USER_CODE_BASE, (unsigned)size);
    user_mode_enter(USER_CODE_BASE, USER_STACK_TOP,
                    GDT_USER_CODE_SELECTOR, GDT_USER_DATA_SELECTOR);
}

/* The initial #PF and the final #GP may set RF in the saved flags. */
static bool registers_intact(const struct interrupt_frame *f)
{
    const struct interrupt_frame *e = &expected_context;
    return ((f->eflags ^ e->eflags) & ~EFLAGS_RF) == 0 &&
           f->eax == e->eax && f->ebx == e->ebx && f->ecx == e->ecx &&
           f->edx == e->edx && f->esi == e->esi && f->edi == e->edi && f->ebp == e->ebp;
}

static bool returned_context_intact(const struct user_interrupt_frame *user)
{
    const struct interrupt_frame *f = &user->common;
    if (f->vector != IDT_VECTOR_GENERAL_PROTECT || f->err != 0 ||
        f->eip != user_address(user_test_return_hlt) ||
        user->user_esp != USER_STACK_TOP || (user->user_ss & 0xFFFFu) != GDT_USER_DATA_SELECTOR ||
        !registers_intact(f) || irq_count != IRQ0_COUNT ||
        pit_get_ticks() - ticks_before_irq != IRQ0_COUNT) {
        return false;
    }

    const volatile uint16_t *selectors = (const volatile uint16_t *)(USER_STACK_TOP - 14u);
    for (unsigned i = 0; i < 4; ++i) {
        if (selectors[i] != GDT_USER_DATA_SELECTOR) {
            return false;
        }
    }
    return true;
}

/* Use the public ABI values independently of the dispatcher. */
struct syscall_test {
    uint32_t number, address, length;
    int32_t result;
};

#define CROSS_BUFFER (USER_STACK_BOTTOM + PAGING_PAGE_SIZE - 128u)
static struct syscall_test syscall_tests[] = {
    {0, UINT32_MAX, 257, -1},
    {UINT32_MAX, UINT32_MAX, 257, -1},
    {1, UINT32_MAX, 0, 0},
    {1, UINT32_MAX, 257, -2},
    {1, USER_CODE_BASE, UINT32_MAX, -2},
    {1, UINT32_MAX, 2, -3},
    {1, (uintptr_t)&_kernel_start, 1, -3},
    {1, HEAP_BASE, 1, -3},
    {1, USER_STACK_GUARD, 1, -3},
    {1, USER_CODE_BASE + PAGING_PAGE_SIZE - 1, 2, -3},
    {1, USER_STACK_TOP - 1, 2, -3},
    {1, USER_STACK_TOP - 1, 1, 1},
    {1, CROSS_BUFFER, 256, 256},
    /* The greeting is the last part of the read-only user image. */
    {1, 0, 18, 18}
};

#define SYSCALL_COUNT (sizeof(syscall_tests) / sizeof(syscall_tests[0]))
static unsigned syscall_index;
static uint32_t cursor_before;

static void start_syscall(struct interrupt_frame *frame)
{
    const struct syscall_test *test = &syscall_tests[syscall_index];
    frame->eax = test->number;
    frame->ebx = test->address;
    frame->ecx = test->length;
    frame->eip = user_address(user_test_syscall);
    expected_context = *frame;
    expected_context.eax = (uint32_t)test->result;
    cursor_before = vga_get_cursor();
}

/* Test data contains no cursor control characters. Scrolling moves whole rows. */
static bool output_matches(void)
{
    const struct syscall_test *test = &syscall_tests[syscall_index];
    uint32_t cursor = vga_get_cursor();
    if (test->result <= 0) {
        return cursor == cursor_before;
    }
    uint32_t end = cursor_before + test->length;
    while (end >= VGA_ROWS * VGA_COLS) {
        end -= VGA_COLS;
    }
    if (cursor != end || cursor < test->length) {
        return false;
    }
    const uint8_t *bytes = (const uint8_t *)(uintptr_t)test->address;
    for (uint32_t i = 0; i < test->length; ++i) {
        if ((uint8_t)VGA_VIDEO_MEM[cursor - test->length + i] != bytes[i]) {
            return false;
        }
    }
    return true;
}

bool ring3_handle_fault(struct interrupt_frame *frame, uint32_t address)
{
    const uint32_t count = sizeof(tests) / sizeof(tests[0]);
    /* Reject kernel faults before accessing the optional ESP/SS tail. */
    if (interrupt_frame_cpl(frame) != 3 ||
        (frame->cs & 0xFFFFu) != GDT_USER_CODE_SELECTOR ||
        (uintptr_t)frame + sizeof(struct user_interrupt_frame) != (uintptr_t)&_boot_stack_pointer) {
        return false;
    }

    const struct user_interrupt_frame *user = (const struct user_interrupt_frame *)frame;
    if (phase == WAIT_RETURN) {
        if (!returned_context_intact(user)) {
            printk("[RING3 TEST] FAIL: IRQ0 return context\n");
            return false;
        }
        if (!memory_intact()) {
            printk("[RING3 TEST] FAIL: IRQ0 memory integrity\n");
            cpu_halt();
            return false;
        }
        printk("[RING3 TEST] IRQ0 return to Ring 3: PASS\n");
        printk("[RING3 TEST] IRQ0 memory integrity: PASS\n");
        printk("[RING3 TEST] IRQ0 returns: %u/%u\n", irq_count, IRQ0_COUNT);
        uint8_t *buffer = (uint8_t *)CROSS_BUFFER;
        memset(buffer, '.', 256);
        buffer[127] = '%';
        buffer[128] = 0;
        *(uint8_t *)(USER_STACK_TOP - 1) = '!';
        syscall_tests[SYSCALL_COUNT - 1].address = user_address(user_test_message);
        phase = WAIT_SYSCALL;
        start_syscall(frame);
        return true;
    }
    if (phase == WAIT_SYSCALL) {
        /* #GP identifies the denied IDT entry by index and the IDT bit. */
        if (frame->vector != IDT_VECTOR_GENERAL_PROTECT ||
            frame->err != ((PIC_VECTOR_SHIFT << 3) | 2u) ||
            frame->eip != user_address(user_test_denied_int) ||
            user->user_esp != USER_STACK_TOP || (user->user_ss & 0xFFFFu) != GDT_USER_DATA_SELECTOR ||
            !registers_intact(frame) || !output_matches()) {
            printk("[RING3 TEST] FAIL: syscall case %u, EAX=0x%08x\n", syscall_index + 1, frame->eax);
            return false;
        }
        if (++syscall_index < SYSCALL_COUNT) {
            start_syscall(frame);
            return true;
        }
        printk("\n[RING3 TEST] Syscalls: %u/%u\n", syscall_index, (unsigned)SYSCALL_COUNT);
        printk("[RING3 TEST] INT 0x80 return and INT 0x20 denial: PASS\n");
        cpu_halt();
        return false;
    }
    if (phase != TEST_FAULTS || current_test >= count) {
        return false;
    }
    const struct fault_test *test = &tests[current_test];
    if (user->user_esp != USER_STACK_TOP || (user->user_ss & 0xFFFFu) != GDT_USER_DATA_SELECTOR ||
        frame->vector != test->vector || frame->eip != user_address(test->fault) ||
        frame->err != test->error || address != fault_address(test) ||
        frame->eax != 30 || frame->ebx != 20 || frame->ecx != 30) {
        return false;
    }

    printk("[RING3 TEST] %u. %s: PASS\n", current_test + 1, test->name);
    ++current_test;
    if (current_test == count) {
        if (!memory_intact()) {
            printk("[RING3 TEST] FAIL: memory integrity\n");
            cpu_halt();
            return false;
        }
        printk("[RING3 TEST] Memory integrity: PASS\n");
        printk("[RING3 TEST] Passed: %u/%u\n", current_test, count);
        /* Live IF stays clear until IRETD restores the user flags. */
        frame->eip = user_address(user_test_wait_irq);
        *loop_target = frame->eip;
        /* Distinct values expose swaps. CLD in the stub must not lose user DF. */
        frame->eax = 1;
        frame->ebx = 2;
        frame->ecx = 3;
        frame->edx = 4;
        frame->esi = 5;
        frame->edi = 6;
        frame->ebp = 7;
        frame->eflags |= EFLAGS_IF | EFLAGS_DF;
        expected_context = *frame;
        ticks_before_irq = pit_get_ticks();
        phase = WAIT_IRQ;
        pic_unmask_irq(0);
        return true;
    }

    /* POPAD restores EDI before IRETD resumes at the next NASM label. */
    if (tests[current_test].vector == IDT_VECTOR_PAGE_FAULT) {
        frame->edi = fault_address(&tests[current_test]);
    }
    frame->eip = user_address(test->resume);
    return true;
}

/* Called only after checking the interrupted CS. IRQ0 has no CPU error code. */
static bool irq0_stack_intact(const struct interrupt_frame *frame)
{
    const struct tss_entry *tss = gdt_test_tss();
    if (tss->ss0 != GDT_DATA * sizeof(struct gdt_entry) ||
        ring3_test_read_ss() != tss->ss0 ||
        tss->esp0 != (uintptr_t)&_boot_stack_pointer) {
        return false;
    }

    /* CPU: EIP, CS, EFLAGS, user ESP and SS. Stub: vector and dummy error. */
    if ((uintptr_t)&frame->eip != tss->esp0 - 5 * sizeof(uint32_t) ||
        frame->esp_orig != (uintptr_t)&frame->vector || frame->err != 0) {
        return false;
    }

    const struct user_interrupt_frame *user = (const struct user_interrupt_frame *)frame;
    return user->user_esp == USER_STACK_TOP &&
           (user->user_ss & 0xFFFFu) == GDT_USER_DATA_SELECTOR &&
           user_stack_intact();
}

static bool irq_segments_intact(const struct interrupt_frame *frame)
{
    /* interrupt_dispatch pushes DS, ES, FS, GS below the PUSHAD frame.
     * Each slot occupies four bytes, but only its low 16 bits are defined. */
    for (unsigned i = 1; i <= 4; ++i) {
        uintptr_t slot = (uintptr_t)frame - i * sizeof(uint32_t);
        if (*(const uint16_t *)slot != GDT_USER_DATA_SELECTOR) {
            return false;
        }
    }
    return true;
}

void ring3_check_irq0(const struct interrupt_frame *frame)
{
    if (phase != WAIT_IRQ || frame->vector != PIC_VECTOR_SHIFT ||
        (frame->cs & 0xFFFFu) != GDT_USER_CODE_SELECTOR ||
        frame->eip != user_address(user_test_wait_irq) ||
        pit_get_ticks() - ticks_before_irq != irq_count + 1u) {
        printk("[RING3 TEST] FAIL: unexpected IRQ0 frame or tick\n");
    } else if (!irq0_stack_intact(frame) || *stack_floor != STACK_MARKER) {
        printk("[RING3 TEST] FAIL: IRQ0 stack switch\n");
    } else if (!registers_intact(frame) || !irq_segments_intact(frame)) {
        printk("[RING3 TEST] FAIL: IRQ0 registers at tick %u\n", irq_count + 1u);
    } else {
        ++irq_count;
        if (irq_count == 1) {
            printk("[RING3 TEST] IRQ0 stack switch: PASS\n");
            printk("[RING3 TEST] IRQ0 from Ring 3: PASS\n");
        }
        /* The next IRQ proves the previous IRETD reached the user loop.
         * The final return is observed separately through HLT and #GP. */
        if (irq_count == IRQ0_COUNT) {
            pic_mask_irq(0);
            *loop_target = user_address(user_test_resumed);
            phase = WAIT_RETURN;
        }
        return;
    }
    cpu_halt();
}
