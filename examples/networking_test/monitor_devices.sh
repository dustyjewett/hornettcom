#!/bin/bash
#
# ESP32-S3-Zero Mesh Network Monitor (Shell Version)
# Simple shell script to monitor multiple ESP32 devices
#

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
CYAN='\033[0;36m'
NC='\033[0m' # No Color

echo -e "${CYAN}🔍 ESP32-S3-Zero Mesh Network Monitor${NC}"
echo "=================================================="

# Find ESP32 devices
find_devices() {
    local devices=()
    for pattern in /dev/cu.usbmodem* /dev/tty.usbmodem* /dev/cu.usbserial* /dev/tty.usbserial*; do
        if [[ -e $pattern ]]; then
            # Prefer cu. devices over tty. devices
            if [[ $pattern == *"cu."* ]]; then
                devices+=("$pattern")
            fi
        fi
    done

    # Remove duplicates
    local unique_devices=($(printf "%s\n" "${devices[@]}" | sort -u))
    echo "${unique_devices[@]}"
}

# Monitor a single device in background
monitor_device() {
    local device="$1"
    local device_id="$2"
    local color="$3"

    echo -e "${GREEN}📱 Starting monitor for $device_id on $device${NC}"

    # Use screen to create a persistent session
    if command -v screen &> /dev/null; then
        screen -dmS "esp32_$device_id" bash -c "
            while true; do
                if [[ -e '$device' ]]; then
                    cat '$device' 2>/dev/null | while read -r line; do
                        timestamp=\$(date '+%H:%M:%S.%3N')
                        echo -e \"${color}[\$timestamp] $device_id: \$line${NC}\"
                    done
                else
                    echo -e \"${RED}❌ Device $device disconnected${NC}\"
                    sleep 2
                fi
                sleep 0.1
            done
        "
    else
        # Fallback without screen
        (
            while true; do
                if [[ -e "$device" ]]; then
                    cat "$device" 2>/dev/null | while read -r line; do
                        timestamp=$(date '+%H:%M:%S.%3N' 2>/dev/null || date '+%H:%M:%S')
                        echo -e "${color}[${timestamp}] $device_id: $line${NC}"
                    done
                else
                    echo -e "${RED}❌ Device $device disconnected${NC}"
                    sleep 2
                fi
                sleep 0.1
            done
        ) &
        echo $! > "/tmp/esp32_monitor_${device_id}.pid"
    fi
}

# Cleanup function
cleanup() {
    echo -e "\n${YELLOW}🛑 Stopping monitors...${NC}"

    if command -v screen &> /dev/null; then
        # Kill all screen sessions starting with esp32_
        screen -ls | grep -o '[0-9]*\.esp32_[^[:space:]]*' | cut -d. -f1 | xargs -r kill 2>/dev/null || true
    else
        # Kill background processes
        for pidfile in /tmp/esp32_monitor_*.pid; do
            if [[ -f "$pidfile" ]]; then
                local pid=$(cat "$pidfile")
                kill "$pid" 2>/dev/null || true
                rm -f "$pidfile"
            fi
        done
    fi

    echo -e "${GREEN}✅ Monitor stopped.${NC}"
    exit 0
}

# Set up signal handlers
trap cleanup SIGINT SIGTERM

# Main execution
main() {
    local devices=($(find_devices))

    if [[ ${#devices[@]} -eq 0 ]]; then
        echo -e "${RED}❌ No ESP32 devices found. Please connect your ESP32-S3-Zero devices.${NC}"
        exit 1
    fi

    echo -e "${BLUE}📱 Found ${#devices[@]} device(s):${NC}"
    for i in "${!devices[@]}"; do
        echo "  $((i+1)). ${devices[i]}"
    done

    echo -e "\n${CYAN}🔄 Starting monitors...${NC}"

    # Colors for different devices
    local colors=("${GREEN}" "${BLUE}" "${YELLOW}" "${CYAN}")

    # Start monitoring each device
    for i in "${!devices[@]}"; do
        local device_id="ESP32-$((i+1))"
        local color="${colors[$((i % ${#colors[@]}))]}"
        monitor_device "${devices[i]}" "$device_id" "$color"
    done

    echo -e "\n${GREEN}🎯 Monitoring ${#devices[@]} device(s). Press Ctrl+C to stop.${NC}"
    echo "=================================================="

    # Wait for user interrupt
    if command -v screen &> /dev/null; then
        # If using screen, monitor the sessions
        while true; do
            sleep 1
            # Check if any sessions are still running
            if ! screen -ls | grep -q 'esp32_'; then
                echo -e "${YELLOW}⚠️  All monitoring sessions ended${NC}"
                break
            fi
        done
    else
        # Wait indefinitely for Ctrl+C
        while true; do
            sleep 1
        done
    fi
}

main "$@"