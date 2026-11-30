// SPDX-License-Identifier: GPL-2.0-or-later
/** \file
 * Desktop widget implementation
 */
/* Authors:
 *   Lauris Kaplinski <lauris@kaplinski.com>
 *   MenTaLguY <mental@rydia.net>
 *   bulia byak <buliabyak@users.sf.net>
 *   Ralf Stephan <ralf@ark.in-berlin.de>
 *   John Bintz <jcoswell@coswellproductions.org>
 *   Johan Engelen <j.b.c.engelen@ewi.utwente.nl>
 *   Jon A. Cruz <jon@joncruz.org>
 *   Abhishek Sharma
 *
 * Copyright (C) 2007 Johan Engelen
 * Copyright (C) 2006 John Bintz
 * Copyright (C) 2004 MenTaLguY
 * Copyright (C) 1999-2002 Lauris Kaplinski
 * Copyright (C) 2000-2001 Ximian, Inc.
 *
 * Released under GNU GPL v2+, read the file 'COPYING' for more information.
 */

#include "desktop-widget.h"

#include <algorithm>
#include <string>
#include <2geom/rect.h>
#include <glibmm/i18n.h>
#include <glibmm/ustring.h>
#include <gdkmm/general.h>
#include <gdkmm/pixbuf.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/cssprovider.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/messagedialog.h>
#include <gtkmm/paned.h>
#include <gtkmm/widget.h>
#include <gtkmm/window.h>

#include "conn-avoid-ref.h"
#include "desktop.h"
#include "desktop-style.h"
#include "display/control/canvas-item-drawing.h"
#include "document.h"
#include "document-undo.h"
#include "enums.h"
#include "inkscape.h"
#include "inkscape-window.h"
#include "io/resource.h"
#include "object/sp-image.h"
#include "object/sp-namedview.h"
#include "selection.h"
#include "style.h"
#include "ui/builder-utils.h"
#include "ui/dialog/dialog-container.h"
#include "ui/dialog/dialog-multipaned.h"
#include "ui/dialog/dialog-window.h"
#include "ui/dialog-run.h"
#include "ui/dialog/swatches.h"
#include "ui/icon-loader.h"
#include "ui/icon-names.h"
#include "ui/monitor.h"   // Monitor aspect ratio
#include "ui/pack.h"
#include "ui/shortcuts.h"
#include "ui/themes.h"
#include "ui/toolbar/command-toolbar.h"
#include "ui/toolbar/snap-toolbar.h"
#include "ui/toolbar/toolbar-constants.h"
#include "ui/toolbar/toolbars.h"
#include "ui/toolbar/tool-toolbar.h"
#include "ui/util.h"
#include "ui/widget/canvas-grid.h"
#include "ui/widget/canvas.h"
#include "ui/widget/color-palette.h"
#include "ui/widget/combo-tool-item.h"
#include "ui/widget/ink-ruler.h"
#include "ui/widget/spinbutton.h"
#include "ui/widget/status-bar.h"
#include "ui/widget/unit-tracker.h"
#include "util/units.h"
#include "widgets/widget-sizes.h"
#include "xml/repr.h"

using Inkscape::DocumentUndo;
using Inkscape::UI::Dialog::DialogContainer;
using Inkscape::UI::Dialog::DialogMultipaned;
using Inkscape::UI::Dialog::DialogWindow;
using Inkscape::UI::Widget::UnitTracker;

//---------------------------------------------------------------------
/* AI9 fill/stroke block */

namespace {

struct Ai9Paint {
    double r = 1.0, g = 1.0, b = 1.0;
    bool none = false;
    bool set = false;
};

Ai9Paint ai9_query_paint(SPDesktop *desktop, int property)
{
    Ai9Paint result;
    if (!desktop) {
        return result;
    }
    SPStyle query(desktop->getDocument());
    int r = sp_desktop_query_style(desktop, &query, property);
    if (r == QUERY_STYLE_NOTHING) {
        return result;
    }
    auto &paint = (property == QUERY_STYLE_PROPERTY_FILL)
        ? static_cast<SPIPaint &>(query.fill)
        : static_cast<SPIPaint &>(query.stroke);
    if (!paint.set) {
        return result;
    }
    result.set = true;
    if (paint.isNone()) {
        result.none = true;
    } else if (paint.isColor()) {
        float rgb[3] = { 0.0f, 0.0f, 0.0f };
        paint.value.color.get_rgb_floatv(rgb);
        result.r = rgb[0];
        result.g = rgb[1];
        result.b = rgb[2];
    }
    return result;
}

void ai9_draw_style_block(const Cairo::RefPtr<Cairo::Context> &cr, SPDesktop *desktop)
{
    Ai9Paint fill = ai9_query_paint(desktop, QUERY_STYLE_PROPERTY_FILL);
    Ai9Paint stroke = ai9_query_paint(desktop, QUERY_STYLE_PROPERTY_STROKE);
    if (!fill.set) {
        fill.r = fill.g = fill.b = 1.0;
    }
    if (!stroke.set) {
        stroke.r = stroke.g = stroke.b = 0.0;
    }

    cr->save();
    cr->set_source_rgb(0.87, 0.87, 0.87);
    cr->paint();

    // Fill square, upper left.
    cr->rectangle(1.5, 1.5, 31.0, 31.0);
    if (fill.none) {
        cr->set_source_rgb(0.87, 0.87, 0.87);
    } else {
        cr->set_source_rgb(fill.r, fill.g, fill.b);
    }
    cr->fill_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->set_line_width(1.0);
    cr->stroke();
    if (fill.none) {
        cr->move_to(4.0, 30.0);
        cr->line_to(30.0, 4.0);
        cr->set_source_rgb(0.75, 0.0, 0.0);
        cr->set_line_width(2.0);
        cr->stroke();
    }

    // Stroke square, lower right, with the white keyline AI9 has.
    cr->rectangle(17.5, 17.5, 29.0, 29.0);
    if (stroke.none) {
        cr->set_source_rgb(0.87, 0.87, 0.87);
    } else {
        cr->set_source_rgb(stroke.r, stroke.g, stroke.b);
    }
    cr->fill_preserve();
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->set_line_width(3.0);
    cr->stroke_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->set_line_width(1.0);
    cr->stroke();
    if (stroke.none) {
        cr->move_to(20.0, 46.0);
        cr->line_to(46.0, 20.0);
        cr->set_source_rgb(0.75, 0.0, 0.0);
        cr->set_line_width(2.0);
        cr->stroke();
    }

    // Swap arrow, top right.
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->set_line_width(1.4);
    cr->set_line_cap(Cairo::LINE_CAP_ROUND);
    cr->set_line_join(Cairo::LINE_JOIN_ROUND);
    cr->move_to(38.0, 6.0);
    cr->line_to(47.0, 6.0);
    cr->move_to(44.0, 3.0);
    cr->line_to(47.0, 6.0);
    cr->line_to(44.0, 9.0);
    cr->move_to(47.0, 12.0);
    cr->line_to(38.0, 12.0);
    cr->move_to(41.0, 9.0);
    cr->line_to(38.0, 12.0);
    cr->line_to(41.0, 15.0);
    cr->stroke();

    // Default fill/stroke pair, lower left.
    cr->rectangle(3.5, 37.5, 8.0, 8.0);
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->fill_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->set_line_width(1.0);
    cr->stroke();
    cr->rectangle(8.5, 42.5, 8.0, 8.0);
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->fill_preserve();
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->set_line_width(1.0);
    cr->stroke();
    cr->move_to(3.0, 45.0);
    cr->line_to(3.0, 38.0);
    cr->move_to(1.0, 40.0);
    cr->line_to(3.0, 38.0);
    cr->line_to(5.0, 40.0);
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->set_line_width(1.2);
    cr->stroke();

    // Outer keyline of the AI9 swatch well.
    cr->rectangle(0.5, 0.5, 49.0, 49.0);
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->set_line_width(1.0);
    cr->stroke();

    cr->restore();
}

void ai9_draw_aux_block(const Cairo::RefPtr<Cairo::Context> &cr)
{
    cr->save();
    cr->set_source_rgb(0.87, 0.87, 0.87);
    cr->paint();

    // Quick colours: fill white, stroke black, none.
    cr->set_line_width(1.0);
    cr->rectangle(1.5, 1.5, 14.0, 14.0);
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->fill_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->stroke();

    cr->rectangle(18.5, 1.5, 14.0, 14.0);
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->fill_preserve();
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->stroke();

    cr->rectangle(35.5, 1.5, 14.0, 14.0);
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->fill_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->stroke();
    cr->move_to(37.0, 14.0);
    cr->line_to(48.0, 3.0);
    cr->set_source_rgb(0.75, 0.0, 0.0);
    cr->set_line_width(2.0);
    cr->stroke();

    // Screen modes: standard, full screen with menu bar, full screen.
    cr->set_line_width(1.0);
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->rectangle(2.5, 21.5, 13.0, 11.0);
    cr->stroke();
    cr->rectangle(4.5, 23.5, 9.0, 2.0);
    cr->fill();

    cr->rectangle(19.0, 20.0, 14.0, 13.0);
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->fill_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->stroke();
    cr->rectangle(19.0, 20.0, 14.0, 3.0);
    cr->fill();

    cr->rectangle(36.0, 20.0, 12.0, 13.0);
    cr->set_source_rgb(1.0, 1.0, 1.0);
    cr->fill_preserve();
    cr->set_source_rgb(0.0, 0.0, 0.0);
    cr->stroke();

    cr->move_to(0.0, 17.0);
    cr->line_to(49.0, 17.0);
    cr->set_line_width(1.0);
    cr->stroke();
    cr->rectangle(0.5, 0.5, 49.0, 33.0);
    cr->stroke();

    cr->restore();
}

void ai9_apply_css(SPDesktop *desktop, char const *fill, char const *stroke)
{
    if (!desktop) {
        return;
    }
    SPCSSAttr *css = sp_repr_css_attr_new();
    if (fill) {
        sp_repr_css_set_property(css, "fill", fill);
    }
    if (stroke) {
        sp_repr_css_set_property(css, "stroke", stroke);
    }
    sp_desktop_set_style(desktop, css);
    sp_repr_css_attr_unref(css);
}

} // namespace

//---------------------------------------------------------------------
/* SPDesktopWidget */

SPDesktopWidget::SPDesktopWidget(InkscapeWindow *inkscape_window, SPDocument *document)
    : Gtk::Box(Gtk::ORIENTATION_VERTICAL)
    , _window{inkscape_window}
{
    set_name("SPDesktopWidget");

    Inkscape::Preferences *prefs = Inkscape::Preferences::get();

    /* Status bar */
    _statusbar = Gtk::make_managed<Inkscape::UI::Widget::StatusBar>();
    Inkscape::UI::pack_end(*this, *_statusbar, false, true);

    /* Swatch Bar */
    _panels = Gtk::make_managed<Inkscape::UI::Dialog::SwatchesPanel>(true, "/embedded/swatches");
    _panels->set_vexpand(false);
    Inkscape::UI::pack_end(*this, *_panels, false, true);

    /* DesktopHBox (Vertical toolboxes, canvas) */
    _hbox = Gtk::make_managed<Gtk::Box>();
    _hbox->set_name("DesktopHbox");

    _tbbox = Gtk::make_managed<Gtk::Paned>(Gtk::ORIENTATION_HORIZONTAL);
    _tbbox->set_name("ToolboxCanvasPaned");
    Inkscape::UI::pack_start(*_hbox, *_tbbox, true, true);

    Inkscape::UI::pack_end(*this, *_hbox, true, true);

    _top_toolbars = Gtk::make_managed<Gtk::Grid>();
    _top_toolbars->set_name("TopToolbars");
    Inkscape::UI::pack_end(*this, *_top_toolbars, false, true);

    /* Toolboxes */
    tool_toolbars = Gtk::make_managed<Inkscape::UI::Toolbar::Toolbars>();
    _top_toolbars->attach(*tool_toolbars, 0, 1);

    tool_toolbox = Gtk::make_managed<Inkscape::UI::Toolbar::ToolToolbar>(inkscape_window);
    _tbbox->pack1(*tool_toolbox, false, false);

    /* AI9's tool palette floats in its own narrow window. Keep the docked
     * toolbar hidden and put a second, two-column copy in that window. */
    tool_toolbox->set_visible(false);
    tool_window = Gtk::manage(new Gtk::Window(Gtk::WINDOW_TOPLEVEL));
    tool_window->set_name("AI9Toolbox");
    tool_window->get_style_context()->add_class("ai9-toolbox");
    tool_window->set_title(_("Tools"));
    tool_window->set_resizable(false);
    tool_window->set_keep_above(true);
    tool_window->set_deletable(false);
    tool_window->set_transient_for(*inkscape_window);
    tool_window->property_destroy_with_parent() = true;
    /* A floating window does not inherit the main window's action groups
     * through the widget hierarchy, as DialogWindow does explicitly. */
    if (auto win_action_group = dynamic_cast<Gio::ActionGroup *>(inkscape_window)) {
        gtk_widget_insert_action_group(GTK_WIDGET(tool_window->gobj()), "win",
            win_action_group->gobj());
    }
    if (auto document = inkscape_window->get_document()) {
        tool_window->insert_action_group("doc", document->getActionGroup());
    }
    auto *floating_toolbox = Gtk::make_managed<Inkscape::UI::Toolbar::ToolToolbar>(inkscape_window, 2);
    auto *toolbox_column = Gtk::make_managed<Gtk::Box>(Gtk::ORIENTATION_VERTICAL);
    auto banner_path = Inkscape::IO::Resource::get_filename(
        Inkscape::IO::Resource::SCREENS, "ai9-toolbox-banner.png", true);
    if (!banner_path.empty()) {
        try {
            auto source = Gdk::Pixbuf::create_from_file(banner_path);
            if (source) {
                auto banner_pixbuf = source->scale_simple(100, 40, Gdk::INTERP_NEAREST);
                auto *banner = Gtk::make_managed<Gtk::DrawingArea>();
                banner->set_size_request(100, 40);
                banner->signal_draw().connect([banner_pixbuf](const Cairo::RefPtr<Cairo::Context> &cr) {
                    Gdk::Cairo::set_source_pixbuf(cr, banner_pixbuf, 0, 0);
                    cr->paint();
                    return true;
                });
                toolbox_column->pack_start(*banner, false, false);
            }
        } catch (Glib::Error const &error) {
            std::cerr << "AI9 banner: " << error.what() << std::endl;
        }
    }
    toolbox_column->add(*floating_toolbox);

    /* AI9's fill/stroke block: two overlapping swatches, a swap arrow and
     * the default-colour pair. */
    auto *style_block = Gtk::make_managed<Gtk::DrawingArea>();
    style_block->set_size_request(100, 100);
    style_block->add_events(Gdk::BUTTON_PRESS_MASK);
    style_block->signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context> &cr) {
        cr->save();
        cr->scale(2.0, 2.0);
        ai9_draw_style_block(cr, _window->get_desktop());
        cr->restore();
        return true;
    });
    style_block->signal_button_press_event().connect([this](GdkEventButton *event) {
        auto *desktop = _window->get_desktop();
        if (!desktop) {
            return false;
        }
        const double x = event->x / 2.0;
        const double y = event->y / 2.0;

        if (x >= 34.0 && y <= 16.0) {
            if (auto selection = desktop->getSelection()) {
                selection->swapFillStroke();
            }
            return true;
        }
        if (x <= 15.0 && y >= 36.0) {
            SPCSSAttr *css = sp_repr_css_attr_new();
            sp_repr_css_set_property(css, "fill", "#ffffff");
            sp_repr_css_set_property(css, "stroke", "#000000");
            sp_desktop_set_style(desktop, css);
            sp_repr_css_attr_unref(css);
            return true;
        }
        if ((x >= 17.0 && y >= 17.0 && (x >= 33.0 || y >= 33.0)) ||
            (x <= 33.0 && y <= 33.0)) {
            if (auto group = dynamic_cast<Gio::ActionGroup *>(_window)) {
                group->activate_action("dialog-open",
                    Glib::Variant<Glib::ustring>::create("FillStroke"));
            }
            return true;
        }
        return false;
    });
    toolbox_column->pack_start(*style_block, false, false);

    /* AI9's colour and screen-mode rows below the swatches. */
    auto *aux_block = Gtk::make_managed<Gtk::DrawingArea>();
    aux_block->set_size_request(100, 68);
    aux_block->add_events(Gdk::BUTTON_PRESS_MASK);
    aux_block->signal_draw().connect([](const Cairo::RefPtr<Cairo::Context> &cr) {
        cr->save();
        cr->scale(2.0, 2.0);
        ai9_draw_aux_block(cr);
        cr->restore();
        return true;
    });
    aux_block->signal_button_press_event().connect([this](GdkEventButton *event) {
        auto *desktop = _window->get_desktop();
        if (!desktop) {
            return false;
        }
        const double x = event->x / 2.0;
        const double y = event->y / 2.0;
        if (y < 17.0) {
            if (x >= 1.0 && x <= 16.0) {
                ai9_apply_css(desktop, "#ffffff", nullptr);
            } else if (x >= 18.0 && x <= 33.0) {
                ai9_apply_css(desktop, nullptr, "#000000");
            } else if (x >= 35.0 && x <= 50.0) {
                ai9_apply_css(desktop, "none", "none");
            } else {
                return false;
            }
            return true;
        }
        if (x >= 2.0 && x <= 16.0) {
            if (desktop->is_fullscreen()) {
                desktop->fullscreen();
            }
            return true;
        }
        if (x >= 18.0 && x <= 34.0) {
            if (!desktop->is_fullscreen()) {
                desktop->fullscreen();
            }
            return true;
        }
        if (x >= 36.0 && x <= 49.0) {
            if (!desktop->is_fullscreen()) {
                desktop->fullscreen();
            }
            return true;
        }
        return false;
    });
    toolbox_column->pack_start(*aux_block, false, false);

    tool_window->add(*toolbox_column);

    if (auto *desktop = _window->get_desktop()) {
        if (auto selection = desktop->getSelection()) {
            selection->connectChanged([style_block](Inkscape::Selection *) {
                style_block->queue_draw();
            });
            selection->connectModified([style_block](Inkscape::Selection *, unsigned) {
                style_block->queue_draw();
            });
        }
    }
    /* AI9's palette is a 59 px wide frame around a 2 x 25 px button grid;
     * let the height follow the content instead of forcing a tall window. */
    tool_window->set_default_size(104, -1);
    tool_window->set_size_request(100, -1);

    /* A screen provider scoped to this window: the ZacOS 9 GTK theme's
     * button padding is far too large for AI9's 25 x 21 px grid. */
    auto ai9_css = Gtk::CssProvider::create();
    ai9_css->load_from_data(R"CSS(
        .ai9-toolbox { background-color: #d9d9d9; }
        .ai9-toolbox scrolledwindow,
        .ai9-toolbox scrolledwindow > viewport,
        .ai9-toolbox #tool-toolbar { background-color: transparent; border: none; box-shadow: none; }
        .ai9-toolbox flowbox,
        .ai9-toolbox flowboxchild { padding: 0; margin: 0; min-width: 0; min-height: 0; border: none; }
        .ai9-toolbox button.square-button {
            min-width: 48px; min-height: 40px; padding: 0; margin: 0;
            border: 1px solid #000000; border-radius: 0;
            background-image: none; background-color: #dedede; box-shadow: none; outline: none;
        }
        .ai9-toolbox button.square-button:hover { background-color: #eeeeee; }
        .ai9-toolbox button.square-button:checked { background-color: #808080; }
        .ai9-toolbox separator { min-height: 3px; background-color: #000000; margin: 1px 0; padding: 0; }
    )CSS");
    Gtk::StyleContext::add_provider_for_screen(tool_window->get_screen(), ai9_css,
                                               GTK_STYLE_PROVIDER_PRIORITY_USER);

    tool_window->show();
    toolbox_column->show_all();

    auto adjust_pos = [=, this](){
        if (tool_window) {
            _tbbox->set_position(0);
            return;
        }
        int minimum_width, natural_width;
        tool_toolbox->get_preferred_width(minimum_width, natural_width);
        if (minimum_width > 0) {
            int pos = _tbbox->get_position();
            int new_pos = pos + minimum_width / 2;
            const auto max = 5; // max buttons in a row
            new_pos = std::min(new_pos - new_pos % minimum_width, max * minimum_width);
            if (pos != new_pos) _tbbox->set_position(new_pos);
        }
    };
    _tbbox->property_position().signal_changed().connect([=](){ adjust_pos(); });

    snap_toolbar = Gtk::make_managed<Inkscape::UI::Toolbar::SnapToolbar>();
    Inkscape::UI::pack_end(*_hbox, *snap_toolbar, false, true); // May moved later.

    _tb_snap_pos = prefs->createObserver("/toolbox/simplesnap", sigc::mem_fun(*this, &SPDesktopWidget::repack_snaptoolbar));
    repack_snaptoolbar();

    auto tbox_width = prefs->getEntry("/toolbox/tools/width");
    if (tool_window) {
        _tbbox->set_position(0);
    } else if (tbox_width.isValid()) {
        _tbbox->set_position(tbox_width.getIntLimited(32, 8, 500));
    }

    auto set_toolbar_prefs = [=, this]() {
        int min = Inkscape::UI::Toolbar::min_pixel_size;
        int max = Inkscape::UI::Toolbar::max_pixel_size;
        int s = prefs->getIntLimited(Inkscape::UI::Toolbar::tools_icon_size, min, min, max);
        Inkscape::UI::set_icon_sizes(tool_toolbox->gobj(), s);
        if (tool_window && tool_window->get_child()) {
            /* AI9 drew the toolbox icons at 20 px; keep that size regardless
             * of the main toolbox icon preference. */
            Inkscape::UI::set_icon_sizes(tool_window->get_child()->gobj(), 40);
        }
        adjust_pos();
    };

    // watch for changes
    _tb_icon_sizes1 = prefs->createObserver(Inkscape::UI::Toolbar::tools_icon_size,    [=]() { set_toolbar_prefs(); });
    _tb_icon_sizes2 = prefs->createObserver(Inkscape::UI::Toolbar::ctrlbars_icon_size, [this]() { apply_ctrlbar_settings(); });

    // restore preferences
    set_toolbar_prefs();

    /* Canvas Grid (canvas, rulers, scrollbars, etc.) */
    // desktop widgets owns it
    _canvas_grid = std::make_unique<Inkscape::UI::Widget::CanvasGrid>(this);

    /* Canvas */
    _canvas = _canvas_grid->GetCanvas();

    _ds_sticky_zoom = prefs->createObserver("/options/stickyzoom/value", [this]() { sticky_zoom_updated(); });
    sticky_zoom_updated();

    /* Dialog Container */
    _container = std::make_unique<DialogContainer>(inkscape_window);
    _columns = _container->get_columns();
    _columns->set_dropzone_sizes(2, -1);
    _tbbox->pack2(*_container, true, true);

    _canvas_grid->set_hexpand(true);
    _canvas_grid->set_vexpand(true);
    _columns->append(*_canvas_grid.get());

    // ------------------ Finish Up -------------------- //
    show_all();
    _canvas_grid->ShowCommandPalette(false);

    _canvas->grab_focus();

    snap_toolbar->mode_update(); // Hide/show parts.

    SPNamedView *namedview = document->getNamedView();
    _dt2r = 1. / namedview->display_units->factor;

    // ---------- Desktop Dependent Setup -------------- //
    // This section seems backwards!
    _desktop = std::make_unique<SPDesktop>();
    _desktop->init(namedview, _canvas, this);
    _canvas->set_desktop(_desktop.get());
    INKSCAPE.add_desktop(_desktop.get());

    // Initialize the command toolbar only after contructing the desktop. Else, it'll crash.
    command_toolbar = Gtk::make_managed<Inkscape::UI::Toolbar::CommandToolbar>(_desktop.get());
    _top_toolbars->attach(*command_toolbar, 0, 0);

    // Add the shape geometry to libavoid for autorouting connectors.
    // This needs desktop set for its spacing preferences.
    init_avoided_shape_geometry(_desktop.get());

    _statusbar->set_desktop(_desktop.get());

    /* Once desktop is set, we can update rulers */
    _canvas_grid->updateRulers();

    /* Listen on namedview modification */
    modified_connection = namedview->connectModified(sigc::mem_fun(*this, &SPDesktopWidget::namedviewModified));

    // tool_toolbars is an empty Gtk::Box at this point, fill it.
    tool_toolbars->create_toolbars(_desktop.get());

    layoutWidgets();

    _panels->setDesktop(_desktop.get());
}

void SPDesktopWidget::apply_ctrlbar_settings() {
    Inkscape::Preferences* prefs = Inkscape::Preferences::get();
    int min = Inkscape::UI::Toolbar::min_pixel_size;
    int max = Inkscape::UI::Toolbar::max_pixel_size;
    int size = prefs->getIntLimited(Inkscape::UI::Toolbar::ctrlbars_icon_size, min, min, max);
    Inkscape::UI::set_icon_sizes(snap_toolbar, size);
    Inkscape::UI::set_icon_sizes(command_toolbar, size);
    Inkscape::UI::set_icon_sizes(tool_toolbars, size);
}

void
SPDesktopWidget::setMessage (Inkscape::MessageType type, const gchar *message)
{
    _statusbar->set_message (type, message);
}

/**
 * Called before SPDesktopWidget destruction.
 * (Might be called more than once)
 */
void
SPDesktopWidget::on_unrealize()
{
    if (_tbbox) {
        Inkscape::Preferences::get()->setInt("/toolbox/tools/width", _tbbox->get_position());
    }

    if (_desktop) {
        // Canvas
        _canvas->set_drawing(nullptr); // Ensures deactivation
        _canvas->set_desktop(nullptr); // Todo: Remove desktop dependency.

        _panels->setDesktop(nullptr);

        _container.reset(); // will unrealize _canvas

        INKSCAPE.remove_desktop(_desktop.get()); // clears selection and event_context
        modified_connection.disconnect();
        _desktop->destroy();
        _desktop.reset();
    }

    parent_type::on_unrealize();
}

SPDesktopWidget::~SPDesktopWidget() = default;

/**
 * Set the title in the desktop-window (if desktop has an own window).
 *
 * The title has form file name: desktop number - Inkscape.
 * The desktop number is only shown if it's 2 or higher,
 */
void
SPDesktopWidget::updateTitle(gchar const* uri)
{
    if (_window) {
        auto const doc = _desktop->doc();
        auto namedview = doc->getNamedView();

        std::string Name;
        if (doc->isModifiedSinceSave()) {
            Name += "*";
        }

        Name += uri;

        if (namedview->viewcount > 1) {
            Name += ": ";
            Name += std::to_string(namedview->viewcount);
        }
        Name += " (";

        auto const canvas = _desktop->getCanvas();
        auto const render_mode = canvas->get_render_mode();
        auto const color_mode  = canvas->get_color_mode();

        if (render_mode == Inkscape::RenderMode::OUTLINE) {
            Name += N_("outline");
        } else if (render_mode == Inkscape::RenderMode::NO_FILTERS) {
            Name += N_("no filters");
        } else if (render_mode == Inkscape::RenderMode::VISIBLE_HAIRLINES) {
            Name += N_("enhance thin lines");
        } else if (render_mode == Inkscape::RenderMode::OUTLINE_OVERLAY) {
            Name += N_("outline overlay");
        }

        if (color_mode != Inkscape::ColorMode::NORMAL &&
            render_mode != Inkscape::RenderMode::NORMAL) {
            Name += ", ";
        }

        if (color_mode == Inkscape::ColorMode::GRAYSCALE) {
            Name += N_("grayscale");
        } else if (color_mode == Inkscape::ColorMode::PRINT_COLORS_PREVIEW) {
            Name += N_("print colors preview");
        }

        if (*Name.rbegin() == '(') {  // Can not use C++11 .back() or .pop_back() with ustring!
            Name.erase(Name.size() - 2);
        } else {
            Name += ")";
        }

        Name += " - Inkscape";

        // Name += " (";
        // Name += Inkscape::version_string;
        // Name += ")";

        _window->set_title(Name);
    }
}

DialogContainer *SPDesktopWidget::getDialogContainer()
{
    return _container.get();
}

void SPDesktopWidget::showNotice(Glib::ustring const &msg, unsigned timeout)
{
    _canvas_grid->showNotice(msg, timeout);
}

/**
 * Callback to realize desktop widget.
 */
void SPDesktopWidget::on_realize()
{
    Inkscape::Preferences *prefs = Inkscape::Preferences::get();

    parent_type::on_realize();

    auto const d = Geom::Rect::from_xywh(Geom::Point{0, 0}, _desktop->doc()->getDimensions());
    if (d.width() < 1.0 || d.height() < 1.0) return;

    _desktop->set_display_area(d, 10);

    updateNamedview();

    auto const window = dynamic_cast<Gtk::Window *>(get_toplevel());
    if (window) {
        auto const dark = INKSCAPE.themecontext->isCurrentThemeDark(window);
        prefs->setBool("/theme/darkTheme", dark);
        INKSCAPE.themecontext->getChangeThemeSignal().emit();
        INKSCAPE.themecontext->add_gtk_css(true);
    }
}

/* This is just to provide access to common functionality from sp_desktop_widget_realize() above
   as well as from SPDesktop::change_document() */
void SPDesktopWidget::updateNamedview()
{
    // Listen on namedview modification
    // originally (prior to the sigc++ conversion) the signal was simply
    // connected twice rather than disconnecting the first connection

    modified_connection = _desktop->getNamedView()->connectModified(sigc::mem_fun(*this, &SPDesktopWidget::namedviewModified));

    namedviewModified(_desktop->getNamedView(), SP_OBJECT_MODIFIED_FLAG);

    updateTitle(_desktop->doc()->getDocumentName());
}

void
SPDesktopWidget::update_guides_lock()
{
    bool down = _canvas_grid->GetGuideLock()->get_active();
    auto const nv = _desktop->getNamedView();
    bool lock = nv->getLockGuides();

    if (down != lock) {
        nv->toggleLockGuides();
        setMessage(Inkscape::NORMAL_MESSAGE, down ? _("Locked all guides") : _("Unlocked all guides"));
    }
}

void
SPDesktopWidget::enableInteraction()
{
  g_return_if_fail(_interaction_disabled_counter > 0);

  _interaction_disabled_counter--;

  if (_interaction_disabled_counter == 0) {
    this->set_sensitive();
  }
}

void
SPDesktopWidget::disableInteraction()
{
  if (_interaction_disabled_counter == 0) {
    this->set_sensitive(false);
  }

  _interaction_disabled_counter++;
}

void
SPDesktopWidget::setCoordinateStatus(Geom::Point p)
{
    _statusbar->set_coordinate(_dt2r * p);
}

void
SPDesktopWidget::letRotateGrabFocus()
{
    _statusbar->rotate_grab_focus();
}

void
SPDesktopWidget::letZoomGrabFocus()
{
    _statusbar->zoom_grab_focus();
}

void
SPDesktopWidget::getWindowGeometry (gint &x, gint &y, gint &w, gint &h)
{
    if (_window) {
        _window->get_size(w, h);
        _window->get_position(x, y);
        // The get_positon is very unreliable (see Gtk docs) and will often return zero.
        if (!x && !y) {
            if (auto const &w = _window->get_window()) {
                Gdk::Rectangle rect;
                w->get_frame_extents(rect);
                x = rect.get_x();
                y = rect.get_y();
            }
        }
    }
}

void
SPDesktopWidget::setWindowPosition (Geom::Point p)
{
    if (_window) {
        _window->move(gint(round(p[Geom::X])), gint(round(p[Geom::Y])));
    }
}

void
SPDesktopWidget::setWindowSize (gint w, gint h)
{
    if (_window) {
        _window->set_default_size(w, h);
        _window->resize(w, h);
    }
}

/**
 * \note transientizing does not work on windows; when you minimize a document
 * and then open it back, only its transient emerges and you cannot access
 * the document window. The document window must be restored by rightclicking
 * the taskbar button and pressing "Restore"
 */
void
SPDesktopWidget::setWindowTransient (void *p, int transient_policy)
{
    if (_window) {
        auto const w = GTK_WINDOW(_window->gobj());
        gtk_window_set_transient_for (GTK_WINDOW(p), w);

        /*
         * This enables "aggressive" transientization,
         * i.e. dialogs always emerging on top when you switch documents. Note
         * however that this breaks "click to raise" policy of a window
         * manager because the switched-to document will be raised at once
         * (so that its transients also could raise)
         */
        if (transient_policy == PREFS_DIALOGS_WINDOWS_AGGRESSIVE)
            // without this, a transient window not always emerges on top
            gtk_window_present (w);
    }
}

void
SPDesktopWidget::presentWindow()
{
    if (_window) {
        _window->present();
    }
}

void SPDesktopWidget::showInfoDialog(Glib::ustring const &message)
{
    if (!_window) return;

    Gtk::MessageDialog dialog{*_window, message, false, Gtk::MESSAGE_INFO, Gtk::BUTTONS_OK};
    dialog.property_destroy_with_parent() = true;
    dialog.set_name("InfoDialog");
    dialog.set_title(_("Note:")); // probably want to take this as a parameter.
    Inkscape::UI::dialog_run(dialog);
}

bool SPDesktopWidget::warnDialog (Glib::ustring const &text)
{
    Gtk::MessageDialog dialog{*_window, text, false, Gtk::MESSAGE_WARNING, Gtk::BUTTONS_OK_CANCEL};
    auto const response = Inkscape::UI::dialog_run(dialog);
    return response == Gtk::RESPONSE_OK;
}

void
SPDesktopWidget::iconify()
{
    GtkWindow *topw = GTK_WINDOW(gtk_widget_get_toplevel(_canvas->Gtk::Widget::gobj()));
    if (GTK_IS_WINDOW(topw)) {
        if (_desktop->is_iconified()) {
            gtk_window_deiconify(topw);
        } else {
            gtk_window_iconify(topw);
        }
    }
}

void
SPDesktopWidget::maximize()
{
    GtkWindow *topw = GTK_WINDOW(gtk_widget_get_toplevel(_canvas->Gtk::Widget::gobj()));
    if (GTK_IS_WINDOW(topw)) {
        if (_desktop->is_maximized()) {
            gtk_window_unmaximize(topw);
        } else {
            gtk_window_maximize(topw);
        }
    }
}

void
SPDesktopWidget::fullscreen()
{
    GtkWindow *topw = GTK_WINDOW(gtk_widget_get_toplevel(_canvas->Gtk::Widget::gobj()));
    if (GTK_IS_WINDOW(topw)) {
        if (_desktop->is_fullscreen()) {
            gtk_window_unfullscreen(topw);
            // widget layout is triggered by the resulting window_state_event
        } else {
            gtk_window_fullscreen(topw);
            // widget layout is triggered by the resulting window_state_event
        }
    }
}

/**
 * Hide whatever the user does not want to see in the window.
 * Also move command toolbar to top or side as required.
 */
void SPDesktopWidget::layoutWidgets()
{
    Glib::ustring pref_root;
    Inkscape::Preferences *prefs = Inkscape::Preferences::get();

    if (_desktop && _desktop->is_focusMode()) {
        pref_root = "/focus/";
    } else if (_desktop && _desktop->is_fullscreen()) {
        pref_root = "/fullscreen/";
    } else {
        pref_root = "/window/";
    }

    if (!prefs->getBool(pref_root + "commands/state", true)) {
        command_toolbar->set_visible(false);
    } else {
        command_toolbar->show_all();
    }

    if (!prefs->getBool(pref_root + "snaptoolbox/state", true)) {
        snap_toolbar->set_visible(false);
    } else {
        snap_toolbar->set_visible(true); // Not show_all()!
    }

    if (!prefs->getBool(pref_root + "toppanel/state", true)) {
        tool_toolbars->set_visible(false);
    } else {
        tool_toolbars->set_visible(true); // Not show_all()!
    }

    if (!prefs->getBool(pref_root + "toolbox/state", true)) {
        tool_toolbox->set_visible(false);
        if (tool_window) {
            tool_window->hide();
        }
    } else if (tool_window) {
        /* The docked copy stays hidden; AI9's palette is the window. */
        tool_toolbox->set_visible(false);
        tool_window->show_all();
    } else {
        tool_toolbox->show_all();
    }

    if (!prefs->getBool(pref_root + "statusbar/state", true)) {
        _statusbar->set_visible(false);
    } else {
        _statusbar->show_all();
    }
    _statusbar->update_visibility(); // Individual items in bar

    if (!prefs->getBool(pref_root + "panels/state", true)) {
        _panels->set_visible(false);
    } else {
        _panels->show_all();
    }

    _canvas_grid->ShowScrollbars(prefs->getBool(pref_root + "scrollbars/state", true));
    _canvas_grid->ShowRulers(    prefs->getBool(pref_root + "rulers/state",     true));

    // Move command toolbar as required.

    // If interface_mode unset, use screen aspect ratio. Needs to be synced with "canvas-interface-mode" action.
    Gdk::Rectangle monitor_geometry = Inkscape::UI::get_monitor_geometry_primary();
    double const width  = monitor_geometry.get_width();
    double const height = monitor_geometry.get_height();
    bool widescreen = (height > 0 && width/height > 1.65);
    widescreen = prefs->getBool(pref_root + "interface_mode", widescreen);

    // Unlink command toolbar.
    command_toolbar->reference(); // So toolbox is not deleted.
    auto parent = command_toolbar->get_parent();
    parent->remove(*command_toolbar);

    // Link command toolbar back.
    auto orientation_c = GTK_ORIENTATION_HORIZONTAL;
    if (!widescreen) {
        _top_toolbars->attach(*command_toolbar, 0, 0); // Always first in Grid
        command_toolbar->set_hexpand(true);
        orientation_c = GTK_ORIENTATION_HORIZONTAL;
    } else {
        _hbox->add(*command_toolbar);
        orientation_c = GTK_ORIENTATION_VERTICAL;
        command_toolbar->set_hexpand(false);
    }
    // Toolbar is actually child:
    command_toolbar->foreach ([=, this](Gtk::Widget &widget) {
        if (auto toolbar = dynamic_cast<Gtk::Box *>(&widget)) {
            gtk_orientable_set_orientation(GTK_ORIENTABLE(toolbar->gobj()), orientation_c); // Missing in C++interface!
        }
    });
    command_toolbar->unreference();

    // Temporary for Gtk3: Gtk toolbar resets icon sizes, so reapply them.
    // TODO: remove this call in Gtk4 after Gtk::Toolbar is eliminated.
    apply_ctrlbar_settings();

    repack_snaptoolbar();

    Inkscape::UI::resize_widget_children(_top_toolbars);
}

Gtk::Box *SPDesktopWidget::get_toolbar_by_name(const Glib::ustring &name)
{
    // The name is actually attached to the GtkGrid that contains
    // the toolbar, so we need to get the grid first
    auto widget = Inkscape::UI::find_widget_by_name(*tool_toolbars, name);
    auto grid = dynamic_cast<Gtk::Grid*>(widget);

    if (!grid) return nullptr;

    auto child = grid->get_child_at(0,0);
    auto tb = dynamic_cast<Gtk::Box *>(child);

    return tb;
}

void
SPDesktopWidget::setToolboxFocusTo (const gchar* label)
{
    // Look for a named widget
    auto hb = Inkscape::UI::find_widget_by_name(*tool_toolbars, label);
    if (hb) {
        hb->grab_focus();
    }
}

void
SPDesktopWidget::setToolboxAdjustmentValue (gchar const *id, double value)
{
    // Look for a named widget
    auto hb = Inkscape::UI::find_widget_by_name(*tool_toolbars, id);
    if (hb) {
        auto sb = dynamic_cast<Inkscape::UI::Widget::SpinButton *>(hb);
        auto a = sb->get_adjustment();

        if(a) a->set_value(value);
    } else {
        g_warning ("Could not find GtkAdjustment for %s\n", id);
    }
}

bool
SPDesktopWidget::isToolboxButtonActive(char const * const id) const
{
    auto const widget = const_cast<Gtk::Widget const *>(
        Inkscape::UI::find_widget_by_name(*tool_toolbars, id));

    if (!widget) {
        //g_message( "Unable to locate item for {%s}", id );
        return false;
    }

    if (auto const button = dynamic_cast<Gtk::ToggleButton const *>(widget)) {
        return button->get_active();
    }

    //g_message( "Item for {%s} is of an unsupported type", id );
    return false;
}

/**
 * Choose where to pack the snap toolbar.
 * Hiding/unhiding is done in the SnapToolbar widget.
 */
void SPDesktopWidget::repack_snaptoolbar()
{
    Inkscape::Preferences* prefs = Inkscape::Preferences::get();
    bool is_perm = prefs->getInt("/toolbox/simplesnap", 1) == 2;
    auto& aux = *tool_toolbars;
    auto& snap = *snap_toolbar;

    // Only remove from the parent if the status has changed
    auto parent = snap.get_parent();
    if (parent && ((is_perm && parent != _hbox) || (!is_perm && parent != _top_toolbars))) {
        parent->remove(snap);
    }

    // Only repack if there's no parent widget now.
    if (!snap.get_parent()) {
        if (is_perm) {
            Inkscape::UI::pack_end(*_hbox, snap, false, true);
        } else {
            _top_toolbars->attach(snap, 1, 0, 1, 2);
        }
    }

    // Always reset the various constraints, even if not repacked.
    if (is_perm) {
        snap.set_valign(Gtk::ALIGN_START);
        return;
    }

    // This ensures that the Snap toolbox is on the top and only takes the needed space.
    if (Inkscape::UI::get_children(*_top_toolbars).size() == 3 && command_toolbar->get_visible()) {
        _top_toolbars->child_property_width(aux) = 2;
        _top_toolbars->child_property_height(snap) =  1;
        snap.set_valign(Gtk::ALIGN_START);
    } else {
        _top_toolbars->child_property_width(aux) = 1;
        _top_toolbars->child_property_height(snap) =  2;
        snap.set_valign(Gtk::ALIGN_CENTER);
    }
}

void SPDesktopWidget::namedviewModified(SPObject *obj, guint flags)
{
    if (!(flags & SP_OBJECT_MODIFIED_FLAG)) return;

    auto nv = cast<SPNamedView>(obj);
    _dt2r = 1. / nv->display_units->factor;

    _canvas_grid->GetVRuler()->set_unit(nv->getDisplayUnit());
    _canvas_grid->GetHRuler()->set_unit(nv->getDisplayUnit());
    _canvas_grid->GetVRuler()->set_tooltip_text(gettext(nv->display_units->name_plural.c_str()));
    _canvas_grid->GetHRuler()->set_tooltip_text(gettext(nv->display_units->name_plural.c_str()));
    _canvas_grid->updateRulers();

    /* This loops through all the children of tool toolbars,
     * and for each that it finds, it performs an Inkscape::UI::find_widget_by_name(*),
     * looking for widgets named "unit-tracker" (this is used by
     * all toolboxes to refer to the unit selector). The default document units
     * is then selected within these unit selectors.
     *
     * This should solve: https://bugs.launchpad.net/inkscape/+bug/362995
     */
    for (auto const i : Inkscape::UI::get_children(*tool_toolbars)) {
        // Don't apply to text toolbar. We want to be able to
        // use different units for text. (Bug 1562217)
        const Glib::ustring name = i->get_name();
        if ( name == "TextToolbar" || name == "MeasureToolbar" || name == "CalligraphicToolbar" )
            continue;

        auto const tracker = dynamic_cast<Inkscape::UI::Widget::ComboToolItem*>
            (Inkscape::UI::find_widget_by_name(*i, "unit-tracker"));
        if (tracker) { // it's null when inkscape is first opened
            if (auto ptr = static_cast<UnitTracker*>(tracker->get_data(Glib::Quark("unit-tracker")))) {
                ptr->setActiveUnit(nv->display_units);
            }
        }
    } // children
}

// We make the desktop window with focus active. Signal is connected in inkscape-window.cpp
void SPDesktopWidget::onFocus(bool const has_focus)
{
    if (!has_focus) return;

    Inkscape::Preferences *prefs = Inkscape::Preferences::get();
    if (prefs->getBool("/options/bitmapautoreload/value", true)) {
        auto const &imageList = _desktop->doc()->getResourceList("image");
        for (auto it : imageList) {
            auto image = cast<SPImage>(it);
            image->refresh_if_outdated();
        }
    }

    INKSCAPE.activate_desktop(_desktop.get());
}

// ------------------------ Zoom ------------------------

void
SPDesktopWidget::sticky_zoom_toggled()
{
    Inkscape::Preferences *prefs = Inkscape::Preferences::get();
    prefs->setBool("/options/stickyzoom/value", _canvas_grid->GetStickyZoom()->get_active());
}

void
SPDesktopWidget::sticky_zoom_updated()
{
    Inkscape::Preferences *prefs = Inkscape::Preferences::get();
    _canvas_grid->GetStickyZoom()->set_active(prefs->getBool("/options/stickyzoom/value", false));
}

void
SPDesktopWidget::update_zoom()
{
    _statusbar->update_zoom();
}

// ---------------------- Rotation ------------------------

void
SPDesktopWidget::update_rotation()
{
    _statusbar->update_rotate();
}

// --------------- Rulers/Scrollbars/Etc. -----------------

void
SPDesktopWidget::toggle_command_palette() {
    // TODO: Turn into action and remove this function.
    _canvas_grid->ToggleCommandPalette();
}

void
SPDesktopWidget::toggle_rulers()
{
    // TODO: Turn into action and remove this function.
    _canvas_grid->ToggleRulers();
}

void
SPDesktopWidget::toggle_scrollbars()
{
    // TODO: Turn into action and remove this function.
    _canvas_grid->ToggleScrollbars();
}

Gio::ActionMap* SPDesktopWidget::get_action_map() {
    return _window;
}

/*
  Local Variables:
  mode:c++
  c-file-style:"stroustrup"
  c-file-offsets:((innamespace . 0)(inline-open . 0)(case-label . +))
  indent-tabs-mode:nil
  fill-column:99
  End:
*/
// vim: filetype=cpp:expandtab:shiftwidth=4:tabstop=8:softtabstop=4 :
