// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief AI9-style compact colour controls: fill/stroke swatches and CMYK sliders.
 */
#include "ai9-color.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <gtkmm/grid.h>
#include <gtkmm/label.h>

#include "desktop.h"
#include "desktop-style.h"
#include "selection.h"
#include "style.h"
#include "xml/repr.h"

namespace Inkscape::UI::Widget {

namespace {

void rgb_to_cmyk(double const rgb[3], double cmyk[4]) {
    double c = 1.0 - rgb[0], m = 1.0 - rgb[1], y = 1.0 - rgb[2];
    double k = std::min({ c, m, y });
    if (k >= 1.0) {
        cmyk[0] = cmyk[1] = cmyk[2] = 0.0;
        cmyk[3] = 1.0;
        return;
    }
    double d = 1.0 - k;
    cmyk[0] = (c - k) / d;
    cmyk[1] = (m - k) / d;
    cmyk[2] = (y - k) / d;
    cmyk[3] = k;
}

void cmyk_to_rgb(double const cmyk[4], double rgb[3]) {
    double k = 1.0 - cmyk[3];
    rgb[0] = (1.0 - cmyk[0]) * k;
    rgb[1] = (1.0 - cmyk[1]) * k;
    rgb[2] = (1.0 - cmyk[2]) * k;
}

} // namespace

Ai9ColorPanel::Ai9ColorPanel()
    : Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2)
{
    set_name("Ai9ColorPanel");
    get_style_context()->add_class("ai9-color");
    build();
}

Ai9ColorPanel::~Ai9ColorPanel() {
    setDesktop(nullptr);
}

void Ai9ColorPanel::build() {
    _swatches.set_size_request(56, 52);
    _swatches.add_events(Gdk::BUTTON_PRESS_MASK);
    _swatches.signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context> &cr) {
        draw_swatches(cr);
        return true;
    });
    _swatches.signal_button_press_event().connect(
        sigc::mem_fun(*this, &Ai9ColorPanel::click_swatches));
    _swatches.set_halign(Gtk::ALIGN_START);
    _swatches.set_valign(Gtk::ALIGN_START);

    auto *grid = Gtk::make_managed<Gtk::Grid>();
    grid->set_column_spacing(4);
    grid->set_row_spacing(1);

    static const char *names[4] = { "C", "M", "Y", "K" };
    Channel *channels[4] = { &_c, &_m, &_y, &_k };
    for (int i = 0; i < 4; i++) {
        auto *label = Gtk::make_managed<Gtk::Label>(names[i]);
        label->set_halign(Gtk::ALIGN_START);
        label->set_valign(Gtk::ALIGN_CENTER);
        label->set_size_request(10, -1);
        grid->attach(*label, 0, i, 1, 1);

        auto adj = Gtk::Adjustment::create(0.0, 0.0, 100.0, 1.0, 10.0, 0.0);
        auto *scale = Gtk::make_managed<Gtk::Scale>(adj, Gtk::ORIENTATION_HORIZONTAL);
        scale->set_draw_value(false);
        scale->set_hexpand(true);
        scale->set_size_request(-1, 12);
        scale->get_style_context()->add_class(i == 0 ? "c" : i == 1 ? "m" : i == 2 ? "y" : "k");
        grid->attach(*scale, 1, i, 1, 1);

        auto *spin = Gtk::make_managed<Gtk::SpinButton>(adj, 1.0, 0);
        spin->set_width_chars(3);
        spin->set_max_width_chars(4);
        spin->set_numeric(true);
        grid->attach(*spin, 2, i, 1, 1);

        channels[i]->scale = scale;
        channels[i]->spin = spin;
        channels[i]->scale_conn = scale->signal_value_changed().connect([this] { apply(); });
        channels[i]->spin_conn = spin->signal_value_changed().connect([this] { apply(); });
    }

    auto *top = Gtk::make_managed<Gtk::Box>(Gtk::ORIENTATION_HORIZONTAL, 4);
    top->pack_start(_swatches, false, false);
    top->pack_start(*grid, true, true);

    pack_start(*top, true, true);
    show_all_children();
}

void Ai9ColorPanel::setDesktop(SPDesktop *desktop) {
    if (_desktop == desktop) return;
    _selection_changed.disconnect();
    _selection_modified.disconnect();
    _desktop = desktop;
    if (_desktop) {
        if (auto selection = _desktop->getSelection()) {
            _selection_changed = selection->connectChanged([this](Inkscape::Selection *) { update(); });
            _selection_modified = selection->connectModified([this](Inkscape::Selection *, unsigned) { update(); });
        }
    }
    update();
}

void Ai9ColorPanel::read_style() {
    double *target = _stroke_target ? _stroke : _fill;
    if (!_desktop) return;
    SPStyle query(_desktop->getDocument());
    int prop = _stroke_target ? QUERY_STYLE_PROPERTY_STROKE : QUERY_STYLE_PROPERTY_FILL;
    int result = sp_desktop_query_style(_desktop, &query, prop);
    if (result == QUERY_STYLE_NOTHING) return;
    auto &paint = _stroke_target ? static_cast<SPIPaint &>(query.stroke)
                                 : static_cast<SPIPaint &>(query.fill);
    if (paint.set && paint.isColor()) {
        float rgb[3] = { 0, 0, 0 };
        paint.value.color.get_rgb_floatv(rgb);
        target[0] = rgb[0]; target[1] = rgb[1]; target[2] = rgb[2];
    }
}

void Ai9ColorPanel::update() {
    if (_updating) return;
    read_style();
    set_values_from(_stroke_target ? _stroke : _fill);
    _swatches.queue_draw();
}

void Ai9ColorPanel::set_values_from(double const rgb[3]) {
    _updating = true;
    double cmyk[4];
    rgb_to_cmyk(rgb, cmyk);
    Channel *channels[4] = { &_c, &_m, &_y, &_k };
    for (int i = 0; i < 4; i++) {
        double v = std::round(cmyk[i] * 100.0);
        channels[i]->scale->get_adjustment()->set_value(v);
        channels[i]->spin->set_value(v);
    }
    _updating = false;
}

void Ai9ColorPanel::apply() {
    if (_updating) return;
    double cmyk[4] = {
        _c.scale->get_value() / 100.0,
        _m.scale->get_value() / 100.0,
        _y.scale->get_value() / 100.0,
        _k.scale->get_value() / 100.0,
    };
    double rgb[3];
    cmyk_to_rgb(cmyk, rgb);
    double *target = _stroke_target ? _stroke : _fill;
    target[0] = rgb[0]; target[1] = rgb[1]; target[2] = rgb[2];
    _swatches.queue_draw();

    if (_desktop) {
        SPColor color;
        color.set(static_cast<float>(rgb[0]), static_cast<float>(rgb[1]), static_cast<float>(rgb[2]));
        SPCSSAttr *css = sp_repr_css_attr_new();
        sp_repr_css_set_property(css, _stroke_target ? "stroke" : "fill", color.toString().c_str());
        sp_desktop_set_style(_desktop, css);
        sp_repr_css_attr_unref(css);
    }
}

void Ai9ColorPanel::set_target(bool stroke) {
    _stroke_target = stroke;
    read_style();
    set_values_from(_stroke_target ? _stroke : _fill);
    _swatches.queue_draw();
}

void Ai9ColorPanel::draw_swatches(const Cairo::RefPtr<Cairo::Context> &cr) {
    cr->save();
    cr->set_source_rgb(0.87, 0.87, 0.87);
    cr->paint();

    cr->rectangle(2.5, 2.5, 30.0, 30.0);
    cr->set_source_rgb(_fill[0], _fill[1], _fill[2]);
    cr->fill_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->set_line_width(1.0);
    cr->stroke();

    cr->rectangle(17.5, 17.5, 28.0, 28.0);
    cr->set_source_rgb(_stroke[0], _stroke[1], _stroke[2]);
    cr->fill_preserve();
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->set_line_width(2.0);
    cr->stroke_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->set_line_width(1.0);
    cr->stroke();

    cr->rectangle(0.5, 0.5, 49.0, 49.0);
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->stroke();
    cr->restore();
}

bool Ai9ColorPanel::click_swatches(GdkEventButton *event) {
    if (event->x >= 17.0 && event->y >= 17.0) {
        set_target(true);
    } else {
        set_target(false);
    }
    return true;
}

} // namespace Inkscape::UI::Widget
