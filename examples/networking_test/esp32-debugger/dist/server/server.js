"use strict";
var __importDefault = (this && this.__importDefault) || function (mod) {
    return (mod && mod.__esModule) ? mod : { "default": mod };
};
Object.defineProperty(exports, "__esModule", { value: true });
const express_1 = __importDefault(require("express"));
const http_1 = require("http");
const socket_io_1 = require("socket.io");
const cors_1 = __importDefault(require("cors"));
const path_1 = __importDefault(require("path"));
const DeviceManager_1 = require("./services/DeviceManager");
const LogAnalyzer_1 = require("./services/LogAnalyzer");
const FileManager_1 = require("./services/FileManager");
const app = (0, express_1.default)();
const server = (0, http_1.createServer)(app);
const io = new socket_io_1.Server(server, {
    cors: {
        origin: "http://localhost:5173", // Vite default port
        methods: ["GET", "POST"]
    }
});
const PORT = process.env.PORT || 3001;
// Services
const deviceManager = new DeviceManager_1.DeviceManager(io);
const logAnalyzer = new LogAnalyzer_1.LogAnalyzer();
const fileManager = new FileManager_1.FileManager();
// Middleware
app.use((0, cors_1.default)());
app.use(express_1.default.json());
app.use(express_1.default.static(path_1.default.join(__dirname, '../client/dist')));
// Routes
app.get('/api/devices', (req, res) => {
    res.json(deviceManager.getDevices());
});
app.get('/api/monitoring/status', (req, res) => {
    res.json({
        isMonitoring: deviceManager.getMonitoringStatus()
    });
});
app.post('/api/monitoring/start', (req, res) => {
    deviceManager.startMonitoring();
    res.json({
        success: true,
        isMonitoring: deviceManager.getMonitoringStatus()
    });
});
app.post('/api/monitoring/stop', (req, res) => {
    deviceManager.stopMonitoring();
    res.json({
        success: true,
        isMonitoring: deviceManager.getMonitoringStatus()
    });
});
app.get('/api/captures', (req, res) => {
    fileManager.refreshCaptures();
    res.json(fileManager.getCaptures());
});
app.get('/api/captures/:id', (req, res) => {
    const capture = fileManager.getCapture(req.params.id);
    if (!capture) {
        return res.status(404).json({ error: 'Capture not found' });
    }
    res.json(capture);
});
app.get('/api/captures/:id/analysis', async (req, res) => {
    try {
        console.log(`📊 Starting analysis for capture ${req.params.id}`);
        const startTime = Date.now();
        const analysis = await logAnalyzer.analyzeCapture(req.params.id);
        const duration = Date.now() - startTime;
        console.log(`✅ Analysis completed for ${req.params.id} in ${duration}ms`);
        res.json(analysis);
    }
    catch (error) {
        console.error(`❌ Analysis failed for ${req.params.id}:`, error);
        console.error('Error stack:', error instanceof Error ? error.stack : 'No stack trace');
        res.status(500).json({
            error: 'Analysis failed',
            details: error instanceof Error ? error.message : 'Unknown error',
            captureId: req.params.id
        });
    }
});
app.post('/api/captures/start', async (req, res) => {
    try {
        const { name, duration } = req.body;
        const captureId = await deviceManager.startCapture(name, duration);
        res.json({ captureId });
    }
    catch (error) {
        console.error('Failed to start capture:', error);
        res.status(500).json({
            error: 'Failed to start capture',
            details: error instanceof Error ? error.message : 'Unknown error'
        });
    }
});
app.post('/api/captures/:id/stop', (req, res) => {
    deviceManager.stopCapture(req.params.id);
    res.json({ success: true });
});
app.post('/api/devices/reset', async (req, res) => {
    try {
        console.log('🔄 Manual device reset requested via API');
        const resetResults = await deviceManager.resetDevices();
        const successCount = resetResults.filter(r => r.success).length;
        const failCount = resetResults.filter(r => !r.success && !r.skipped).length;
        const skipCount = resetResults.filter(r => r.skipped).length;
        res.json({
            success: true,
            message: `Reset completed: ${successCount} successful, ${failCount} failed, ${skipCount} skipped`,
            summary: {
                total: resetResults.length,
                successful: successCount,
                failed: failCount,
                skipped: skipCount
            },
            results: resetResults
        });
    }
    catch (error) {
        console.error('Device reset failed:', error);
        res.status(500).json({
            success: false,
            error: 'Device reset operation failed',
            details: error instanceof Error ? error.message : 'Unknown error'
        });
    }
});
app.get('/api/captures/:id/logs', (req, res) => {
    const { page = '0', limit = '100' } = req.query;
    const pageNum = parseInt(page);
    const limitNum = parseInt(limit);
    try {
        const logs = fileManager.getCaptureLogEntries(req.params.id);
        const startIndex = pageNum * limitNum;
        const endIndex = startIndex + limitNum;
        const paginatedLogs = logs.slice(startIndex, endIndex);
        res.json({
            logs: paginatedLogs,
            pagination: {
                page: pageNum,
                limit: limitNum,
                total: logs.length,
                hasMore: endIndex < logs.length
            }
        });
    }
    catch (error) {
        res.status(500).json({ error: 'Failed to fetch logs' });
    }
});
app.get('/api/captures/:id/download', (req, res) => {
    const capture = fileManager.getCapture(req.params.id);
    if (!capture) {
        return res.status(404).json({ error: 'Capture not found' });
    }
    try {
        res.download(capture.filePath, `capture-${req.params.id}-logs.jsonl`);
    }
    catch (error) {
        res.status(500).json({ error: 'Failed to download logs' });
    }
});
// WebSocket connections
io.on('connection', (socket) => {
    console.log(`Client connected: ${socket.id}`);
    // Send initial device status
    socket.emit('devices', deviceManager.getDevices());
    socket.on('disconnect', () => {
        console.log(`Client disconnected: ${socket.id}`);
    });
});
// Start device monitoring
deviceManager.initialize();
server.listen(PORT, () => {
    console.log(`🔧 ESP32 Debugger Server running on port ${PORT}`);
    console.log(`📊 Dashboard: http://localhost:${PORT}`);
});
// Graceful shutdown handling
const gracefulShutdown = (signal) => {
    console.log(`\n📴 Received ${signal}. Shutting down gracefully...`);
    // Cleanup devices and captures
    deviceManager.cleanup();
    // Cleanup file operations
    fileManager.cleanup();
    // Close server
    server.close(() => {
        console.log('🔒 Server closed successfully');
        process.exit(0);
    });
    // Force exit if graceful shutdown takes too long
    setTimeout(() => {
        console.log('⚠️ Forceful shutdown after 10 seconds');
        process.exit(1);
    }, 10000);
};
process.on('SIGTERM', () => gracefulShutdown('SIGTERM'));
process.on('SIGINT', () => gracefulShutdown('SIGINT'));
// Handle uncaught errors to prevent crashes
process.on('uncaughtException', (error) => {
    console.error('💥 Uncaught Exception:', error);
    // Don't exit immediately, log and continue
});
process.on('unhandledRejection', (reason, promise) => {
    console.error('🚨 Unhandled Rejection at:', promise, 'reason:', reason);
    // Don't exit immediately, log and continue
});
//# sourceMappingURL=server.js.map