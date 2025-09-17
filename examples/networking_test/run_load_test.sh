#!/bin/bash
# Run the 8-hour ESP-NOW Load Test Dashboard

echo "🧪 Starting 8-hour ESP-NOW Load Test Dashboard"
echo "=============================================="

# Check if virtual environment exists
if [ ! -d "load_test_env" ]; then
    echo "❌ Virtual environment not found. Please run the setup first."
    exit 1
fi

# Activate virtual environment and run dashboard
source load_test_env/bin/activate
python load_test_dashboard.py