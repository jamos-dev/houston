/* Houston - Kernel main entry point */

void kernel_main(void) {
    /* TODO: kernel initialization */
    while (1) {
        __asm__ volatile("hlt");
    }
}
