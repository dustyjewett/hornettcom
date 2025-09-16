import { SerialPort } from 'serialport';
import { ReadlineParser } from '@serialport/parser-readline';
import { Server } from 'socket.io';
import { FileManager } from './FileManager';
import { LogEntry, Device, DeviceStatus } from '../types';

export class DeviceManager {
  private devices: Map<string, Device> = new Map();
  private fileManager = new FileManager();
  private activeCaptures: Map<string, NodeJS.Timer> = new Map();

  constructor(private io: Server) {}

  async initialize() {
    await this.scanDevices();
    // Rescan every 10 seconds
    setInterval(() => this.scanDevices(), 10000);
  }

  private async scanDevices() {
    try {
      const ports = await SerialPort.list();
      const esp32Ports = ports.filter(port =>
        port.path.includes('usbmodem') ||
        port.path.includes('ttyUSB') ||
        port.path.includes('ttyACM')
      );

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
    } catch (error) {
      console.error('Device scan error:', error);
    }
  }

  private async connectDevice(path: string) {
    try {
      const port = new SerialPort({
        path,
        baudRate: 115200,
        autoOpen: false
      });

      const parser = port.pipe(new ReadlineParser({ delimiter: '\n' }));

      const device: Device = {
        path,
        name: this.getDeviceName(path),
        status: 'disconnected' as DeviceStatus,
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

      parser.on('data', (line: string) => {
        this.handleLogLine(device, line.trim());
      });

      this.devices.set(path, device);

      // Try to open the port
      await new Promise<void>((resolve, reject) => {
        port.open((error) => {
          if (error) reject(error);
          else resolve();
        });
      });

    } catch (error) {
      console.error(`Failed to connect to device ${path}:`, error);
    }
  }

  private handleLogLine(device: Device, line: string) {
    device.lastSeen = new Date();

    // Parse log entry
    const logEntry: LogEntry = {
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
      if (match) device.messagesSent = parseInt(match[1]);
    }

    if (line.includes('Received:')) {
      const match = line.match(/Received:\s*(\d+)/);
      if (match) device.messagesReceived = parseInt(match[1]);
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

  private extractLogLevel(line: string): string {
    const match = line.match(/\s([VDIWE])\s/);
    return match ? match[1] : 'I';
  }

  private extractTag(line: string): string {
    const match = line.match(/\s([A-Z_]+):\s/);
    return match ? match[1] : 'UNKNOWN';
  }

  private extractMessage(line: string): string {
    const match = line.match(/\s[A-Z_]+:\s(.+)/);
    return match ? match[1] : line;
  }

  private getDeviceName(path: string): string {
    const match = path.match(/usbmodem(\d+)/);
    return match ? `ESP32-${match[1]}` : path.split('/').pop() || path;
  }

  private storeToActiveCaptures(logEntry: LogEntry) {
    // Store log entry to all active captures
    for (const [captureId] of this.activeCaptures) {
      this.fileManager.appendToCapture(captureId, logEntry);
    }
  }

  startCapture(name: string, durationMinutes?: number): string {
    const captureId = this.fileManager.createCapture(name);

    if (durationMinutes) {
      const timer = setTimeout(() => {
        this.stopCapture(captureId);
      }, durationMinutes * 60 * 1000);

      this.activeCaptures.set(captureId, timer);
    } else {
      // Indefinite capture - use a placeholder timer reference
      this.activeCaptures.set(captureId, setTimeout(() => {}, 0));
    }

    this.io.emit('capture-started', { captureId, name, duration: durationMinutes });
    return captureId;
  }

  stopCapture(captureId: string) {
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