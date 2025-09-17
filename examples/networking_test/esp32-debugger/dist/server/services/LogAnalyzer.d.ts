import { AnalysisResult } from '../types';
export declare class LogAnalyzer {
    private fileManager;
    analyzeCapture(captureId: string): Promise<AnalysisResult>;
    private calculateTimespan;
    private analyzeDevices;
    private detectIssues;
    private analyzeNetworkStatus;
    private analyzeMeshHealth;
    private analyzeLatency;
    private generateSummary;
    private detectCommunicationStagnation;
    private detectLatencyIssues;
    private detectProcessingLatencyIssues;
    private extractErrorEntries;
}
//# sourceMappingURL=LogAnalyzer.d.ts.map