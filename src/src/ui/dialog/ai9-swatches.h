// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief AI9-style compact swatch grid.
 */
#ifndef INKSCAPE_UI_DIALOG_AI9_SWATCHES_H
#define INKSCAPE_UI_DIALOG_AI9_SWATCHES_H

#include "ui/dialog/dialog-base.h"

namespace Inkscape::UI::Dialog {

class Ai9SwatchesPanel final : public DialogBase {
public:
    Ai9SwatchesPanel();
    ~Ai9SwatchesPanel() override = default;

    void desktopReplaced() override;

private:
    SPDesktop *_desktop = nullptr;
    void apply(double r, double g, double b, bool none, bool stroke);
};

} // namespace Inkscape::UI::Dialog

#endif
