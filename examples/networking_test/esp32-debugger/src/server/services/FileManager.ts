import fs from 'fs';
import path from 'path';
import { LogEntry, Capture } from '../types';

export class FileManager {
  private capturesDir = path.join(process.cwd(), 'captures');
  private captures: Map<string, Capture> = new Map();

  constructor() {
    this.ensureCapturesDirectory();
    this.loadExistingCaptures();
  }

  private ensureCapturesDirectory() {
    if (!fs.existsSync(this.capturesDir)) {
      fs.mkdirSync(this.capturesDir, { recursive: true });
    }
  }

  private loadExistingCaptures() {
    try {
      const files = fs.readdirSync(this.capturesDir);
      for (const file of files) {
        if (file.endsWith('.json')) {
          const filePath = path.join(this.capturesDir, file);
          const data = JSON.parse(fs.readFileSync(filePath, 'utf8'));
          this.captures.set(data.id, data);
        }
      }
    } catch (error) {
      console.error('Failed to load existing captures:', error);
    }
  }

  createCapture(name: string): string {
    const id = `capture_${Date.now()}_${Math.random().toString(36).substring(7)}`;
    const capture: Capture = {
      id,
      name,
      startTime: new Date(),
      endTime: null,
      status: 'active',
      logCount: 0,
      filePath: path.join(this.capturesDir, `${id}.jsonl`),
      metadataPath: path.join(this.capturesDir, `${id}.json`)
    };

    this.captures.set(id, capture);

    // Create the log file
    fs.writeFileSync(capture.filePath, '');

    // Save metadata
    this.saveCapture(capture);

    return id;
  }

  private pendingWrites: Map<string, { entries: LogEntry[], timeout?: NodeJS.Timeout }> = new Map();
  private metadataUpdateInterval = 5000; // Update metadata every 5 seconds

  appendToCapture(captureId: string, logEntry: LogEntry) {
    const capture = this.captures.get(captureId);
    if (!capture || capture.status !== 'active') return;

    try {
      // Immediate file write for log data
      const logLine = JSON.stringify(logEntry) + '\n';
      fs.appendFileSync(capture.filePath, logLine);

      // Update in-memory count
      capture.logCount++;

      // Batch metadata updates to reduce I/O
      if (!this.pendingWrites.has(captureId)) {
        this.pendingWrites.set(captureId, { entries: [] });

        // Schedule metadata update
        const timeout = setTimeout(() => {
          this.flushMetadata(captureId);
        }, this.metadataUpdateInterval);

        this.pendingWrites.get(captureId)!.timeout = timeout;
      }
    } catch (error) {
      console.error('Failed to append to capture:', error);
      // Continue operation even if single write fails
    }
  }

  private flushMetadata(captureId: string) {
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

  finalizeCapture(captureId: string) {
    const capture = this.captures.get(captureId);
    if (!capture) return;

    // Flush any pending metadata writes
    this.flushMetadata(captureId);

    capture.endTime = new Date();
    capture.status = 'completed';

    this.saveCapture(capture);
    // Update in-memory cache
    this.captures.set(captureId, capture);
  }

  private saveCapture(capture: Capture) {
    try {
      fs.writeFileSync(capture.metadataPath, JSON.stringify(capture, null, 2));
    } catch (error) {
      console.error('Failed to save capture metadata:', error);
    }
  }

  getCaptures(): Capture[] {
    return Array.from(this.captures.values()).sort(
      (a, b) => new Date(b.startTime).getTime() - new Date(a.startTime).getTime()
    );
  }

  getCapture(id: string): Capture | null {
    return this.captures.get(id) || null;
  }

  getCaptureLogEntries(id: string, limit?: number): LogEntry[] {
    const capture = this.captures.get(id);
    if (!capture || !fs.existsSync(capture.filePath)) {
      return [];
    }

    try {
      const content = fs.readFileSync(capture.filePath, 'utf8');
      const lines = content.split('\n').filter(line => line.trim());

      // Apply limit if specified
      const selectedLines = limit ? lines.slice(-limit) : lines;

      return selectedLines.map(line => JSON.parse(line));
    } catch (error) {
      console.error('Failed to read capture logs:', error);
      return [];
    }
  }

  deleteCaptureLog(id: string): boolean {
    const capture = this.captures.get(id);
    if (!capture) return false;

    try {
      if (fs.existsSync(capture.filePath)) {
        fs.unlinkSync(capture.filePath);
      }
      if (fs.existsSync(capture.metadataPath)) {
        fs.unlinkSync(capture.metadataPath);
      }
      this.captures.delete(id);
      return true;
    } catch (error) {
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