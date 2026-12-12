# Project Notes

## QEMU Screenshot

To capture a screenshot from a running QEMU instance:

1. Start QEMU with a Unix socket monitor:
   ```
   qemu-system-i386 -kernel build/houston.elf -serial stdio -smp 1 -m 64 -monitor unix:/tmp/qemu.sock,server,nowait &
   ```

2. Wait a few seconds for the kernel to boot and display output.

3. Run the screenshot script:
   ```
   python3 qemu_screenshot.py /tmp/qemu.sock /tmp/qemu-screenshot.bmp
   ```

The script sends `screendump` command to QEMU via the Unix socket and saves a BMP file.

To stop QEMU:
```
killall qemu-system-i386
```
