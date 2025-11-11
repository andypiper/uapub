#!/bin/bash
# μAPub Build Helper Script

set -e  # Exit on error

echo "======================================"
echo "μAPub Build Helper"
echo "======================================"
echo ""

# Check if ESP-IDF is installed
if [ -z "$IDF_PATH" ]; then
    echo "❌ ESP-IDF not found!"
    echo ""
    echo "Please install ESP-IDF and run:"
    echo "  . \$HOME/esp/esp-idf/export.sh"
    echo ""
    echo "Installation guide:"
    echo "  https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/"
    exit 1
fi

echo "✓ ESP-IDF found: $IDF_PATH"
echo ""

# Configuration check
if [ ! -f "main/config.h" ]; then
    echo "❌ main/config.h not found!"
    exit 1
fi

# Check if config has been customized
if grep -q "your-wifi-ssid" main/config.h; then
    echo "⚠️  WARNING: Default WiFi credentials detected!"
    echo ""
    echo "Please edit main/config.h and set:"
    echo "  - WIFI_SSID"
    echo "  - WIFI_PASSWORD"
    echo "  - DOMAIN"
    echo "  - USERNAME"
    echo ""
    read -p "Continue anyway? (y/n) " -n 1 -r
    echo ""
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        exit 1
    fi
fi

# Menu
echo "Select an action:"
echo "1) Build only"
echo "2) Build and flash"
echo "3) Build, flash, and monitor"
echo "4) Monitor only"
echo "5) Clean build"
echo "6) Menuconfig"
echo ""
read -p "Enter choice [1-6]: " choice

case $choice in
    1)
        echo "Building..."
        idf.py build
        echo ""
        echo "✓ Build complete!"
        echo "Binary: build/uapub.bin"
        ;;
    2)
        echo "Building and flashing..."
        read -p "Enter serial port (e.g., /dev/ttyUSB0): " port
        idf.py -p "$port" build flash
        echo ""
        echo "✓ Flash complete!"
        ;;
    3)
        echo "Building, flashing, and monitoring..."
        read -p "Enter serial port (e.g., /dev/ttyUSB0): " port
        idf.py -p "$port" build flash monitor
        ;;
    4)
        echo "Opening serial monitor..."
        read -p "Enter serial port (e.g., /dev/ttyUSB0): " port
        idf.py -p "$port" monitor
        ;;
    5)
        echo "Cleaning build directory..."
        idf.py fullclean
        echo ""
        echo "✓ Clean complete!"
        ;;
    6)
        echo "Opening menuconfig..."
        idf.py menuconfig
        ;;
    *)
        echo "Invalid choice!"
        exit 1
        ;;
esac

echo ""
echo "======================================"
echo "Useful commands:"
echo "======================================"
echo "Build:           idf.py build"
echo "Flash:           idf.py -p PORT flash"
echo "Monitor:         idf.py -p PORT monitor"
echo "Clean:           idf.py fullclean"
echo "Menuconfig:      idf.py menuconfig"
echo ""
echo "To test endpoints:"
echo "  ./test_endpoints.sh your-domain.com username"
echo ""
