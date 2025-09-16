# ESP32 Debugger & Analysis Tool

A comprehensive real-time debugging and analysis tool for ESP32 devices, built with React, TypeScript, and Node.js.

## Features

### 📊 Real-Time Dashboard
- Live monitoring of up to 8 ESP32 devices
- Device status indicators (connected, disconnected, error states)
- Real-time message statistics and health metrics
- Network topology visualization

### 📝 Log Capture & Storage
- Continuous logging to disk with timestamps
- Configurable capture duration (minutes to hours)
- JSONL format for efficient processing
- Automatic file management and cleanup

### 🔍 Intelligent Analysis
- Automatic detection of:
  - Device reboots and stack overflows
  - Mesh network connection issues
  - Message delivery failures
  - Performance bottlenecks
- Issue severity classification (low, medium, high, critical)
- Network health scoring and recommendations

### 💻 User Interface
- Modern React dashboard with real-time updates
- Searchable and filterable log viewer
- Capture management and analysis results
- Export capabilities for logs and reports
- Dark mode support

## Quick Start

### Prerequisites
- Node.js 18+
- ESP32 devices connected via USB
- macOS, Linux, or Windows

### Installation

```bash
# Clone or navigate to the project directory
cd esp32-debugger

# Run setup script
./setup.sh

# Start the application
npm run dev
```

The dashboard will open at `http://localhost:5173`

## Usage

### Starting a Capture
1. Open the dashboard
2. Click "Start Capture"
3. Enter a name and optional duration
4. The tool will automatically detect and monitor all connected ESP32 devices

### Viewing Analysis
1. Navigate to "Captures" in the sidebar
2. Select a completed capture
3. View automated analysis including:
   - Device statistics and health metrics
   - Detected issues with severity levels
   - Network topology and mesh health
   - Timeline of events and errors

### Real-Time Monitoring
- The dashboard shows live status of all devices
- Green indicators: healthy and connected
- Orange indicators: warnings or intermittent issues
- Red indicators: errors or disconnected devices

## Architecture

### Backend (Node.js + TypeScript)
- **DeviceManager**: Handles serial connections and real-time monitoring
- **FileManager**: Manages capture files and metadata
- **LogAnalyzer**: Processes logs and detects issues
- **WebSocket API**: Real-time communication with frontend

### Frontend (React + TypeScript)
- **Dashboard**: Real-time device monitoring
- **Captures**: Log file management and browsing
- **Analysis**: Detailed issue detection and reporting
- **Components**: Reusable UI components for device status, logs, charts

### Data Storage
- **SQLite**: Structured data and metadata
- **JSONL Files**: Raw log entries for efficient streaming
- **File System**: Organized capture storage with automatic cleanup

## Configuration

### Environment Variables
```bash
PORT=3001                    # Backend server port
LOG_LEVEL=info              # Logging level
CAPTURE_DIR=./captures      # Directory for log files
MAX_CAPTURE_SIZE=100MB      # Maximum size per capture
```

### Device Detection
The tool automatically detects ESP32 devices on:
- macOS: `/dev/cu.usbmodem*`
- Linux: `/dev/ttyUSB*`, `/dev/ttyACM*`
- Windows: `COM*` ports

## API Reference

### REST Endpoints
- `GET /api/devices` - Get all connected devices
- `GET /api/captures` - List all captures
- `GET /api/captures/:id` - Get capture details
- `GET /api/captures/:id/analysis` - Get analysis results
- `POST /api/captures/start` - Start new capture
- `POST /api/captures/:id/stop` - Stop active capture

### WebSocket Events
- `devices` - Device status updates
- `log-entry` - Real-time log entries
- `capture-started` - Capture began
- `capture-stopped` - Capture completed
- `device-update` - Device statistics update

## Troubleshooting

### Device Not Detected
1. Check USB connection
2. Verify device permissions: `ls -la /dev/cu.usbmodem*`
3. Ensure no other serial monitors are connected
4. Try unplugging and reconnecting the device

### Capture Issues
1. Check disk space in captures directory
2. Verify write permissions
3. Stop other captures before starting new ones
4. Check log level configuration

### Analysis Problems
1. Ensure capture has sufficient data (>100 log entries)
2. Check for corrupted log files
3. Verify timestamps are sequential
4. Review analysis algorithm parameters

## Development

### Running in Development Mode
```bash
# Backend only
npm run server:dev

# Frontend only
npm run client:dev

# Both simultaneously
npm run dev
```

### Building for Production
```bash
npm run build
npm start
```

### Project Structure
```
esp32-debugger/
├── src/server/          # Backend Node.js code
├── client/              # React frontend
├── captures/            # Log capture files
├── docs/               # Documentation
└── scripts/            # Build and deployment scripts
```

## Contributing

1. Fork the repository
2. Create a feature branch: `git checkout -b feature/amazing-feature`
3. Make your changes and add tests
4. Commit: `git commit -m 'Add amazing feature'`
5. Push: `git push origin feature/amazing-feature`
6. Submit a pull request

## License

This project is licensed under the MIT License - see the LICENSE file for details.

---

## ESP32 Integration

This tool is specifically designed for ESP32-based projects using ESP-IDF framework. It automatically recognizes and parses:

- ESP-IDF log format with timestamps and tags
- Mesh networking events and statistics
- Device boot sequences and error conditions
- Memory usage and stack overflow detection
- Network performance metrics

Perfect for debugging complex ESP32 mesh networks, IoT deployments, and real-time systems.