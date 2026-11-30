#!/bin/sh
# Install the AI9 Inkscape fork under ~/.local/opt/inkscape-ai9.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
cmake --install "$here/build"
