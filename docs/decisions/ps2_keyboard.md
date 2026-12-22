# PS/2 keyboard on the QEMU PC

**English** · [Русский](../ru/decisions/ps2_keyboard.md)

Design from 12.1.1. Step 12.1.2 implements PIC masking and IF control. The [current kernel](../architecture.md) receives raw bytes since 12.1.3. The [roadmap](../roadmap.md) separates IRQ preparation, byte capture and decoding.

## First target

Use the first port of QEMU's i8042-compatible controller with the firmware setup left intact. Start with a US layout and a Set 1 byte stream as observed below. A keyboard commonly sends Set 2 and the controller can translate it. The observed bytes do not prove the native set or the translation setting. Verify the stream on each supported boot path before relying on this assumption. If it differs, stop decoding and investigate setup separately.

| Physical A key | Make (press or repeat) | Break (release) |
|---|---|---|
| Set 1 | 0x1E | 0x9E |
| Set 2 | 0x1C | 0xF0 0x1C |

A scan code identifies a key. The decoder chooses a character later. For ordinary Set 1 keys bit 7 marks release. Track both Shift keys separately, toggle Caps Lock once per press and use Shift XOR Caps Lock for letters. Handle Enter and Backspace as input events. Consume unsupported extended sequences without interpreting their suffixes as ordinary keys. In particular, 0xE0 and 0xE1 introduce multi-byte sequences. Print Screen and Pause need special handling.

## Controller interface

Use [inb and outb](../../include/arch/i386/io.h) implemented in [NASM](../../src/arch/i386/cpu/io.asm). For i386 cdecl the port and optional value arrive on the stack. DX selects the port, AL transfers the byte. EAX and EDX may change.

| Port | Read | Write |
|---|---|---|
| 0x64 | Controller status | Controller command |
| 0x60 | Consume one output byte | Command parameter or first device command/data |

Buffer names are relative to the controller. Inspect status before reading data.

| Status mask | Meaning and proposed action |
|---|---|
| 0x01 | OBF. Only read data if a byte is ready. |
| 0x02 | IBF. Before a write wait for this bit to clear with a finite timeout outside IRQ context. |
| 0x20 | AUX on QEMU, chipset dependent elsewhere. A second-port byte must never enter the keyboard decoder. |
| 0x40 / 0x80 | Timeout / parity error. Consume an available bad byte, count the error and reset partial decoding state. |

Controller command 0x20 reads its configuration via the data port. Command 0x60 expects a configuration byte next. Configuration bits 0, 4 and 6 respectively enable first-port IRQs, disable its clock and enable translation. These are separate from status bits. A keyboard command such as 0xF4 enables scanning. Replies such as 0xFA (ACK) and 0xFE (resend) share the data port. Avoid commands in the first driver. Any future command exchange needs one reader, bounded waits and reply tracking.

## IRQ1 path and ownership

1. With IF=0, `pic_init()` now leaves both PICs masked (0xFF/0xFF). Prepare state and install a void callback with `pic_register_handler(1, handler)`. Check pending controller data with a bounded startup drain before unmasking. For an isolated keyboard test, unmask only IRQ1 (0xFD/0xFF). This also masks PIT and the cascade. Decide separately when IRQ0 is needed. Enable IF only after registration and setup. Only the standard build unmasks IRQ1.
2. With the keyboard scanning and first-port interrupts enabled, the controller signals IRQ1 when keyboard data arrives. The master PIC presents vector 32 + 1 = 33 (0x21) on interrupt acknowledge. A PIC mask controls one line. IF gates maskable interrupts at the CPU. Neither clears a pending byte.
3. [IDT entry 33](../../src/arch/i386/interrupts/idt.c) is a 32-bit interrupt gate (0x8E). At unchanged Ring 0 the CPU pushes EFLAGS, CS and EIP on the current stack, clears IF and TF and transfers control to the gate target. No privilege stack switch or hardware error code occurs.
4. [pic_stub_1](../../src/arch/i386/interrupts/irq_stubs.asm) pushes a dummy zero and vector 33. The common stub saves general registers with PUSHAD, clears DF, aligns the stack and passes the frame pointer to [pic_handler()](../../src/arch/i386/interrupts/pic.c). It subtracts the vector base and calls the registered handler without arguments.
5. The handler samples status and consumes at most one available byte for this IRQ. Ignore an empty notification. Keep AUX out of the keyboard path. The initial target has no active mouse driver. A shared controller will need explicit routing. Avoid waiting, printing, heap operations and STI in the callback.
6. The dispatcher sends exactly one EOI to the master even on an early callback return. Reading data consumes a byte. EOI ends PIC service. The stub restores the stack and registers, discards both synthetic words and executes IRET, restoring EIP, CS and EFLAGS including the saved IF.

Plan a fixed ring with one IRQ producer and one foreground consumer. On overflow drop the newest event and count losses. Keep modifier state current even when output is dropped. On one CPU protect foreground updates by saving IF, disabling IRQs briefly and restoring the prior state in NASM. Avoid an empty-check/HLT race. The current `cpu_halt()` loops forever and cannot serve as the consumer. Full layouts, LEDs, mouse support and real-machine discovery are outside this first target.

## Observation and later verification

The measurements below predate 12.1.2. At 12.1.2 both PICs had IMR=0xFF. Since 12.1.3 do not read port 0x60 from the monitor while the driver is active. Rebuild the ISO with `make iso` before comparing.

QEMU 10.0.13, one CPU, 64 MiB, existing build at step 12.1.1. Run from the repository root with the standard ISO or substitute `-kernel build/houston.elf` for the CD option.

```sh
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1 -display none -monitor stdio -nic none
```

In the QEMU monitor after boot, inspect `info registers`, `info pic` and `info qtree`. Run `i /b 0x64`, then `sendkey a 500`. During the hold inspect status and read `i /b 0x60` if OBF is set. Repeat after release and check status again. Monitor reads consume input. Use only in a disposable guest without an active driver.

Both boot paths showed EFL=0x46, HLT=1, status 0x1C → 0x1D → 0x1D → 0x1C and data 0x1E then 0x9E. During the hold the master reported IRR=0x03, IMR=0x00 and ISR=0x00. IRQ0 and IRQ1 were pending. IF was clear. This confirms data availability only. Step 12.1.3 checks delivery and EOI below. Key repeat, modifier state, malformed sequences and buffer saturation remain future checks. A software INT does not exercise controller delivery.

## Step 12.1.3 verification

The startup drain limit of 32 bytes bounds work on a stuck controller. It is a policy choice, not a hardware capacity. No commands are sent. An empty IRQ increments only `irq_count`. A consumed byte with AUX, timeout or parity status increments `error_count`. Other bytes update `last_scancode` and increment `scancode_count`. These volatile diagnostics are temporary. At 12.1.3 there was no queue, decoder or echo.

Run `make debug` and `gdb build/houston.elf` in separate terminals. In GDB use `target remote :1234`, `break *pic_send_eoi` and `continue`. Press A in the running QEMU window. Inspect `p/x *(unsigned char *)&last_scancode`, `p *(unsigned int *)&irq_count` and `monitor info pic`. Continue for release. Avoid reading the data port directly.

At 64 MiB GDB observed 12 IRQ1 events and 12 master EOI calls for A, B, Enter, Space, Backspace and left Shift. The byte pairs were 1E/9E, 30/B0, 1C/9C, 39/B9, 0E/8E and 2A/AA (hex). Master ISR changed from 0x02 to 0x00 and IF from 0 to 1 on return. No timer ticks or rejected bytes were recorded. ELF runs at 32, 64 and 128 MiB and a GRUB ISO run at 64 MiB received both A and B.

## Step 12.1.4: Set 1 events

The IRQ handler feeds one byte at a time to the private decoder. For ordinary codes in the numeric range 0x01–0x58, the sequence `1E 1E 9E` yields `(0x1E, 1, 0)`, `(0x1E, 1, 1)` and `(0x1E, 0, 0)` in field order `scancode, pressed, repeat`. A break is reported even if its make was missed. The range check is not a key map. No ASCII or modifier logic is active.

- 0xE0 suppresses the next non-prefix byte. Repeated prefixes keep the decoder waiting. Print Screen make and break each consist of two such pairs. The embedded Shift bytes leave the real Shift state untouched.
- 0xE1 starts matching Pause (`E1 1D 45 E1 9D C5`). A mismatch discards the offending byte unless it starts a new prefix. No event is produced for the sequence.
- A malformed Pause, an out-of-range ordinary code or a keyboard parity/timeout error increments `error_count`. The driver calls `reset_decoder()` to clear both prefix state and all held keys because a release may have been lost. A held key can then look like a fresh press. AUX increments the rejection count without changing keyboard state. There is no prefix timeout. A truncated sequence may consume a following key.

At the EOI breakpoint inspect `x/3ub &last_event` and `p *(unsigned int *)&event_count`. Skipped bytes leave the last event unchanged. In QEMU at 64 MiB, Shift+A produced four events. Right Ctrl, Up, Print Screen and Pause together produced 22 bytes and no events. Holding A with `sendkey a 1200` produced only make and break. QMP `input-send-event` supplied two more makes before release to test repeat detection independently of typematic timing. A temporary test with simulated port reads checked malformed sequences and error recovery.

## Step 12.1.5. ASCII

Designated indices in the US table start contiguous groups of Set 1 codes. The decoder limits the index to 0x01–0x58. C initializes unspecified entries to zero, meaning no character. At a breakpoint in `pic_send_eoi`, `x/ub &last_ascii` shows 97, 97, 0 for `1E 1E 9E`.

QEMU with 64 MiB and QMP verified press, repeat and release for the following keys (30 events). The first six show the ASCII value on press, the rest yield zero.

`a=97, 1=49, apostrophe=39, backslash=92, slash=47, spc=32, shift, ret, backspace, f12`

## Step 12.1.6. Shift and Caps Lock

Holding either left (0x2A) or right (0x36) Shift activates Shift. A fresh Caps Lock press (0x3A) toggles the mode. Repeats and releases preserve it. For letters, `shift != caps_lock` selects uppercase. With Shift held, the `shifted` table replaces digits and punctuation. Space stays unchanged. The driver does not control the keyboard LED.

QEMU with 64 MiB, QMP and GDB verified all four combinations for A, both Shift keys together and individually, releasing left while holding right, Caps Lock repeat, 21 shifted symbols and space. With Shift and Caps Lock active at `pic_send_eoi`, the GDB command `set {unsigned int}&pause_pos = 1` simulated a Pause prefix. Pressing B incremented `error_count` without a new event. The driver cleared `key_down` and preserved Caps Lock. After releasing B and Shift, A yielded 65, then 97 after toggling Caps Lock off.

## Step 12.1.7. Enter and Backspace

In the `us` table main Enter (0x1C) produces `'\n'` (LF, 10) and Backspace (0x0E) produces `'\b'` (BS, 8). Releases (0x9C and 0x8E) yield zero. The driver does not move the cursor or erase text.

In QEMU with 64 MiB, QMP sent two consecutive presses and a release for each key under all four Shift and Caps Lock combinations. At `pic_send_eoi` in GDB, `x/ub &last_ascii` showed 10, 10, 0 and 8, 8, 0 respectively. All 24 events passed. Keypad Enter bytes `E0 1C E0 9C` left `event_count`, `last_event` and `last_ascii` unchanged. A, 1, `=` and `]` also passed.

## Step 12.1.8. Ring buffer

Index `head` marks the next write and `tail` the oldest character. Both start at zero. The queue is empty when `head == tail`. If `(head + 1) % 256 == tail`, writing would fill the last free slot and make the indices equal. The driver therefore drops the new character and increments `dropped_count`. At step 12.1.8 the standard kernel had no consumer, so all new characters were lost after 255 characters. Decoder resets preserve the queue.

In QEMU with 64 MiB, QMP sent Shift+A, a B press and repeat, Enter, Backspace and F12 with releases. At `pic_send_eoi` in GDB, `x/5ub &input_buffer` showed 65, 98, 98, 10, 8. With `IF=0`, five calls to `keyboard_try_read` returned those bytes in order. The sixth returned `false` and preserved the output byte. The function leaves IF unchanged. See step 12.1.9 for reads with interrupts enabled.

A separate temporary 32-bit test covered an empty queue, a null pointer, filling 255 slots, three drops, draining and refilling 130 slots across wraparound, FIFO order and another 4096 write/read pairs.

## Step 12.1.9. Preserving IF on reads

For a null pointer, `keyboard_try_read()` immediately returns `false`. Otherwise `cpu_interrupts_save()` saves an EFLAGS image and executes CLI. After the queue check, byte copy and `tail` update, `cpu_interrupts_restore()` restores only IF. An empty queue takes the same restore path. In a nested section IF stays clear until the outer section exits. This protects against IRQ1 on a single CPU. Other CPUs and NMIs are unaffected.

A temporary test ISO in QEMU (64 MiB, GDB and QMP) checked successful reads, an empty queue and a null pointer with both IF values. A test wrapper waited for OBF on port 0x64 before restoring IF. At that point `irq_count=0` and `head=0`. After IF was restored, pressing and releasing A, B, C produced six IRQ1 deliveries. One read with IF=1 and two reads inside an outer critical section returned a, b, c. The final state was `head=tail=3` and IF=1. The standard image omits the test wrapper.

## 12.2. Integration verification

Commit `0517a71` was tested with the standard ISO booted through GRUB in QEMU i386 with one CPU and 64 MiB. A temporary QMP script sent events via `input-send-event`. After IRQ return the GDB script called `keyboard_try_read()` and compared each byte against the expected value. That commit had no regular input consumer. Since step 13.1.2 the [shell loop](../architecture.md) reads the queue.

| Check | Result |
|---|---|
| US layout | 26 letters, 10 digits, 11 punctuation keys, space, Enter and Backspace under four Shift and Caps Lock combinations. All 200 bytes matched. |
| Modifiers and repeats | Right Shift stayed active after left Shift was released. Repeating Caps Lock did not toggle it. For A, Enter and Backspace two presses and a release produced two characters each with correct repeat and release flags. |
| Extended sequences | Right Ctrl, Up, keypad Enter, Print Screen and Pause produced 26 bytes without events or characters. |
| Full queue | After 255 writes, x and y were dropped. After 130 reads and 130 more writes, z was dropped. All 385 accepted bytes matched across wraparound. |
| Reuse | 20 batches of 15 characters, draining after each batch. All 300 bytes matched. |

Including the initial abc check, the driver received 1838 Set 1 bytes and produced 1812 events. Reads returned 896 characters. Final values were `head=tail=128`, `dropped_count=3`, `error_count=0`. No losses were observed beyond the three deliberate writes to a full queue. Input was batched and maximum throughput was not measured.

A separate test ISO repeated the checks from 12.1.9 for deferred IRQ1 and nested IF preservation. Images from `make -B iso VMM_TESTS=1` and `make -B iso HEAP_TESTS=1` passed 8/8 and 12/12 respectively at 32, 64 and 128 MiB. All six runs reported zero leaked frames. The standard image was restored with `make -B iso`.

## References (English)

- [OSDev, i8042 controller](https://wiki.osdev.org/%228042%22_PS/2_Controller)
- [OSDev, PS/2 keyboard](https://wiki.osdev.org/PS/2_Keyboard)
- [QEMU, i8042 model, upstream source](https://raw.githubusercontent.com/qemu/qemu/master/hw/input/pckbd.c)
- [Intel 80386 Programmer's Reference Manual, section 9.6](https://www.scs.stanford.edu/05au-cs240c/lab/i386/s09_06.htm)
