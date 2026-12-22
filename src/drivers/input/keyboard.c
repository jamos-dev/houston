/* Houston - PS/2 Set 1 input from the first i8042 port on QEMU PC */

#include "drivers/input/keyboard.h"
#include "arch/i386/cpu.h"
#include "arch/i386/io.h"
#include "arch/i386/pic.h"
#include "lib/string.h"

#define KEYBOARD_IRQ 1u
#define DATA_PORT    0x60u
#define STATUS_PORT  0x64u

#define STATUS_OBF     0x01u
#define STATUS_AUX     0x20u
#define STATUS_TIMEOUT 0x40u
#define STATUS_PARITY  0x80u

/* Startup policy, independent of the controller's actual buffer size. */
#define DRAIN_LIMIT 32u

#define SET1_BREAK    0x80u
#define SET1_EXTENDED 0xE0u
#define SET1_PAUSE    0xE1u
#define SET1_LEFT_SHIFT  0x2Au
#define SET1_RIGHT_SHIFT 0x36u
#define SET1_CAPS_LOCK   0x3Au
#define SET1_F12      0x58u

typedef struct {
    uint8_t scancode;
    bool pressed;
    bool repeat;
} keyboard_event_t;

static bool key_down[128];
static bool caps_lock; /* Latched mode survives decoder resets. */
static bool extended;
static unsigned pause_pos;

/* One slot stays empty to distinguish full from empty. */
#define INPUT_SIZE 256u
static char input_buffer[INPUT_SIZE];
static unsigned head; /* Next write. */
static unsigned tail; /* Next read. */
static volatile uint32_t dropped_count;

/* Temporary GDB observations. */
static volatile uint32_t irq_count;
static volatile uint32_t scancode_count;
static volatile uint32_t error_count;
static volatile uint8_t last_scancode;
static volatile keyboard_event_t last_event;
static volatile uint32_t event_count;
static volatile char last_ascii;

static void reset_decoder(void)
{
    extended = false;
    pause_pos = 0;
    memset(key_down, 0, sizeof(key_down));
}

/* Return true only for ordinary Set 1 keys. */
static bool keyboard_decode(uint8_t data, keyboard_event_t *event)
{
    static const uint8_t pause[] = {SET1_PAUSE, 0x1D, 0x45, SET1_PAUSE, 0x9D, 0xC5};

    if (pause_pos != 0) {
        if (data == pause[pause_pos]) {
            if (++pause_pos == sizeof(pause)) {
                pause_pos = 0;
            }
            return false;
        }
        /* Drop a mismatched suffix, but allow a fresh prefix to restart. */
        ++error_count;
        reset_decoder();
        if (data != SET1_EXTENDED && data != SET1_PAUSE) {
            return false;
        }
    }
    if (data == SET1_PAUSE) {
        extended = false;
        pause_pos = 1;
        return false;
    }
    if (data == SET1_EXTENDED) {
        extended = true;
        return false;
    }
    if (extended) {
        /* Print Screen consists of two E0 pairs, including a fake Shift. */
        extended = false;
        return false;
    }

    uint8_t code = data & ~SET1_BREAK;
    if (code == 0 || code > SET1_F12) {
        ++error_count;
        reset_decoder();
        return false;
    }

    bool pressed = (data & SET1_BREAK) == 0;
    event->scancode = code;
    event->pressed = pressed;
    event->repeat = pressed && key_down[code];
    key_down[code] = pressed;
    return true;
}

/* Only decoded events reach here, so scancode is in 1..SET1_F12. */
static char keyboard_ascii(const keyboard_event_t *event)
{
    /* US main keyboard without modifiers. Unassigned entries are zero. */
    static const char us[SET1_F12 + 1] = {
        [0x02] = '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=',
        [0x0E] = '\b',
        [0x10] = 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']',
        [0x1C] = '\n',
        [0x1E] = 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
        [0x2B] = '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/',
        [0x39] = ' '
    };

    static const char shifted[SET1_F12 + 1] = {
        [0x02] = '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+',
        [0x1A] = '{', '}',
        [0x27] = ':', '"', '~',
        [0x2B] = '|',
        [0x33] = '<', '>', '?'
    };

    if (!event->pressed) {
        return '\0';
    }

    uint8_t code = event->scancode;
    if (code == SET1_CAPS_LOCK && !event->repeat) {
        caps_lock = !caps_lock;
    }

    bool shift = key_down[SET1_LEFT_SHIFT] || key_down[SET1_RIGHT_SHIFT];
    char ch = us[code];
    if (ch >= 'a' && ch <= 'z') {
        return (shift != caps_lock) ? ch - 'a' + 'A' : ch;
    }
    return shift && shifted[code] ? shifted[code] : ch;
}

static void enqueue_char(char ch)
{
    unsigned next = (head + 1) % INPUT_SIZE;
    if (next == tail) {
        ++dropped_count;
        return;
    }

    input_buffer[head] = ch;
    head = next;
}

bool keyboard_try_read(char *out)
{
    if (!out) {
        return false;
    }

    uint32_t flags = cpu_interrupts_save();
    bool available = head != tail;
    if (available) {
        *out = input_buffer[tail];
        tail = (tail + 1) % INPUT_SIZE;
    }
    cpu_interrupts_restore(flags);
    return available;
}

static void keyboard_handler(void)
{
    ++irq_count;
    uint8_t status = inb(STATUS_PORT);
    if (!(status & STATUS_OBF)) {
        return;
    }

    /* Consume even a bad byte. The PIC dispatcher sends EOI on return. */
    uint8_t data = inb(DATA_PORT);
    if (status & STATUS_AUX) {
        ++error_count;
        return;
    }
    if (status & (STATUS_TIMEOUT | STATUS_PARITY)) {
        reset_decoder();
        ++error_count;
        return;
    }

    last_scancode = data;
    ++scancode_count;

    keyboard_event_t event;
    if (keyboard_decode(data, &event)) {
        last_event = event;
        char ch = keyboard_ascii(&event);
        last_ascii = ch;
        ++event_count;
        if (ch != '\0') {
            enqueue_char(ch);
        }
    }
}

bool keyboard_init(void)
{
    /* Discard stale firmware input before handing the port to IRQ1. */
    for (unsigned drained = 0; ; ++drained) {
        uint8_t status = inb(STATUS_PORT);
        if (status == 0xFFu) { /* Unconnected I/O port on a PC. */
            return false;
        }
        if (!(status & STATUS_OBF)) {
            break;
        }
        if (drained == DRAIN_LIMIT) {
            return false;
        }
        inb(DATA_PORT);
    }

    pic_register_handler(KEYBOARD_IRQ, keyboard_handler);
    pic_unmask_irq(KEYBOARD_IRQ);
    return true;
}
