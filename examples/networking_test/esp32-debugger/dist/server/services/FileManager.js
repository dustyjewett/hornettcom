"use strict";
var __importDefault = (this && this.__importDefault) || function (mod) {
    return (mod && mod.__esModule) ? mod : { "default": mod };
};
Object.defineProperty(exports, "__esModule", { value: true });
exports.FileManager = void 0;
const fs_1 = __importDefault(require("fs"));
const path_1 = __importDefault(require("path"));
class FileManager {
    constructor() {
        this.capturesDir = path_1.default.join(process.cwd(), 'captures');
        this.captures = new Map();
        this.pendingWrites = new Map();
        this.metadataUpdateInterval = 5000; // Update metadata every 5 seconds
        this.ensureCapturesDirectory();
        this.loadExistingCaptures();
    }
    ensureCapturesDirectory() {
        if (!fs_1.default.existsSync(this.capturesDir)) {
            fs_1.default.mkdirSync(this.capturesDir, { recursive: true });
        }
    }
    loadExistingCaptures() {
        try {
            const files = fs_1.default.readdirSync(this.capturesDir);
            for (const file of files) {
                if (file.endsWith('.json')) {
                    const filePath = path_1.default.join(this.capturesDir, file);
                    const data = JSON.parse(fs_1.default.readFileSync(filePath, 'utf8'));
                    this.captures.set(data.id, data);
                }
            }
        }
        catch (error) {
            console.error('Failed to load existing captures:', error);
        }
    }
    createCapture(name) {
        const id = `capture_${Date.now()}_${Math.random().toString(36).substring(7)}`;
        const capture = {
            id,
            name,
            startTime: new Date(),
            endTime: null,
            status: 'active',
            logCount: 0,
            filePath: path_1.default.join(this.capturesDir, `${id}.jsonl`),
            metadataPath: path_1.default.join(this.capturesDir, `${id}.json`)
        };
        this.captures.set(id, capture);
        // Create the log file
        fs_1.default.writeFileSync(capture.filePath, '');
        // Save metadata
        this.saveCapture(capture);
        return id;
    }
    appendToCapture(captureId, logEntry) {
        const capture = this.captures.get(captureId);
        if (!capture || capture.status !== 'active')
            return;
        try {
            // Immediate file write for log data
            const logLine = JSON.stringify(logEntry) + '\n';
            fs_1.default.appendFileSync(capture.filePath, logLine);
            // Update in-memory count
            capture.logCount++;
            // Batch metadata updates to reduce I/O
            if (!this.pendingWrites.has(captureId)) {
                this.pendingWrites.set(captureId, { entries: [] });
                // Schedule metadata update
                const timeout = setTimeout(() => {
                    this.flushMetadata(captureId);
                }, this.metadataUpdateInterval);
                this.pendingWrites.get(captureId).timeout = timeout;
            }
        }
        catch (error) {
            console.error('Failed to append to capture:', error);
            // Continue operation even if single write fails
        }
    }
    flushMetadata(captureId) {
        const pendingWrite = this.pendingWrites.get(captureId);
        if (pendingWrite) {
            if (pendingWrite.timeout) {
                clearTimeout(pendingWrite.timeout);
            }
            this.pendingWrites.delete(captureId);
        }
        const capture = this.captures.get(captureId);
        if (capture) {
            this.saveCapture(capture);
        }
    }
    finalizeCapture(captureId) {
        const capture = this.captures.get(captureId);
        if (!capture)
            return;
        // Flush any pending metadata writes
        this.flushMetadata(captureId);
        capture.endTime = new Date();
        capture.status = 'completed';
        this.saveCapture(capture);
        // Update in-memory cache
        this.captures.set(captureId, capture);
    }
    saveCapture(capture) {
        try {
            fs_1.default.writeFileSync(capture.metadataPath, JSON.stringify(capture, null, 2));
        }
        catch (error) {
            console.error('Failed to save capture metadata:', error);
        }
    }
    getCaptures() {
        return Array.from(this.captures.values()).sort((a, b) => new Date(b.startTime).getTime() - new Date(a.startTime).getTime());
    }
    getCapture(id) {
        return this.captures.get(id) || null;
    }
    getCaptureLogEntries(id, limit) {
        const capture = this.captures.get(id);
        if (!capture || !fs_1.default.existsSync(capture.filePath)) {
            return [];
        }
        try {
            const content = fs_1.default.readFileSync(capture.filePath, 'utf8');
            const lines = content.split('\n').filter(line => line.trim());
            // Apply limit if specified
            const selectedLines = limit ? lines.slice(-limit) : lines;
            return selectedLines.map(line => JSON.parse(line));
        }
        catch (error) {
            console.error('Failed to read capture logs:', error);
            return [];
        }
    }
    deleteCaptureLog(id) {
        const capture = this.captures.get(id);
        if (!capture)
            return false;
        try {
            if (fs_1.default.existsSync(capture.filePath)) {
                fs_1.default.unlinkSync(capture.filePath);
            }
            if (fs_1.default.existsSync(capture.metadataPath)) {
                fs_1.default.unlinkSync(capture.metadataPath);
            }
            this.captures.delete(id);
            return true;
        }
        catch (error) {
            console.error('Failed to delete capture:', error);
            return false;
        }
    }
    refreshCaptures() {
        this.loadExistingCaptures();
    }
    // Cleanup method for graceful shutdown
    cleanup() {
        // Flush all pending metadata writes
        for (const captureId of this.pendingWrites.keys()) {
            this.flushMetadata(captureId);
        }
    }
}
exports.FileManager = FileManager;
//# sourceMappingURL=FileManager.js.map