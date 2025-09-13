# ESP-IDF v5.5.1 Setup Guide for Hornettcom

## Quick Installation (Recommended)

### 1. Clean Installation
```bash
# Remove any old ESP-IDF installations (if they exist)
rm -rf ~/esp-idf ~/esp-idf-*

# Clone latest stable ESP-IDF v5.5.1
git clone -b v5.5.1 --recursive https://github.com/espressif/esp-idf.git ~/esp-idf
cd ~/esp-idf

# Install tools for ESP32 and ESP32-S3 (your hardware)
./install.sh esp32,esp32s3

# Set up environment (add to ~/.bashrc or ~/.zshrc for permanent)
source ~/esp-idf/export.sh

# Verify installation
idf.py --version
# Should output: ESP-IDF v5.5.1
```

### 2. Permanent Environment Setup
Add to your shell profile (`~/.bashrc`, `~/.zshrc`, or `~/.profile`):
```bash
# ESP-IDF v5.5.1
alias get_idf='source $HOME/esp-idf/export.sh'
export IDF_PATH=$HOME/esp-idf
```

Then reload your shell: `source ~/.bashrc` (or restart terminal)

## Platform-Specific Instructions

### macOS
```bash
# Install prerequisites
brew install cmake ninja dfu-util python3

# Clone and install ESP-IDF
git clone -b v5.5.1 --recursive https://github.com/espressif/esp-idf.git ~/esp-idf
cd ~/esp-idf && ./install.sh esp32,esp32s3
```

### Ubuntu/Debian Linux
```bash
# Install prerequisites
sudo apt-get install git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0

# Clone and install ESP-IDF
git clone -b v5.5.1 --recursive https://github.com/espressif/esp-idf.git ~/esp-idf
cd ~/esp-idf && ./install.sh esp32,esp32s3
```

### Windows (WSL2 Recommended)
```bash
# In WSL2 Ubuntu
sudo apt-get update
sudo apt-get install git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0

# Clone and install ESP-IDF
git clone -b v5.5.1 --recursive https://github.com/espressif/esp-idf.git ~/esp-idf
cd ~/esp-idf && ./install.sh esp32,esp32s3
```

## Common Issues and Fixes

### Issue: Submodule checkout failures
```bash
# If you see submodule errors during clone:
cd ~/esp-idf
git submodule update --init --recursive

# If still failing, try with different protocol:
git config --global url."https://".insteadOf git://
git submodule update --init --recursive
```

### Issue: Python permission errors
```bash
# On macOS/Linux, use proper Python environment:
python3 -m pip install --user virtualenv
# Then retry: ./install.sh esp32,esp32s3
```

### Issue: "idf.py: command not found"
```bash
# Make sure to source the export script:
source ~/esp-idf/export.sh

# Check if it's in PATH:
which idf.py
# Should show: ~/esp-idf/tools/idf.py

# Add to shell profile for permanent access:
echo 'alias get_idf="source $HOME/esp-idf/export.sh"' >> ~/.bashrc
```

### Issue: USB device permissions (Linux)
```bash
# Add user to dialout group for USB access:
sudo usermod -a -G dialout $USER
# Log out and back in, then:
ls -la /dev/ttyUSB*  # Should show your device
```

### Issue: Build errors with v5.5.1
```bash
# Clean build if upgrading from older ESP-IDF:
cd your-project
idf.py fullclean
idf.py build

# Update component dependencies:
idf.py reconfigure
```

## Verify Installation

### Test with Hornettcom Networking Example
```bash
# Activate ESP-IDF
source ~/esp-idf/export.sh

# Clone and test Hornettcom
git clone <hornettcom-repo>
cd hornettcom/examples/networking_test

# Quick build test
idf.py build
# Should complete without errors

# Check ESP-IDF components
idf.py --version
# Output: ESP-IDF v5.5.1

# Check available targets
idf.py --list-targets
# Should include: esp32, esp32s3 (and others)
```

## What's New in ESP-IDF v5.5.1

### Improvements for Hornettcom:
- **Better WiFi mesh stability** - Improved ESP-WIFI-MESH reliability
- **Enhanced I2S support** - Better audio performance for TLV320DAC3100
- **Updated component manager** - Better dependency handling
- **Security updates** - Latest cryptographic libraries
- **Bug fixes** - Hundreds of stability improvements over v5.3

### Breaking Changes from v5.3:
- Some WiFi API changes (handled in Hornettcom code)
- Updated component registration (CMakeLists.txt changes)
- New security defaults (certificates updated)

## Performance Tips

### For Hornettcom Development:
```bash
# Enable compiler optimizations for release builds:
idf.py menuconfig
# → Compiler options → Optimization Level → Optimize for performance (-O2)

# Enable more stack for mesh networking:
# → Component config → ESP32-specific → Main task stack size → 8192

# Reduce log verbosity for better performance:
# → Component config → Log output → Default log verbosity → Info
```

## Development Workflow

### Daily Development:
```bash
# Start new terminal session
source ~/esp-idf/export.sh  # or use 'get_idf' alias

# Build and test
cd hornettcom/examples/networking_test
idf.py build flash monitor

# To exit monitor: Ctrl+] 
```

This setup should eliminate the submodule checkout issues you experienced with v5.3 and provide a more stable development environment for Hornettcom!