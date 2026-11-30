# Inkscape AI9

A local fork of Inkscape 1.4 for the ZacOS 9 "Illustrator 9" workspace.

## Current patches

- `src/ui/widget/desktop-widget.cpp`
  - the tool palette lives in its own floating window
  - the docked tool strip stays hidden
  - the floating palette follows the toolbox visibility preference
- `src/ui/toolbar/tool-toolbar.cpp/.h`
  - the floating tool palette can use a fixed two-column grid
- `share/ui/menus.ui`
  - Type, Filter and Effect menu names
  - a Select menu
  - a Window menu for the AI9-style panels

## Build

Requires Debian's Inkscape build dependencies:

```sh
sudo apt-get build-dep -y inkscape
./build-ai9.sh
```

The built program is under `build/bin/inkscape`. Install it for your user
with `./install-ai9.sh` (under `~/.local/opt/inkscape-ai9`), or use the
`zacos9-illustrator9` package from the [release](https://github.com/chromasystemprofessional/inkscape-ai9/releases/latest),
which installs it under `/usr/lib/zacos9/illustrator9` with an
`illustrator9` launcher and an Applications entry.

## Assets

The AI9 icons, cursors, palettes and templates belong to the user's own
Illustrator installation. They stay in the Inkscape profile and are not part
of this source tree or any package.
