import { LogEntry, Capture } from '../types';
export declare class FileManager {
    private capturesDir;
    private captures;
    constructor();
    private ensureCapturesDirectory;
    private loadExistingCaptures;
    createCapture(name: string): string;
    private pendingWrites;
    private metadataUpdateInterval;
    appendToCapture(captureId: string, logEntry: LogEntry): void;
    private flushMetadata;
    finalizeCapture(captureId: string): void;
    private saveCapture;
    getCaptures(): Capture[];
    getCapture(id: string): Capture | null;
    getCaptureLogEntries(id: string, limit?: number): LogEntry[];
    deleteCaptureLog(id: string): boolean;
    refreshCaptures(): void;
    cleanup(): void;
}
//# sourceMappingURL=FileManager.d.ts.map