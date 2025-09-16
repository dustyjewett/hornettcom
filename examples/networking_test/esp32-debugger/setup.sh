#!/bin/bash
# ESP32 Debugger Setup Script

echo "🔧 Setting up ESP32 Debugger Tool..."
echo "=================================="

# Install backend dependencies
echo "📦 Installing backend dependencies..."
npm install

# Install frontend dependencies
echo "📦 Installing frontend dependencies..."
cd client
npm install

# Create necessary directories
echo "📁 Creating directories..."
cd ..
mkdir -p captures
mkdir -p logs

echo "✅ Setup complete!"
echo ""
echo "🚀 To start the application:"
echo "   npm run dev"
echo ""
echo "📊 Dashboard will be available at: http://localhost:5173"
echo "🔌 Backend API at: http://localhost:3001"