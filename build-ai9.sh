#!/bin/sh
# Build the Illustrator 9-style Inkscape fork.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
cmake -S "$here/src" -B "$here/build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$HOME/.local/opt/inkscape-ai9"
ninja -C "$here/build"
