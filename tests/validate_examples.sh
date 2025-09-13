#!/bin/bash

# Script to validate example code structure and dependencies
echo "=== Hornettcom Example Validation ==="
echo

# Check basic_intercom example
echo "Checking basic_intercom example..."
if [ -f "examples/basic_intercom/main.c" ]; then
    echo "✅ basic_intercom main.c found"
    
    # Check for required includes
    if grep -q "#include.*esp_mesh.h" examples/basic_intercom/main.c; then
        echo "✅ ESP-MESH includes found"
    else
        echo "❌ ESP-MESH includes missing"
    fi
    
    # Check for Hornettcom module includes
    if grep -q "#include.*sip_signaling.h" examples/basic_intercom/main.c; then
        echo "✅ Hornettcom SIP signaling included"
    else
        echo "❌ SIP signaling include missing"
    fi
    
    # Check CMakeLists.txt
    if [ -f "examples/basic_intercom/CMakeLists.txt" ]; then
        echo "✅ CMakeLists.txt found"
    else
        echo "❌ CMakeLists.txt missing"
    fi
    
    # Count key functions
    functions=$(grep -c "static void.*task\|void app_main" examples/basic_intercom/main.c)
    echo "📊 Task functions found: $functions"
    
else
    echo "❌ basic_intercom main.c not found"
fi

echo

# Check mesh_network example
echo "Checking mesh_network example..."
if [ -f "examples/mesh_network/main.c" ]; then
    echo "✅ mesh_network main.c found"
    
    # Check for mesh discovery integration
    if grep -q "hornett_mesh_discovery" examples/mesh_network/main.c; then
        echo "✅ Mesh discovery integration found"
    else
        echo "❌ Mesh discovery integration missing"
    fi
    
    # Check message handling
    if grep -q "handle_received_message" examples/mesh_network/main.c; then
        echo "✅ Message handling implemented"
    else
        echo "❌ Message handling missing"
    fi
    
    # Check for test message types
    message_types=$(grep -c "MSG_TYPE_" examples/mesh_network/main.c)
    echo "📊 Message types defined: $message_types"
    
else
    echo "❌ mesh_network main.c not found"
fi

echo

# Check source files referenced by examples
echo "Validating source dependencies..."
missing_deps=0

# Check headers referenced in examples
headers=(
    "src/network/sip_signaling.h"
    "src/network/rtp_protocol.h"
    "src/audio/codecs.h"
    "src/network/mesh_discovery.h"
)

for header in "${headers[@]}"; do
    if [ -f "$header" ]; then
        echo "✅ $header found"
    else
        echo "❌ $header missing"
        missing_deps=$((missing_deps + 1))
    fi
done

# Check implementation files
impls=(
    "src/network/mesh_discovery.c"
)

for impl in "${impls[@]}"; do
    if [ -f "$impl" ]; then
        echo "✅ $impl found"
    else
        echo "❌ $impl missing"
        missing_deps=$((missing_deps + 1))
    fi
done

echo
echo "=== Summary ==="
if [ $missing_deps -eq 0 ]; then
    echo "✅ All dependencies satisfied"
    echo "✅ Examples should compile with ESP-IDF environment"
else
    echo "❌ $missing_deps missing dependencies found"
    echo "⚠️  Examples may have compilation issues"
fi

echo "💡 To build examples:"
echo "   cd examples/basic_intercom && idf.py build"
echo "   cd examples/mesh_network && idf.py build"
echo

echo "Example validation complete!"