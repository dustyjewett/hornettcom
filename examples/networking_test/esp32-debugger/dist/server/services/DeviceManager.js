"use strict";
Object.defineProperty(exports, "__esModule", { value: true });
exports.DeviceManager = void 0;
const serialport_1 = require("serialport");
const parser_readline_1 = require("@serialport/parser-readline");
const FileManager_1 = require("./FileManager");
class DeviceManager {
    constructor(io) {
        this.io = io;
        this.devices = new Map();
        this.fileManager = new FileManager_1.FileManager();
        this.activeCaptures = new Map();
        this.isMonitoring = false;
        this.scanInterval = null;
    }
    async initialize() {
        this.startMonitoring();
    }
    startMonitoring() {
        if (this.isMonitoring)
            return;
        this.isMonitoring = true;
        this.scanDevices();
        this.scanInterval = setInterval(() => this.scanDevices(), 10000);
        this.io.emit('monitoring-status', { isMonitoring: true });
        console.log('🔍 Started device monitoring');
    }
    stopMonitoring() {
        if (!this.isMonitoring)
            return;
        this.isMonitoring = false;
        if (this.scanInterval) {
            clearInterval(this.scanInterval);
            this.scanInterval = null;
        }
        // Close all existing connections
        for (const device of this.devices.values()) {
            if (device.port && device.port.isOpen) {
                device.port.close();
            }
        }
        this.devices.clear();
        this.io.emit('devices', []);
        this.io.emit('monitoring-status', { isMonitoring: false });
        console.log('⏸️ Stopped device monitoring');
    }
    getMonitoringStatus() {
        return this.isMonitoring;
    }
    async scanDevices() {
        if (!this.isMonitoring)
            return;
        try {
            const ports = await serialport_1.SerialPort.list();
            const esp32Ports = ports.filter(port => port.path.includes('usbmodem') ||
                port.path.includes('ttyUSB') ||
                port.path.includes('ttyACM'));
            // Remove disconnected devices
            for (const [path, device] of this.devices) {
                if (!esp32Ports.find(port => port.path === path)) {
                    if (device.port) {
                        device.port.close();
                    }
                    this.devices.delete(path);
                }
            }
            // Add new devices
            for (const portInfo of esp32Ports) {
                if (!this.devices.has(portInfo.path)) {
                    await this.connectDevice(portInfo.path);
                }
            }
            // Broadcast device status
            this.io.emit('devices', this.getDevices());
        }
        catch (error) {
            console.error('Device scan error:', error);
        }
    }
    async connectDevice(path) {
        try {
            const port = new serialport_1.SerialPort({
                path,
                baudRate: 115200,
                autoOpen: false
            });
            const parser = port.pipe(new parser_readline_1.ReadlineParser({ delimiter: '\n' }));
            const device = {
                path,
                name: this.getDeviceName(path),
                status: 'disconnected',
                lastSeen: new Date(),
                messagesReceived: 0,
                messagesSent: 0,
                errors: 0,
                port,
                parser
            };
            port.on('open', () => {
                device.status = 'connected';
                device.lastSeen = new Date();
                this.io.emit('device-status', { path, status: 'connected' });
                console.log(`📱 Device connected: ${device.name}`);
            });
            port.on('error', (error) => {
                device.status = 'error';
                device.errors++;
                console.error(`❌ Device error on ${device.name}:`, error);
                this.io.emit('device-status', { path, status: 'error', error: error.message });
            });
            port.on('close', () => {
                device.status = 'disconnected';
                this.io.emit('device-status', { path, status: 'disconnected' });
                console.log(`🔌 Device disconnected: ${device.name}`);
            });
            parser.on('data', (line) => {
                this.handleLogLine(device, line.trim());
            });
            this.devices.set(path, device);
            // Try to open the port
            await new Promise((resolve, reject) => {
                port.open((error) => {
                    if (error)
                        reject(error);
                    else
                        resolve();
                });
            });
        }
        catch (error) {
            console.error(`Failed to connect to device ${path}:`, error);
        }
    }
    handleLogLine(device, line) {
        device.lastSeen = new Date();
        // Parse log entry
        const logEntry = {
            timestamp: new Date(),
            device: device.name,
            line,
            level: this.extractLogLevel(line),
            tag: this.extractTag(line),
            message: this.extractMessage(line)
        };
        // Update device statistics
        if (line.includes('Messages - Sent:')) {
            const match = line.match(/Sent:\s*(\d+)/);
            if (match)
                device.messagesSent = parseInt(match[1]);
        }
        if (line.includes('Received:')) {
            const match = line.match(/Received:\s*(\d+)/);
            if (match)
                device.messagesReceived = parseInt(match[1]);
        }
        if (line.includes('ERROR') || line.includes('FAIL')) {
            device.errors++;
        }
        // Store to active captures
        this.storeToActiveCaptures(logEntry);
        // Broadcast real-time log
        this.io.emit('log-entry', logEntry);
        // Update device status
        this.io.emit('device-update', {
            path: device.path,
            messagesReceived: device.messagesReceived,
            messagesSent: device.messagesSent,
            errors: device.errors,
            lastSeen: device.lastSeen
        });
    }
    extractLogLevel(line) {
        const match = line.match(/\s([VDIWE])\s/);
        return match ? match[1] : 'I';
    }
    extractTag(line) {
        const match = line.match(/\s([A-Z_]+):\s/);
        return match ? match[1] : 'UNKNOWN';
    }
    extractMessage(line) {
        const match = line.match(/\s[A-Z_]+:\s(.+)/);
        return match ? match[1] : line;
    }
    getDeviceName(path) {
        const match = path.match(/usbmodem(\d+)/);
        return match ? `ESP32-${match[1]}` : path.split('/').pop() || path;
    }
    storeToActiveCaptures(logEntry) {
        // Store log entry to all active captures
        for (const [captureId] of this.activeCaptures) {
            this.fileManager.appendToCapture(captureId, logEntry);
        }
    }
    async startCapture(name, durationMinutes) {
        // Reset all connected ESP32 devices before starting capture
        console.log('🔄 Resetting all ESP32 devices before capture...');
        const resetResults = await this.resetAllDevices();
        // Log reset results
        const successCount = resetResults.filter(r => r.success).length;
        const failCount = resetResults.filter(r => !r.success && !r.skipped).length;
        const skipCount = resetResults.filter(r => r.skipped).length;
        console.log(`🔄 Reset summary: ${successCount} successful, ${failCount} failed, ${skipCount} skipped`);
        this.io.emit('device-reset-summary', {
            total: resetResults.length,
            successful: successCount,
            failed: failCount,
            skipped: skipCount,
            results: resetResults
        });
        const captureId = this.fileManager.createCapture(name);
        if (durationMinutes) {
            const timer = setTimeout(() => {
                this.stopCapture(captureId);
            }, durationMinutes * 60 * 1000);
            this.activeCaptures.set(captureId, timer);
        }
        else {
            // Indefinite capture - use a placeholder timer reference
            this.activeCaptures.set(captureId, setTimeout(() => { }, 0));
        }
        this.io.emit('capture-started', { captureId, name, duration: durationMinutes });
        return captureId;
    }
    stopCapture(captureId) {
        const timer = this.activeCaptures.get(captureId);
        if (timer) {
            clearTimeout(timer);
            clearInterval(timer);
            this.activeCaptures.delete(captureId);
        }
        this.fileManager.finalizeCapture(captureId);
        this.io.emit('capture-stopped', { captureId });
    }
    getDevices() {
        return Array.from(this.devices.values()).map(device => ({
            path: device.path,
            name: device.name,
            status: device.status,
            lastSeen: device.lastSeen,
            messagesReceived: device.messagesReceived,
            messagesSent: device.messagesSent,
            errors: device.errors
        }));
    }
    // Get active capture IDs for shutdown
    getActiveCaptures() {
        return Array.from(this.activeCaptures.keys());
    }
    // ESP32 Reset functionality
    async resetAllDevices() {
        const connectedDevices = Array.from(this.devices.values()).filter(device => device.status === 'connected' && device.port && device.port.isOpen);
        console.log(`🔄 Found ${connectedDevices.length} connected devices to reset`);
        if (connectedDevices.length === 0) {
            return [];
        }
        // Reset all devices in parallel with timeout
        const resetPromises = connectedDevices.map(device => this.resetSingleDevice(device));
        // Wait for all reset operations with a global timeout
        try {
            const results = await Promise.allSettled(resetPromises);
            return results.map((result, index) => {
                if (result.status === 'fulfilled') {
                    return result.value;
                }
                else {
                    return {
                        device: connectedDevices[index].name,
                        success: false,
                        error: `Reset timeout or promise rejection: ${result.reason}`
                    };
                }
            });
        }
        catch (error) {
            console.error('Error during parallel device reset:', error);
            return connectedDevices.map(device => ({
                device: device.name,
                success: false,
                error: `Reset operation failed: ${error}`
            }));
        }
    }
    async resetSingleDevice(device) {
        const deviceName = device.name;
        const port = device.port;
        if (!port || !port.isOpen) {
            return {
                device: deviceName,
                success: false,
                skipped: true,
                reason: 'Device port is not open'
            };
        }
        try {
            console.log(`🔄 Resetting device: ${deviceName}`);
            // ESP32 reset sequence using DTR/RTS control lines
            // DTR and RTS are active-low signals (True = 0V, False = VCC)
            // Step 1: Put ESP32 into reset (EN=0, GPIO0=1 for normal boot)
            // DTR controls EN pin (reset), RTS controls GPIO0 (boot mode)
            await this.setControlLines(port, { dtr: true, rts: false });
            await this.delay(100); // Hold reset for 100ms
            // Step 2: Release reset for normal boot (EN=1, GPIO0=1)
            await this.setControlLines(port, { dtr: false, rts: true });
            await this.delay(50); // Brief delay for stable boot
            // Step 3: Release all control lines to normal state
            await this.setControlLines(port, { dtr: false, rts: false });
            console.log(`✅ Successfully reset device: ${deviceName}`);
            // Broadcast reset success to connected clients
            this.io.emit('device-reset', {
                device: deviceName,
                path: device.path,
                success: true,
                timestamp: new Date()
            });
            return {
                device: deviceName,
                success: true
            };
        }
        catch (error) {
            const errorMessage = error instanceof Error ? error.message : String(error);
            console.error(`❌ Failed to reset device ${deviceName}:`, errorMessage);
            // Broadcast reset failure to connected clients
            this.io.emit('device-reset', {
                device: deviceName,
                path: device.path,
                success: false,
                error: errorMessage,
                timestamp: new Date()
            });
            return {
                device: deviceName,
                success: false,
                error: errorMessage
            };
        }
    }
    setControlLines(port, signals) {
        return new Promise((resolve, reject) => {
            // Use a timeout to prevent hanging on unresponsive devices
            const timeout = setTimeout(() => {
                reject(new Error('Control line operation timeout (5s)'));
            }, 5000);
            port.set(signals, (error) => {
                clearTimeout(timeout);
                if (error) {
                    reject(new Error(`Failed to set control lines: ${error.message}`));
                }
                else {
                    resolve();
                }
            });
        });
    }
    delay(ms) {
        return new Promise(resolve => setTimeout(resolve, ms));
    }
    // Manual reset endpoint - can be called independently
    async resetDevices() {
        console.log('🔄 Manual reset requested for all devices');
        return this.resetAllDevices();
    }
    // Cleanup method for graceful shutdown
    cleanup() {
        // Stop all active captures
        for (const captureId of this.activeCaptures.keys()) {
            this.stopCapture(captureId);
        }
        // Close all serial ports
        for (const device of this.devices.values()) {
            if (device.port && device.port.isOpen) {
                device.port.close();
            }
        }
    }
}
exports.DeviceManager = DeviceManager;
//# sourceMappingURL=DeviceManager.js.map