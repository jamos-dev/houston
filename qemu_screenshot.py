#!/usr/bin/env python3
"""Send screendump command to QEMU via Unix socket monitor."""
import socket
import sys
import time

def screendump(qemu_sock, output_path="/tmp/qemu-screenshot.bmp"):
    sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    sock.connect(qemu_sock)
    sock.sendall(f"screendump {output_path}\n".encode())
    time.sleep(0.5)
    sock.close()

if __name__ == "__main__":
    sock_path = sys.argv[1] if len(sys.argv) > 1 else "/tmp/qemu.sock"
    output = sys.argv[2] if len(sys.argv) > 2 else "/tmp/qemu-screenshot.bmp"
    screendump(sock_path, output)
    print(f"Screenshot command sent to {sock_path}")
