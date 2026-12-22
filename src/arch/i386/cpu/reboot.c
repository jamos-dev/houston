#include "arch/i386/reboot.h"
#include "arch/i386/cpu.h"
#include "arch/i386/io.h"

/* Port 0x64 reads controller status and accepts controller commands. */
#define I8042_STATUS_COMMAND_PORT 0x64u
#define I8042_INPUT_FULL          0x02u
#define I8042_RESET_PULSE         0xFEu /* Pulse output bit 0 low. */
#define I8042_POLL_LIMIT          10000u

void cpu_reboot(void)
{
    uint32_t flags = cpu_interrupts_save();

    /* IRQ0 cannot advance the PIT tick counter while IF is clear. */
    for (unsigned int i = 0; i < I8042_POLL_LIMIT; ++i) {
        if ((inb(I8042_STATUS_COMMAND_PORT) & I8042_INPUT_FULL) == 0) {
            outb(I8042_STATUS_COMMAND_PORT, I8042_RESET_PULSE);
            cpu_halt();
        }
    }

    cpu_interrupts_restore(flags);
}
