#!/bin/bash
# Build and Flash script for Heltec TTNMapper (Linux/macOS)
# Configure COM_PORT and BAUD_RATE as needed

COM_PORT="/dev/ttyUSB0"  # Linux: /dev/ttyUSB0, /dev/ttyACM0, macOS: /dev/cu.usbserial-*
BAUD_RATE=921600

# Check if IDF_PATH is set
if [ -z "$IDF_PATH" ]; then
    echo "Error: IDF_PATH not set. Please source ESP-IDF export.sh first."
    echo ""
    echo "Try: source /path/to/esp-idf/export.sh"
    exit 1
fi

echo ""
echo "===== Heltec TTNMapper Build and Flash ====="
echo "COM Port: $COM_PORT"
echo "Baud Rate: $BAUD_RATE"
echo ""

# Full clean and build
echo "[1/4] Cleaning..."
idf.py fullclean
if [ $? -ne 0 ]; then
    echo "Error during clean"
    exit 1
fi

echo "[2/4] Building..."
idf.py build
if [ $? -ne 0 ]; then
    echo "Error during build"
    exit 1
fi

echo "[3/4] Flashing..."
idf.py -p "$COM_PORT" -b "$BAUD_RATE" flash
if [ $? -ne 0 ]; then
    echo "Error during flash"
    echo ""
    echo "Troubleshooting:"
    echo "- Verify USB cable is connected"
    echo "- Check COM port: ls -la /dev/tty*"
    echo "- Try pressing BOOT button on device during flash"
    echo "- If using USB hub, try connecting directly to computer"
    exit 1
fi

echo "[4/4] Starting monitor (Ctrl+] to exit)..."
idf.py -p "$COM_PORT" monitor
