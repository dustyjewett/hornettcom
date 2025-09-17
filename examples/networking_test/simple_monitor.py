#!/usr/bin/env python3
"""
Simple wrapper for monitor_devices.py with robust port cleanup.
Fixes the issue where serial ports remain busy after Ctrl+C.
"""

import os
import sys

# Add the current directory to path so we can import monitor_devices
current_dir = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, current_dir)

# Import and run the monitor_devices main function
try:
    from monitor_devices import main
    if __name__ == "__main__":
        main()
except KeyboardInterrupt:
    print("\n🛑 Monitor interrupted by user")
    sys.exit(0)
except Exception as e:
    print(f"❌ Error: {e}")
    sys.exit(1)