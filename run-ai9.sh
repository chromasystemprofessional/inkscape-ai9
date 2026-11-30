#!/bin/sh
# Run the local AI9 Inkscape fork with the AI9 profile.
export INKSCAPE_AI9=1
export INKSCAPE_PROFILE_DIR="${INKSCAPE_PROFILE_DIR:-$HOME/.config/inkscape-ai9}"
state="$INKSCAPE_PROFILE_DIR/dialogs-state-ai9.ini"
target="$INKSCAPE_PROFILE_DIR/dialogs-state-ex.ini"
if [ -f "$state" ]; then
    rm -f "$target"
    cp "$state" "$target"
fi
exec "$HOME/.local/opt/inkscape-ai9/bin/inkscape" "$@"
