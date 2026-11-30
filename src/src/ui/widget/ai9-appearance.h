// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief AI9-style Appearance controls: fill/stroke, width and opacity.
 */
#ifndef INKSCAPE_UI_WIDGET_AI9_APPEARANCE_H
#define INKSCAPE_UI_WIDGET_AI9_APPEARANCE_H

#include <gtkmm/box.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/spinbutton.h>
#include <sigc++/connection.h>

class SPDesktop;

namespace Inkscape::UI::Widget {

class Ai9AppearancePanel final : public Gtk::Box {
public:
    Ai9AppearancePanel();
    ~Ai9AppearancePanel() override;

    void setDesktop(SPDesktop *desktop);
    void update();

private:
    SPDesktop *_desktop = nullptr;
    sigc::connection _selection_changed, _selection_modified;
    bool _updating = false;
    bool _stroke_target = false;
    double _fill[3] = { 1.0, 1.0, 1.0 };
    double _stroke[3] = { 0.0, 0.0, 0.0 };

    Gtk::DrawingArea _swatches;
    Gtk::SpinButton *_width = nullptr;
    Gtk::SpinButton *_opacity = nullptr;

    void build();
    void draw_swatches(const Cairo::RefPtr<Cairo::Context> &cr);
    bool click_swatches(GdkEventButton *event);
    void read_style();
    void set_width();
    void set_opacity();
};

} // namespace Inkscape::UI::Widget

#endif
