// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief AI9-style compact colour controls: fill/stroke swatches and CMYK sliders.
 */
#ifndef INKSCAPE_UI_WIDGET_AI9_COLOR_H
#define INKSCAPE_UI_WIDGET_AI9_COLOR_H

#include <gtkmm/box.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/scale.h>
#include <gtkmm/spinbutton.h>
#include <sigc++/connection.h>

class SPDesktop;

namespace Inkscape::UI::Widget {

class Ai9ColorPanel final : public Gtk::Box {
public:
    Ai9ColorPanel();
    ~Ai9ColorPanel() override;

    void setDesktop(SPDesktop *desktop);
    void update();

private:
    struct Channel {
        Gtk::Scale *scale = nullptr;
        Gtk::SpinButton *spin = nullptr;
        sigc::connection scale_conn, spin_conn;
    };

    SPDesktop *_desktop = nullptr;
    sigc::connection _selection_changed, _selection_modified;
    bool _updating = false;
    bool _stroke_target = false;
    double _fill[3] = { 1.0, 1.0, 1.0 };
    double _stroke[3] = { 1.0, 1.0, 1.0 };

    Gtk::DrawingArea _swatches;
    Channel _c, _m, _y, _k;

    void build();
    void apply();
    void draw_swatches(const Cairo::RefPtr<Cairo::Context> &cr);
    bool click_swatches(GdkEventButton *event);
    void set_values_from(double const rgb[3]);
    void set_target(bool stroke);
    void read_style();
};

} // namespace Inkscape::UI::Widget

#endif
