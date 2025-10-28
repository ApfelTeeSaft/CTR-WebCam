#!/bin/bash
# Run the 3DS Webcam Bridge PC server (Linux)

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
VENV_DIR="$SCRIPT_DIR/../.venv"

# Activate virtual environment if it exists
if [ -d "$VENV_DIR" ]; then
    source "$VENV_DIR/bin/activate"
else
    echo "Warning: Virtual environment not found at $VENV_DIR"
    echo "Run ../scripts/pc-install.sh first to set up dependencies"
fi

# Run server with provided arguments or defaults
python3 "$SCRIPT_DIR/server.py" "$@"
