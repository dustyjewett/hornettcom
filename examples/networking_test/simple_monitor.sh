#!/bin/bash
# Simple diagnostic monitor for ESP32-S3-Zero devices

echo "🔍 Simple ESP32 Monitor - Diagnostic Mode"
echo "========================================"

# Find devices
devices=($(ls /dev/cu.usbmodem* 2>/dev/null))

if [ ${#devices[@]} -eq 0 ]; then
    echo "❌ No devices found"
    exit 1
fi

echo "📱 Found ${#devices[@]} device(s):"
for i in "${!devices[@]}"; do
    echo "  $((i+1)). ${devices[i]}"
done

echo
echo "🔧 Testing device connectivity..."

# Test each device individually
for device in "${devices[@]}"; do
    echo "----------------------------------------"
    echo "Testing $device"

    # Check if device exists and is readable
    if [ -r "$device" ]; then
        echo "✅ Device is readable"

        # Try to read a few lines with timeout
        echo "📖 Reading from device (5 second timeout)..."
        timeout 5 cat "$device" 2>/dev/null | head -10 | while read -r line; do
            echo "   📡 $line"
        done || echo "   ⚠️  No output received in 5 seconds"

    else
        echo "❌ Device not readable - check permissions"
    fi
done

echo
echo "🔄 Starting continuous monitoring of all devices..."
echo "Press Ctrl+C to stop"
echo "========================================"

# Monitor all devices with simple approach
for device in "${devices[@]}"; do
    (
        device_name=$(basename "$device")
        while true; do
            if [ -r "$device" ]; then
                cat "$device" 2>/dev/null | while read -r line; do
                    timestamp=$(date '+%H:%M:%S')
                    echo "[$timestamp] $device_name: $line"
                done
            fi
            sleep 0.1
        done
    ) &
done

# Wait for Ctrl+C
trap 'echo "Stopping..."; kill $(jobs -p) 2>/dev/null; exit 0' SIGINT SIGTERM
wait