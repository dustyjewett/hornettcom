#!/bin/bash
# Quick monitor for piping to analyze_devices.sh

devices=($(ls /dev/cu.usbmodem* 2>/dev/null))

if [ ${#devices[@]} -eq 0 ]; then
    echo "❌ No devices found" >&2
    exit 1
fi

# Monitor all devices simultaneously with immediate output
for device in "${devices[@]}"; do
    (
        device_name=$(basename "$device")
        while IFS= read -r line; do
            timestamp=$(date '+%H:%M:%S')
            echo "[$timestamp] $device_name: $line"
        done < "$device" 2>/dev/null
    ) &
done

# Wait for all background jobs
wait