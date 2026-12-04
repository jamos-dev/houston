#!/bin/bash
# Capture a screenshot from QEMU via monitor port
# Usage: ./qemu-screenshot.sh [port] [output]

PORT=${1:-1234}
OUTPUT=${2:/tmp/qemu-screenshot.png}

# Send screendump command via netcat
echo "screendump /tmp/qemu-screenshot-raw.bmp" | nc -w 2 -N localhost:$PORT

# Wait for QEMU to write the file
sleep 0.5

# Convert BMP to PNG if file exists
if [ -f /tmp/qemu-screenshot-raw.bmp ]; then
    convert /tmp/qemu-screenshot-raw.bmp "$OUTPUT" 2>/dev/null
    rm -f /tmp/qemu-screenshot-raw.bmp
    if [ $? -eq 0 ]; then
        echo "Screenshot saved to $OUTPUT"
    else
        echo "Error converting BMP to PNG"
        exit 1
    fi
else
    echo "No screenshot file found. Is QEMU running with monitor on port $PORT?"
    exit 1
fi
