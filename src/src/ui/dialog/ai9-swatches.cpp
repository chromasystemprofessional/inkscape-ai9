// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief AI9-style compact swatch grid.
 */
#include "ai9-swatches.h"

#include <array>
#include <cmath>
#include <string>

#include <gtkmm/drawingarea.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>

#include "desktop.h"
#include "desktop-style.h"
#include "style.h"
#include "xml/repr.h"

namespace Inkscape::UI::Dialog {

namespace {
struct Swatch { double r, g, b; bool none; };
constexpr int COLS = 8;
constexpr Swatch swatches[] = {
    {0.00,0.00,0.00,false}, {0.20,0.20,0.20,false}, {0.40,0.40,0.40,false}, {0.60,0.60,0.60,false},
    {0.80,0.80,0.80,false}, {1.00,1.00,1.00,false}, {0.00,0.00,0.00,true},  {0.75,0.00,0.00,false},
    {1.00,0.00,0.00,false}, {1.00,0.50,0.00,false}, {1.00,1.00,0.00,false}, {0.50,1.00,0.00,false},
    {0.00,0.70,0.00,false}, {0.00,1.00,1.00,false}, {0.00,0.50,1.00,false}, {0.00,0.00,1.00,false},
    {0.50,0.00,1.00,false}, {1.00,0.00,1.00,false}, {1.00,0.75,0.75,false}, {1.00,0.85,0.65,false},
    {1.00,1.00,0.70,false}, {0.75,1.00,0.70,false}, {0.70,1.00,1.00,false}, {0.70,0.85,1.00,false},
    {0.85,0.75,1.00,false}, {1.00,0.75,1.00,false}, {0.55,0.25,0.10,false}, {0.80,0.40,0.20,false},
    {0.90,0.70,0.20,false}, {0.30,0.50,0.20,false}, {0.20,0.40,0.50,false}, {0.30,0.20,0.50,false},
};
}

Ai9SwatchesPanel::Ai9SwatchesPanel()
    : DialogBase("/dialogs/swatches", "Swatches")
{
    set_name("Ai9SwatchesPanel");
    get_style_context()->add_class("ai9-swatches");
    set_spacing(2);

    auto *grid = Gtk::make_managed<Gtk::Grid>();
    grid->set_column_spacing(1);
    grid->set_row_spacing(1);
    grid->set_halign(Gtk::ALIGN_START);

    int i = 0;
    for (auto const &s : swatches) {
        auto *cell = Gtk::make_managed<Gtk::DrawingArea>();
        cell->set_size_request(22, 22);
        cell->set_tooltip_text(s.none ? "None" : "Click: fill, right-click: stroke");
        double r = s.r, g = s.g, b = s.b;
        bool none = s.none;
        cell->signal_draw().connect([=](const Cairo::RefPtr<Cairo::Context> &cr) {
            cr->save();
            cr->set_source_rgb(0.87, 0.87, 0.87);
            cr->paint();
            cr->rectangle(1.5, 1.5, 19.0, 19.0);
            if (none) {
                cr->set_source_rgb(1.0, 1.0, 1.0);
            } else {
                cr->set_source_rgb(r, g, b);
            }
            cr->fill_preserve();
            cr->set_source_rgb(0.0, 0.0, 0.0);
            cr->set_line_width(1.0);
            cr->stroke();
            if (none) {
                cr->move_to(3.0, 19.0);
                cr->line_to(19.0, 3.0);
                cr->set_source_rgb(0.75, 0.0, 0.0);
                cr->set_line_width(2.0);
                cr->stroke();
            }
            cr->restore();
            return true;
        });
        cell->add_events(Gdk::BUTTON_PRESS_MASK);
        cell->signal_button_press_event().connect([=](GdkEventButton *event) {
            apply(r, g, b, none, event->button == 3);
            return true;
        });
        grid->attach(*cell, i % COLS, i / COLS, 1, 1);
        i++;
    }

    auto *hint = Gtk::make_managed<Gtk::Label>("Click fill · Right-click stroke");
    hint->set_halign(Gtk::ALIGN_START);
    hint->get_style_context()->add_class("dim-label");

    pack_start(*grid, false, false);
    pack_start(*hint, false, false);
    show_all_children();
}

void Ai9SwatchesPanel::desktopReplaced() {
    _desktop = getDesktop();
}

void Ai9SwatchesPanel::apply(double r, double g, double b, bool none, bool stroke) {
    if (!_desktop) return;
    SPCSSAttr *css = sp_repr_css_attr_new();
    if (none) {
        sp_repr_css_set_property(css, stroke ? "stroke" : "fill", "none");
    } else {
        SPColor color;
        color.set(static_cast<float>(r), static_cast<float>(g), static_cast<float>(b));
        sp_repr_css_set_property(css, stroke ? "stroke" : "fill", color.toString().c_str());
    }
    sp_desktop_set_style(_desktop, css);
    sp_repr_css_attr_unref(css);
}

} // namespace Inkscape::UI::Dialog
