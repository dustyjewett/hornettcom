import React, { createContext, useContext, useEffect, useState } from 'react';
import { io, Socket } from 'socket.io-client';

interface Device {
  path: string;
  name: string;
  status: 'connected' | 'disconnected' | 'error';
  lastSeen: Date;
  messagesReceived: number;
  messagesSent: number;
  errors: number;
}

interface LogEntry {
  timestamp: Date;
  device: string;
  line: string;
  level: string;
  tag: string;
  message: string;
}

interface SocketContextType {
  socket: Socket | null;
  devices: Device[];
  recentLogs: LogEntry[];
  isConnected: boolean;
}

const SocketContext = createContext<SocketContextType>({
  socket: null,
  devices: [],
  recentLogs: [],
  isConnected: false,
});

export const useSocket = () => useContext(SocketContext);

export const SocketProvider: React.FC<{ children: React.ReactNode }> = ({ children }) => {
  const [socket, setSocket] = useState<Socket | null>(null);
  const [devices, setDevices] = useState<Device[]>([]);
  const [recentLogs, setRecentLogs] = useState<LogEntry[]>([]);
  const [isConnected, setIsConnected] = useState(false);

  useEffect(() => {
    const newSocket = io('http://localhost:3001');

    newSocket.on('connect', () => {
      setIsConnected(true);
      console.log('📡 Connected to ESP32 Debugger Server');
    });

    newSocket.on('disconnect', () => {
      setIsConnected(false);
      console.log('🔌 Disconnected from server');
    });

    newSocket.on('devices', (deviceList: Device[]) => {
      setDevices(deviceList);
    });

    newSocket.on('device-update', (update: Partial<Device> & { path: string }) => {
      setDevices(prev => prev.map(device =>
        device.path === update.path ? { ...device, ...update } : device
      ));
    });

    newSocket.on('log-entry', (logEntry: LogEntry) => {
      setRecentLogs(prev => [...prev.slice(-999), logEntry]); // Keep last 1000 logs
    });

    setSocket(newSocket);

    return () => {
      newSocket.close();
    };
  }, []);

  return (
    <SocketContext.Provider value={{ socket, devices, recentLogs, isConnected }}>
      {children}
    </SocketContext.Provider>
  );
};