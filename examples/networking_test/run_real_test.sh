#!/bin/bash
# Run the REAL 8-hour ESP-NOW Load Test with connected devices

echo "🧪 REAL ESP32 Device Load Test Runner"
echo "====================================="

# Check if virtual environment exists
if [ ! -d "load_test_env" ]; then
    echo "❌ Virtual environment not found. Please run the setup first."
    exit 1
fi

# Install additional dependency for serial communication
echo "📦 Installing serial communication dependency..."
source load_test_env/bin/activate
pip install pyserial

# Run the real device load test
echo "🚀 Starting real device load test..."
python run_real_load_test.py