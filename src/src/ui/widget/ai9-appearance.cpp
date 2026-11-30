// SPDX-License-Identifier: GPL-2.0-or-later
/** @file
 * @brief AI9-style Appearance controls: fill/stroke, width and opacity.
 */
#include "ai9-appearance.h"

#include <cmath>
#include <string>

#include <gtkmm/grid.h>
#include <gtkmm/label.h>

#include "desktop.h"
#include "desktop-style.h"
#include "selection.h"
#include "style.h"
#include "xml/repr.h"

namespace Inkscape::UI::Widget {

Ai9AppearancePanel::Ai9AppearancePanel()
    : Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2)
{
    set_name("Ai9AppearancePanel");
    get_style_context()->add_class("ai9-appearance");
    build();
}

Ai9AppearancePanel::~Ai9AppearancePanel() {
    setDesktop(nullptr);
}

void Ai9AppearancePanel::build() {
    _swatches.set_size_request(56, 52);
    _swatches.add_events(Gdk::BUTTON_PRESS_MASK);
    _swatches.signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context> &cr) {
        draw_swatches(cr);
        return true;
    });
    _swatches.signal_button_press_event().connect(
        sigc::mem_fun(*this, &Ai9AppearancePanel::click_swatches));
    _swatches.set_halign(Gtk::ALIGN_START);
    _swatches.set_valign(Gtk::ALIGN_START);

    auto *grid = Gtk::make_managed<Gtk::Grid>();
    grid->set_column_spacing(4);
    grid->set_row_spacing(2);

    auto *stroke_label = Gtk::make_managed<Gtk::Label>("Stroke:");
    stroke_label->set_halign(Gtk::ALIGN_START);
    grid->attach(*stroke_label, 0, 0, 1, 1);

    auto width_adj = Gtk::Adjustment::create(1.0, 0.0, 1000.0, 0.5, 5.0, 0.0);
    _width = Gtk::make_managed<Gtk::SpinButton>(width_adj, 0.5, 1);
    _width->set_width_chars(4);
    _width->set_max_width_chars(6);
    grid->attach(*_width, 1, 0, 1, 1);
    auto *unit = Gtk::make_managed<Gtk::Label>("px");
    unit->set_halign(Gtk::ALIGN_START);
    grid->attach(*unit, 2, 0, 1, 1);

    auto *fill_label = Gtk::make_managed<Gtk::Label>("Fill:");
    fill_label->set_halign(Gtk::ALIGN_START);
    grid->attach(*fill_label, 0, 1, 1, 1);
    auto *fill_note = Gtk::make_managed<Gtk::Label>("default");
    fill_note->set_halign(Gtk::ALIGN_START);
    fill_note->get_style_context()->add_class("dim-label");
    grid->attach(*fill_note, 1, 1, 2, 1);

    auto *opacity_label = Gtk::make_managed<Gtk::Label>("Opacity:");
    opacity_label->set_halign(Gtk::ALIGN_START);
    grid->attach(*opacity_label, 0, 2, 1, 1);

    auto opacity_adj = Gtk::Adjustment::create(100.0, 0.0, 100.0, 1.0, 10.0, 0.0);
    _opacity = Gtk::make_managed<Gtk::SpinButton>(opacity_adj, 1.0, 0);
    _opacity->set_width_chars(4);
    _opacity->set_max_width_chars(4);
    grid->attach(*_opacity, 1, 2, 1, 1);
    auto *percent = Gtk::make_managed<Gtk::Label>("%");
    percent->set_halign(Gtk::ALIGN_START);
    grid->attach(*percent, 2, 2, 1, 1);

    _width->signal_value_changed().connect(sigc::mem_fun(*this, &Ai9AppearancePanel::set_width));
    _opacity->signal_value_changed().connect(sigc::mem_fun(*this, &Ai9AppearancePanel::set_opacity));

    auto *top = Gtk::make_managed<Gtk::Box>(Gtk::ORIENTATION_HORIZONTAL, 4);
    top->pack_start(_swatches, false, false);
    top->pack_start(*grid, true, true);

    pack_start(*top, true, true);
    show_all_children();
}

void Ai9AppearancePanel::setDesktop(SPDesktop *desktop) {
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

void Ai9AppearancePanel::read_style() {
    if (!_desktop) return;
    SPStyle query(_desktop->getDocument());
    int result = sp_desktop_query_style(_desktop, &query, QUERY_STYLE_PROPERTY_FILL);
    if (result != QUERY_STYLE_NOTHING) {
        auto &paint = static_cast<SPIPaint &>(query.fill);
        if (paint.set && paint.isColor()) {
            float rgb[3] = { 0, 0, 0 };
            paint.value.color.get_rgb_floatv(rgb);
            _fill[0] = rgb[0]; _fill[1] = rgb[1]; _fill[2] = rgb[2];
        }
    }
    SPStyle squery(_desktop->getDocument());
    result = sp_desktop_query_style(_desktop, &squery, QUERY_STYLE_PROPERTY_STROKE);
    if (result != QUERY_STYLE_NOTHING) {
        auto &paint = static_cast<SPIPaint &>(squery.stroke);
        if (paint.set && paint.isColor()) {
            float rgb[3] = { 0, 0, 0 };
            paint.value.color.get_rgb_floatv(rgb);
            _stroke[0] = rgb[0]; _stroke[1] = rgb[1]; _stroke[2] = rgb[2];
        }
    }
}

void Ai9AppearancePanel::update() {
    if (_updating) return;
    read_style();
    _updating = true;
    if (_desktop) {
        SPStyle query(_desktop->getDocument());
        int result = sp_desktop_query_style(_desktop, &query, QUERY_STYLE_PROPERTY_STROKE);
        if (result != QUERY_STYLE_NOTHING) {
            double width = query.stroke_width.computed;
            if (width > 0) _width->set_value(width);
        }
        result = sp_desktop_query_style(_desktop, &query, QUERY_STYLE_PROPERTY_FILL);
        if (result != QUERY_STYLE_NOTHING) {
            _opacity->set_value(CLAMP(query.opacity.value, 0.0, 1.0) * 100.0);
        }
    }
    _updating = false;
    _swatches.queue_draw();
}

void Ai9AppearancePanel::set_width() {
    if (_updating || !_desktop) return;
    SPCSSAttr *css = sp_repr_css_attr_new();
    std::string value = std::to_string(_width->get_value()) + "px";
    sp_repr_css_set_property(css, "stroke-width", value.c_str());
    sp_desktop_set_style(_desktop, css);
    sp_repr_css_attr_unref(css);
}

void Ai9AppearancePanel::set_opacity() {
    if (_updating || !_desktop) return;
    SPCSSAttr *css = sp_repr_css_attr_new();
    std::string value = std::to_string(_opacity->get_value() / 100.0);
    sp_repr_css_set_property(css, "opacity", value.c_str());
    sp_desktop_set_style(_desktop, css);
    sp_repr_css_attr_unref(css);
}

void Ai9AppearancePanel::draw_swatches(const Cairo::RefPtr<Cairo::Context> &cr) {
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

bool Ai9AppearancePanel::click_swatches(GdkEventButton *event) {
    _stroke_target = event->x >= 17.0 && event->y >= 17.0;
    _swatches.queue_draw();
    return true;
}

} // namespace Inkscape::UI::Widget
