import { Server } from 'socket.io';
import { DeviceStatus } from '../types';
interface ResetResult {
    device: string;
    success: boolean;
    error?: string;
    skipped?: boolean;
    reason?: string;
}
export declare class DeviceManager {
    private io;
    private devices;
    private fileManager;
    private activeCaptures;
    private isMonitoring;
    private scanInterval;
    constructor(io: Server);
    initialize(): Promise<void>;
    startMonitoring(): void;
    stopMonitoring(): void;
    getMonitoringStatus(): boolean;
    private scanDevices;
    private connectDevice;
    private handleLogLine;
    private extractLogLevel;
    private extractTag;
    private extractMessage;
    private getDeviceName;
    private storeToActiveCaptures;
    startCapture(name: string, durationMinutes?: number): Promise<string>;
    stopCapture(captureId: string): void;
    getDevices(): {
        path: string;
        name: string;
        status: DeviceStatus;
        lastSeen: Date;
        messagesReceived: number;
        messagesSent: number;
        errors: number;
    }[];
    getActiveCaptures(): string[];
    resetAllDevices(): Promise<ResetResult[]>;
    private resetSingleDevice;
    private setControlLines;
    private delay;
    resetDevices(): Promise<ResetResult[]>;
    cleanup(): void;
}
export {};
//# sourceMappingURL=DeviceManager.d.ts.map