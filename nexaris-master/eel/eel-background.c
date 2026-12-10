/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*-

   eel-background.c: Object for the background of a widget.

   Copyright (C) 2000 Eazel, Inc.
   Copyright (C) 2012 Jasmine Hassan <jasmine.aura@gmail.com>
   Copyright (C) 2012-2021 The MATE developers

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with this program; if not, write to the
   Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA 02110-1301, USA.

   Authors: Darin Adler <darin@eazel.com>
            Jasmine Hassan <jasmine.aura@gmail.com>
*/

#include <config.h>
#include <gtk/gtk.h>
/* Caja is built without X11: drop GDK_WINDOWING_X11 so no X11 code
 * paths compile and no libX11 symbols are referenced. */
#undef GDK_WINDOWING_X11
#include <gio/gio.h>
#include <math.h>
#include <stdio.h>

/* GTK4: GdkScreen/GdkWindow were removed.  libmate-desktop's GTK4 stub
 * already typedefs GdkScreen -> GdkDisplay and GdkWindow -> GdkSurface
 * (see mate-bg.h), so the remaining code can keep using those names.
 * The X11-only bits below are guarded; GDK_WINDOWING_X11 is defined by
 * gdk/gdkconfig.h when the X11 backend was compiled in. */
#ifdef GDK_WINDOWING_X11
#  include <gdk/x11/gdkx.h>
#  include <cairo-xlib.h>
#  include <X11/Xlib.h>
#endif

#include "eel-background.h"
#include "eel-gdk-extensions.h"
#include "eel-glib-extensions.h"
#include "eel-lib-self-check-functions.h"
/* NOTE: caja-gtk4-compat.h is intentionally NOT included here: it defines
 * its own GdkWindow/GdkPoint types which conflict with the GdkWindow ->
 * GdkSurface alias provided by libmate-desktop's mate-bg.h. */
/* GTK4: eel-canvas.h still includes gtk/gtk-a11y.h (ATK), which is gone
 * in GTK4; it is no longer needed here anyway (the EelCanvas special-case
 * in eel_background_set_up_widget() was removed). */

enum
{
    APPEARANCE_CHANGED,
    SETTINGS_CHANGED,
    RESET,
    LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

struct EelBackgroundPrivate
{
    GtkWidget *widget;
    GtkWidget *front_widget;
    MateBG *bg;
    char *color;

    /* Realized data: */
    cairo_surface_t *bg_surface;
    gboolean unset_root_surface;
    MateBGCrossfade *fade;
    int bg_entire_width;
    int bg_entire_height;
    GdkRGBA default_color;
    gboolean use_base;

    /* Is this background attached to desktop window */
    gboolean is_desktop;
    /* Desktop screen size watcher */
    gulong screen_size_handler;
    /* Desktop monitors configuration watcher */
    gulong screen_monitors_handler;
    /* Can we use common surface for root window and desktop window */
    gboolean use_common_surface;
    guint change_idle_id;

    /* activity status */
    gboolean is_active;
};

static GList *desktop_bg_objects = NULL;

G_DEFINE_TYPE_WITH_PRIVATE (EelBackground, eel_background, G_TYPE_OBJECT)

static void
free_fade (EelBackground *self)
{
    if (self->details->fade != NULL)
    {
        g_object_unref (self->details->fade);
        self->details->fade = NULL;
    }
}

static void
free_background_surface (EelBackground *self)
{
    cairo_surface_t *surface;

    surface = self->details->bg_surface;
    if (surface != NULL)
    {
        /* If we created a root surface and didn't set it as background
           it will live forever, so we need to kill it manually.
           If set as root background it will be killed next time the
           background is changed.
           GTK4 TODO: root-window surfaces only exist on X11; the
           libmate-desktop GTK4 stub never produces one, so this is
           only reachable on an X11 build. */
#ifdef GDK_WINDOWING_X11
        if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()) &&
            cairo_surface_get_type (surface) == CAIRO_SURFACE_TYPE_XLIB &&
            (self->details->unset_root_surface))
        {
            XKillClient (cairo_xlib_surface_get_display (surface),
                         cairo_xlib_surface_get_drawable (surface));
        }
#endif
        cairo_surface_destroy (surface);
        self->details->bg_surface = NULL;
    }
}

static void
eel_background_finalize (GObject *object)
{
    EelBackground *self = EEL_BACKGROUND (object);

    g_free (self->details->color);

    if (self->details->bg != NULL) {
        g_object_unref (G_OBJECT (self->details->bg));
        self->details->bg = NULL;
    }

    free_background_surface (self);
    free_fade (self);

    if (self->details->is_desktop)
    {
        desktop_bg_objects = g_list_remove (desktop_bg_objects,
                                            G_OBJECT (self));
    }

    G_OBJECT_CLASS (eel_background_parent_class)->finalize (object);
}

static void
eel_background_unrealize (EelBackground *self)
{
    free_background_surface (self);

    self->details->bg_entire_width = 0;
    self->details->bg_entire_height = 0;
    self->details->default_color.red = 1.0;
    self->details->default_color.green = 1.0;
    self->details->default_color.blue = 1.0;
    self->details->default_color.alpha = 1.0;
}

#define CLAMP_COLOR(v) (CLAMP ((v), 0, 1))
#define SATURATE(v) ((1.0 - saturation) * intensity + saturation * (v))

static void
make_color_inactive (EelBackground *self,
                     GdkRGBA       *color)
{
    if (!self->details->is_active) {
        double intensity, saturation;

        saturation = 0.7;
        intensity = color->red * 0.30 + color->green * 0.59 + color->blue * 0.11;
        color->red = SATURATE (color->red);
        color->green = SATURATE (color->green);
        color->blue = SATURATE (color->blue);

        if (intensity > 0.5)
        {
           color->red *= 0.9;
           color->green *= 0.9;
           color->blue *= 0.9;
        }
        else
        {
           color->red *= 1.25;
           color->green *= 1.25;
           color->blue *= 1.25;
        }

        color->red = CLAMP_COLOR (color->red);
        color->green = CLAMP_COLOR (color->green);
        color->blue = CLAMP_COLOR (color->blue);
    }
}

gchar *
eel_bg_get_desktop_color (EelBackground *self)
{
    MateBGColorType type;
    GdkRGBA    primary, secondary;
    char      *start_color, *color_spec;
    gboolean   use_gradient = TRUE;
    gboolean   is_horizontal = FALSE;

    mate_bg_get_color (self->details->bg, &type, &primary, &secondary);

    if (type == MATE_BG_COLOR_V_GRADIENT)
    {
        is_horizontal = FALSE;
    }
    else if (type == MATE_BG_COLOR_H_GRADIENT)
    {
        is_horizontal = TRUE;
    }
    else	/* implicit (type == MATE_BG_COLOR_SOLID) */
    {
        use_gradient = FALSE;
    }

    start_color = eel_gdk_rgb_to_color_spec (eel_gdk_rgba_to_rgb (&primary));

    if (use_gradient)
    {
        char *end_color;

        end_color  = eel_gdk_rgb_to_color_spec (eel_gdk_rgba_to_rgb (&secondary));
        color_spec = eel_gradient_new (start_color, end_color, is_horizontal);
        g_free (end_color);
    }
    else
    {
        color_spec = g_strdup (start_color);
    }
    g_free (start_color);

    return color_spec;
}

static void
set_image_properties (EelBackground *self)
{
    GdkRGBA c;

    if (self->details->is_desktop && !self->details->color)
        self->details->color = eel_bg_get_desktop_color (self);

    if (!self->details->color)
    {
        c = self->details->default_color;
        make_color_inactive (self, &c);
        mate_bg_set_color (self->details->bg, MATE_BG_COLOR_SOLID, &c, NULL);
    }
    else if (!eel_gradient_is_gradient (self->details->color))
    {
        eel_gdk_rgba_parse_with_white_default (&c, self->details->color);
        make_color_inactive (self, &c);
        mate_bg_set_color (self->details->bg, MATE_BG_COLOR_SOLID, &c, NULL);
    }
    else
    {
        GdkRGBA c1, c2;
        char *spec;

        spec = eel_gradient_get_start_color_spec (self->details->color);
        eel_gdk_rgba_parse_with_white_default (&c1, spec);
        make_color_inactive (self, &c1);
        g_free (spec);

        spec = eel_gradient_get_end_color_spec (self->details->color);
        eel_gdk_rgba_parse_with_white_default (&c2, spec);
        make_color_inactive (self, &c2);
        g_free (spec);

        if (eel_gradient_is_horizontal (self->details->color)) {
            mate_bg_set_color (self->details->bg, MATE_BG_COLOR_H_GRADIENT, &c1, &c2);
        } else {
            mate_bg_set_color (self->details->bg, MATE_BG_COLOR_V_GRADIENT, &c1, &c2);
        }
    }
}

gchar *
eel_background_get_color (EelBackground *self)
{
    g_return_val_if_fail (EEL_IS_BACKGROUND (self), NULL);

    return g_strdup (self->details->color);
}

/* @color: color or gradient to set */
void
eel_background_set_color (EelBackground *self,
                          const gchar   *color)
{
    if (g_strcmp0 (self->details->color, color) != 0)
    {
        g_free (self->details->color);
        self->details->color = g_strdup (color);

        set_image_properties (self);
    }
}

/* Use style->base as the default color instead of bg */
void
eel_background_set_use_base (EelBackground *self,
                             gboolean       use_base)
{
    self->details->use_base = use_base;
}

/* GTK4: gdk_display_get_monitor() is gone; monitors are a GListModel. */
static GdkMonitor *
eel_background_get_monitor_at_index (GdkDisplay *display, guint index)
{
    GListModel *monitors = gdk_display_get_monitors (display);
    GdkMonitor *monitor = NULL;

    if (monitors != NULL && G_IS_LIST_MODEL (monitors) &&
        index < g_list_model_get_n_items (monitors))
        monitor = g_list_model_get_item (monitors, index);

    return monitor;
}

/* GTK4: there is no per-widget GdkWindow anymore; a widget's pixels live
 * on the GdkSurface of its GtkNative ancestor. */
static GdkSurface *
eel_background_get_widget_surface (GtkWidget *widget)
{
    GtkNative *native;

    if (widget == NULL || !gtk_widget_get_realized (widget))
        return NULL;

    native = gtk_widget_get_native (widget);
    if (native == NULL)
        return NULL;

    return gtk_native_get_surface (native);
}

static void
drawable_get_adjusted_size (EelBackground *self,
                            int		  *width,
                            int	          *height)
{
    if (self->details->is_desktop)
    {
        GdkDisplay *display = gtk_widget_get_display (self->details->widget);
#ifdef GDK_WINDOWING_X11
        if (GDK_IS_X11_DISPLAY (display))
        {
               Display *xdisplay = gdk_x11_display_get_xdisplay (display);
               int xscreen = XDefaultScreen (xdisplay);
               int scale = gtk_widget_get_scale_factor (self->details->widget);
               *width = DisplayWidth (xdisplay, xscreen) / scale;
               *height = DisplayHeight (xdisplay, xscreen) / scale;
               return;
        }
#endif
        {
            /* GTK4 TODO: gdk_monitor_get_workarea() is gone; use the
             * monitor geometry as an approximation of the workarea. */
            GdkSurface *surface;
            GdkMonitor *monitor = NULL;
            GdkRectangle geom = { 0, 0, 0, 0 };

            surface = eel_background_get_widget_surface (self->details->widget);
            if (surface != NULL)
            {
                /* transfer-none */
                monitor = gdk_display_get_monitor_at_surface (display, surface);
                if (monitor != NULL)
                    gdk_monitor_get_geometry (monitor, &geom);
            }
            if (monitor == NULL)
            {
                /* transfer-full: unref after use */
                monitor = eel_background_get_monitor_at_index (display, 0);
                if (monitor != NULL)
                {
                    gdk_monitor_get_geometry (monitor, &geom);
                    g_object_unref (monitor);
                }
            }

            /* Fall back to the widget surface size: for the desktop
             * layer surface this is the full output, which is exactly
             * the area the background must cover. This also covers
             * compositors/displays where the monitor list is empty. */
            if (geom.width <= 0 || geom.height <= 0)
            {
                if (surface != NULL)
                {
                    geom.width = gdk_surface_get_width (surface);
                    geom.height = gdk_surface_get_height (surface);
                }
            }

            *width = geom.width;
            *height = geom.height;
        }
    }
    else
    {
        GdkSurface *surface;
        surface = eel_background_get_widget_surface (self->details->widget);
        if (surface != NULL)
        {
            *width = gdk_surface_get_width (surface);
            *height = gdk_surface_get_height (surface);
        }
        else
        {
            /* GTK4: gtk_widget_get_size() takes an orientation and returns
             * one dimension; GtkAllocation is gone. */
            *width = gtk_widget_get_size (self->details->widget,
                                          GTK_ORIENTATION_HORIZONTAL);
            *height = gtk_widget_get_size (self->details->widget,
                                           GTK_ORIENTATION_VERTICAL);
        }
    }
}

static gboolean
eel_background_ensure_realized (EelBackground *self)
{
    int width, height;
    GdkWindow *window;
    GtkStyleContext *style;

    /* Set the default color */
    style = gtk_widget_get_style_context (self->details->widget);
    gtk_style_context_save (style);
    gtk_style_context_set_state (style, GTK_STATE_FLAG_NORMAL);
    if (self->details->use_base) {
        /* GTK4: GTK_STYLE_CLASS_VIEW is gone; classes are plain strings. */
        gtk_style_context_add_class (style, "view");
    }

    /* GTK4 TODO: GTK_STYLE_PROPERTY_BACKGROUND_COLOR /
     * gtk_style_context_get() are gone, and there is no public API to
     * resolve a widget's CSS background-color.  Until a proper lookup is
     * ported, fall back to white (the old default for most themes). */
    self->details->default_color.red = 1.0;
    self->details->default_color.green = 1.0;
    self->details->default_color.blue = 1.0;
    self->details->default_color.alpha = 1.0;

    gtk_style_context_restore (style);

    /* If the window size is the same as last time, don't update */
    drawable_get_adjusted_size (self, &width, &height);
    if (width == self->details->bg_entire_width &&
        height == self->details->bg_entire_height)
    {
        return FALSE;
    }

    free_background_surface (self);

    set_image_properties (self);

    window = eel_background_get_widget_surface (self->details->widget);
    self->details->bg_surface = mate_bg_create_surface (self->details->bg,
        						/* window is a GdkSurface (GdkWindow alias) */
        						(GdkWindow *) window, width, height,
        						self->details->is_desktop);
    self->details->unset_root_surface = self->details->is_desktop;

    self->details->bg_entire_width = width;
    self->details->bg_entire_height = height;

    return TRUE;
}

void
eel_background_draw (GtkWidget *widget,
                     cairo_t   *cr)
{
    EelBackground *self = eel_get_widget_background (widget);
    GdkRGBA color;
    int width, height;

    if (self->details->fade != NULL &&
        mate_bg_crossfade_is_started (self->details->fade))
    {
        return;
    }

    drawable_get_adjusted_size (self, &width, &height);

    eel_background_ensure_realized (self);
    color = self->details->default_color;
    make_color_inactive (self, &color);

    cairo_save (cr);

    if (self->details->bg_surface != NULL)
    {
        cairo_set_source_surface (cr, self->details->bg_surface, 0, 0);
        cairo_pattern_set_extend (cairo_get_source (cr), CAIRO_EXTEND_REPEAT);
    } else {
        gdk_cairo_set_source_rgba (cr, &color);
    }

    cairo_rectangle (cr, 0, 0, width, height);
    cairo_fill (cr);

    cairo_restore (cr);
}

static void
set_root_surface (EelBackground *self,
                  GdkWindow     *window,
                  GdkScreen     *screen)
{
    eel_background_ensure_realized (self);
    /* GTK4: GdkScreen is GdkDisplay (libmate-desktop compat typedef) */
    GdkDisplay *display = (GdkDisplay *) screen;

    if (self->details->use_common_surface) {
        self->details->unset_root_surface = FALSE;
    } else {
        int width, height;
        drawable_get_adjusted_size (self, &width, &height);
#ifdef GDK_WINDOWING_X11
        if ((GDK_IS_X11_DISPLAY (display)) && (self->details->bg_surface == NULL))
            self->details->bg_surface = mate_bg_create_surface (self->details->bg, window,
                                                                width, height, TRUE);
#endif
    }
#ifdef GDK_WINDOWING_X11
    if ((GDK_IS_X11_DISPLAY (display)) && (self->details->bg_surface != NULL))
        mate_bg_set_surface_as_root (screen, self->details->bg_surface);
#endif
}

static void
init_fade (EelBackground *self)
{
    GSettings *mate_background_preferences;
    GtkWidget *widget = self->details->widget;
    gboolean do_fade;

    if (!self->details->is_desktop || widget == NULL || !gtk_widget_get_realized (widget)) {
        return;
    }

    mate_background_preferences = g_settings_new ("org.mate.background");
    do_fade = g_settings_get_boolean (mate_background_preferences,
                                      MATE_BG_KEY_BACKGROUND_FADE);
    g_object_unref (mate_background_preferences);

    if (!do_fade) {
    	return;
    }

    if (self->details->fade == NULL)
    {
        int width, height;

        /* If this was the result of a screen size change,
         * we don't want to crossfade
         */
        drawable_get_adjusted_size (self, &width, &height);
        if (width == self->details->bg_entire_width &&
            height == self->details->bg_entire_height)
        {
            self->details->fade = mate_bg_crossfade_new (width, height);
            g_signal_connect_swapped (self->details->fade,
                                      "finished",
                                      G_CALLBACK (free_fade),
                                      self);
        }
    }

    if (self->details->fade != NULL && !mate_bg_crossfade_is_started (self->details->fade))
    {
        if (self->details->bg_surface == NULL)
        {
            cairo_surface_t *start_surface;
            /* GTK4: GdkScreen -> GdkDisplay */
            start_surface = mate_bg_get_surface_from_root (
                (GdkScreen *) gtk_widget_get_display (widget));
            mate_bg_crossfade_set_start_surface (self->details->fade, start_surface);
            cairo_surface_destroy (start_surface);
        }
        else
        {
            mate_bg_crossfade_set_start_surface (self->details->fade, self->details->bg_surface);
        }
    }
}

static void
on_fade_finished (MateBGCrossfade *fade,
                  GdkWindow       *window,
		  gpointer         user_data)
{
    EelBackground *self = EEL_BACKGROUND (user_data);

    /* GTK4: the crossfade "finished" signal carries a GdkSurface (GdkWindow
     * alias) instead of a GdkWindow; recover the display from it. */
    GdkDisplay *display = gdk_surface_get_display ((GdkSurface *) window);
    set_root_surface (self, window,
                      (GdkScreen *) display);
}

static gboolean
fade_to_surface (EelBackground   *self,
                 GtkWidget       *widget,
                 cairo_surface_t *surface)
{
    if (self->details->fade == NULL ||
        !mate_bg_crossfade_set_end_surface (self->details->fade, surface))
    {
        return FALSE;
    }

    if (!mate_bg_crossfade_is_started (self->details->fade))
    {
        mate_bg_crossfade_start_widget (self->details->fade, widget);

        if (self->details->is_desktop)
        {
            g_signal_connect (self->details->fade,
                              "finished",
                              G_CALLBACK (on_fade_finished), self);
        }
    }

    return mate_bg_crossfade_is_started (self->details->fade);
}

static void
eel_background_set_up_widget (EelBackground *self)
{
    GtkWidget *widget = self->details->widget;

    gboolean in_fade = FALSE;

    if (!gtk_widget_get_realized (widget))
        return;

    eel_background_ensure_realized (self);

    if (self->details->bg_surface == NULL)
        return;

    gtk_widget_queue_draw (widget);

    if (self->details->fade != NULL)
        in_fade = fade_to_surface (self, widget, self->details->bg_surface);

    if (!in_fade)
    {
        GdkWindow *window;

        /* GTK4: GtkLayout::get_bin_window is gone.  Draw the background
         * on the widget's own surface like any other widget; the EelCanvas
         * port (handled separately) can revisit this if it still needs a
         * dedicated bin window concept. */
        window = (GdkWindow *) eel_background_get_widget_surface (widget);

        if (self->details->is_desktop)
        {
            set_root_surface (self, window,
                              (GdkScreen *) gtk_widget_get_display (widget));
        }
    }
}

static gboolean
background_changed_cb (EelBackground *self)
{
    if (self->details->change_idle_id == 0) {
        return FALSE;
    }
    self->details->change_idle_id = 0;

    eel_background_unrealize (self);
    eel_background_set_up_widget (self);

    return FALSE;
}

static void
widget_queue_background_change (GtkWidget *widget,
                                gpointer   user_data)
{
    EelBackground *self = EEL_BACKGROUND (user_data);

    if (self->details->change_idle_id != 0)
    {
        g_source_remove (self->details->change_idle_id);
    }

    self->details->change_idle_id =
          g_idle_add ((GSourceFunc) background_changed_cb, self);
}

static void
eel_background_changed (MateBG *bg,
                        gpointer user_data)
{
    EelBackground *self = EEL_BACKGROUND (user_data);

    init_fade (self);
    g_signal_emit (G_OBJECT (self), signals[APPEARANCE_CHANGED], 0);
}

static void
eel_background_transitioned (MateBG *bg, gpointer user_data)
{
    EelBackground *self = EEL_BACKGROUND (user_data);

    free_fade (self);
    g_signal_emit (G_OBJECT (self), signals[APPEARANCE_CHANGED], 0);
}

/* GTK4: GdkScreen is gone; these callbacks now run on GdkDisplay
 * (the libmate-desktop GdkScreen typedef makes the signatures compatible). */
static void
screen_size_changed (GdkScreen *screen, EelBackground *background)
{
    int w, h;

    drawable_get_adjusted_size (background, &w, &h);
    if (w != background->details->bg_entire_width ||
        h != background->details->bg_entire_height)
    {
        g_signal_emit (background, signals[APPEARANCE_CHANGED], 0);
    }
}

static void
screen_monitors_changed (GdkScreen *screen, EelBackground *background)
{
    g_signal_emit (background, signals[APPEARANCE_CHANGED], 0);
}

static void
widget_realized_setup (GtkWidget     *widget,
                       EelBackground *self)
{
    if (!self->details->is_desktop) {
        return;
    }

    /* GTK4: gtk_widget_get_screen() is gone; widgets belong to a
     * GdkDisplay directly. */
    GdkDisplay *display = gtk_widget_get_display (widget);

    if (self->details->screen_size_handler > 0)
    {
        g_signal_handler_disconnect ((GObject *) display,
                                     self->details->screen_size_handler);
    }
    /* GTK4 TODO: GdkDisplay has no "size_changed" signal anymore; there is
     * no direct equivalent.  Screen-size changes are picked up via
     * "monitors-changed" below and widget resize handling. */
    self->details->screen_size_handler = 0;

    if (self->details->screen_monitors_handler > 0)
    {
        g_signal_handler_disconnect ((GObject *) display,
                                     self->details->screen_monitors_handler);
    }
    /* GTK4: GdkDisplay has no "monitors-changed" signal; the monitors
     * GListModel emits "items-changed" instead. */
    {
        GListModel *monitors = gdk_display_get_monitors (display);
        if (monitors != NULL)
        {
            self->details->screen_monitors_handler =
                g_signal_connect (monitors, "items-changed",
                                  G_CALLBACK (screen_monitors_changed), self);
        }
        else
        {
            self->details->screen_monitors_handler = 0;
        }
    }

#ifdef GDK_WINDOWING_X11
    if (GDK_IS_X11_DISPLAY (display))
    {
        /* GTK4 TODO: comparing root-window and widget visuals is not
         * meaningful anymore (no per-widget visuals).  Keep the common
         * surface disabled for now. */
        self->details->use_common_surface = FALSE;
    }
    else    /*Wayland is always composited but never has a root window*/
#endif
    {
        self->details->use_common_surface = FALSE;
    }
    init_fade (self);
}

static void
widget_realize_cb (GtkWidget *widget,
                   gpointer   user_data)
{
    EelBackground *self = EEL_BACKGROUND (user_data);

    widget_realized_setup (widget, self);

    eel_background_set_up_widget (self);
}

static void
widget_unrealize_cb (GtkWidget *widget,
                     gpointer   user_data)
{
    EelBackground *self = EEL_BACKGROUND (user_data);

    GdkDisplay *display = gtk_widget_get_display (GTK_WIDGET (widget));

    if (self->details->screen_size_handler > 0) {
        g_signal_handler_disconnect (display,
                                     self->details->screen_size_handler);
        self->details->screen_size_handler = 0;
    }

    if (self->details->screen_monitors_handler > 0) {
        /* The handler lives on the monitors GListModel, not the display. */
        GListModel *monitors = gdk_display_get_monitors (display);
        if (monitors != NULL)
            g_signal_handler_disconnect (monitors,
                                         self->details->screen_monitors_handler);
        self->details->screen_monitors_handler = 0;
    }

    self->details->use_common_surface = FALSE;
}

/* GTK4: GtkWidget has no "destroy" signal anymore.  Use a weak
 * reference notify instead so we learn when the widget is finalized. */
static void
widget_destroyed_weak_notify (gpointer data,
                              GObject *where_the_object_was)
{
    EelBackground *self = EEL_BACKGROUND (data);

    if (self->details->change_idle_id != 0) {
        g_source_remove (self->details->change_idle_id);
        self->details->change_idle_id = 0;
    }

    free_fade (self);

    self->details->widget = NULL;
    self->details->front_widget = NULL;
}

/* Callback used when the style of a widget changes.  We have to regenerate its
 * EelBackgroundStyle so that it will match the chosen GTK+ theme.
 *
 * GTK4 TODO: the "style-updated" signal no longer exists; CSS changes are
 * applied differently.  Kept for reference until an equivalent hook
 * (e.g. style class / state notify) is chosen. */
static void
widget_style_updated_cb (GtkWidget *widget,
                         gpointer   user_data)
{
    widget_queue_background_change (widget, user_data);
}

/* Gets the background attached to a widget.

   If the widget doesn't already have a EelBackground object,
   this will create one. To change the widget's background, you can
   just call eel_background methods on the widget.

   You need to call eel_background_draw() from your draw event handler to
   draw the background.

   Later, we might want a call to find out if we already have a background,
   or a way to share the same background among multiple widgets; both would
   be straightforward.
*/
EelBackground *
eel_get_widget_background (GtkWidget *widget)
{
    EelBackground *self;
    gpointer data;
    GList *l;

    g_return_val_if_fail (GTK_IS_WIDGET (widget), NULL);

    /* Check for an existing background. */
    data = g_object_get_data (G_OBJECT (widget), "eel_background");
    if (data != NULL)
    {
        g_assert (EEL_IS_BACKGROUND (data));
        return data;
    }

    /* Check for an existing desktop window background. */
    for (l = desktop_bg_objects; l != NULL; l = l->next)
    {
        g_assert (EEL_IS_BACKGROUND (l->data));
        self = EEL_BACKGROUND (l->data);
        if (widget == self->details->widget)
        {
            return self;
        }
    }

    self = eel_background_new ();
    self->details->widget = widget;
    self->details->front_widget = widget;

    /* Store the background in the widget's data. */
    g_object_set_data_full (G_OBJECT (widget), "eel_background",
                            self, g_object_unref);

    /* GTK4: no "destroy"/"style-updated" signals on GtkWidget; watch for
     * finalization with a weak reference instead. */
    g_object_weak_ref (G_OBJECT (widget),
                       (GWeakNotify) widget_destroyed_weak_notify, self);
    g_signal_connect_object (widget, "realize",
                             G_CALLBACK (widget_realize_cb), self, 0);
    g_signal_connect_object (widget, "unrealize",
                             G_CALLBACK (widget_unrealize_cb), self, 0);

    /* Arrange to get the signal whenever the background changes. */
    g_signal_connect_object (self, "appearance_changed",
                             G_CALLBACK (widget_queue_background_change),
                             widget, G_CONNECT_SWAPPED);
    widget_queue_background_change (widget, self);

    return self;
}

static void
eel_background_class_init (EelBackgroundClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS (klass);

    signals[APPEARANCE_CHANGED] =
        g_signal_new ("appearance_changed", G_TYPE_FROM_CLASS (object_class),
                      G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE,
                      G_STRUCT_OFFSET (EelBackgroundClass, appearance_changed),
                      NULL, NULL, g_cclosure_marshal_VOID__VOID, G_TYPE_NONE, 0);

    signals[SETTINGS_CHANGED] =
        g_signal_new ("settings_changed", G_TYPE_FROM_CLASS (object_class),
                      G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE,
                      G_STRUCT_OFFSET (EelBackgroundClass, settings_changed),
                      NULL, NULL, g_cclosure_marshal_VOID__INT, G_TYPE_NONE, 1, G_TYPE_INT);

    signals[RESET] =
        g_signal_new ("reset", G_TYPE_FROM_CLASS (object_class),
                      G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE,
                      G_STRUCT_OFFSET (EelBackgroundClass, reset),
                      NULL, NULL, g_cclosure_marshal_VOID__VOID, G_TYPE_NONE, 0);

    object_class->finalize = eel_background_finalize;
}

static void
eel_background_init (EelBackground *self)
{
    self->details = eel_background_get_instance_private(self);

    self->details->bg = mate_bg_new ();
    self->details->default_color.red = 1.0;
    self->details->default_color.green = 1.0;
    self->details->default_color.blue = 1.0;
    self->details->default_color.alpha = 1.0;
    self->details->is_active = TRUE;

    g_signal_connect (self->details->bg, "changed",
                      G_CALLBACK (eel_background_changed), self);
    g_signal_connect (self->details->bg, "transitioned",
                      G_CALLBACK (eel_background_transitioned), self);

}

/**
 * eel_background_is_set:
 *
 * Check whether the background's color or image has been set.
 */
gboolean
eel_background_is_set (EelBackground *self)
{
    g_assert (EEL_IS_BACKGROUND (self));

    return self->details->color != NULL ||
           mate_bg_get_filename (self->details->bg) != NULL;
}

/**
 * eel_background_reset:
 *
 * Emit the reset signal to forget any color or image that has been
 * set previously.
 */
void
eel_background_reset (EelBackground *self)
{
    g_return_if_fail (EEL_IS_BACKGROUND (self));

    g_signal_emit (self, signals[RESET], 0);
}

void
eel_background_set_desktop (EelBackground *self,
                            gboolean       is_desktop)
{
    self->details->is_desktop = is_desktop;

    if (is_desktop)
    {
        /* GTK4: gtk_widget_get_toplevel() is gone; find the toplevel
         * window ancestor directly. */
        self->details->widget =
          gtk_widget_get_ancestor (self->details->front_widget,
                                   GTK_TYPE_WINDOW);

        desktop_bg_objects = g_list_prepend (desktop_bg_objects,
                                             G_OBJECT (self));

        if (gtk_widget_get_realized (self->details->widget))
        {
            widget_realized_setup (self->details->widget, self);
        }
    }
    else
    {
        desktop_bg_objects = g_list_remove (desktop_bg_objects,
                                            G_OBJECT (self));
        self->details->widget = self->details->front_widget;
    }
}

gboolean
eel_background_is_desktop (EelBackground *self)
{
    return self->details->is_desktop;
}

void
eel_background_set_active (EelBackground *self,
                           gboolean is_active)
{
    if (self->details->is_active != is_active)
    {
        self->details->is_active = is_active;
        set_image_properties (self);
        gtk_widget_queue_draw (self->details->widget);
    }
}

/* determine if a background is darker or lighter than average, to help clients know what
   colors to draw on top with */
gboolean
eel_background_is_dark (EelBackground *self)
{
    GdkRectangle rect;

    /* only check for the background on the 0th monitor */
    /* GTK4: GdkScreen is gone; query the display's first monitor. */
    GdkDisplay *display = gdk_display_get_default ();
    GdkMonitor *monitor = eel_background_get_monitor_at_index (display, 0);
    gdk_monitor_get_geometry (monitor, &rect);

    return mate_bg_is_dark (self->details->bg, rect.width, rect.height);
}

gchar *
eel_background_get_image_uri (EelBackground *self)
{
    g_return_val_if_fail (EEL_IS_BACKGROUND (self), NULL);

    const gchar *filename = mate_bg_get_filename (self->details->bg);

    if (filename) {
        return g_filename_to_uri (filename, NULL, NULL);
    }
    return NULL;
}

static void
eel_bg_set_image_uri_helper (EelBackground *self,
                             const gchar   *image_uri,
                             gboolean       emit_signal)
{
    gchar *filename;

    if (image_uri != NULL) {
        filename = g_filename_from_uri (image_uri, NULL, NULL);
    } else {
        filename = g_strdup ("");    /* GSettings expects a string, not NULL */
    }

    mate_bg_set_filename (self->details->bg, filename);
    g_free (filename);

    if (emit_signal)
        g_signal_emit (self, signals[SETTINGS_CHANGED], 0, GDK_ACTION_COPY);

    set_image_properties (self);
}

/* Use this function to set an image only (no color).
 * Also, to unset an image, use: eel_bg_set_image_uri (background, NULL)
 */
void
eel_background_set_image_uri (EelBackground *self,
                      const gchar   *image_uri)
{
    eel_bg_set_image_uri_helper (self, image_uri, TRUE);
}

/* Use this fn to set both the image and color and avoid flash. The color isn't
 * changed till after the image is done loading, that way if an update occurs
 * before then, it will use the old color and image.
 */
static void
eel_bg_set_image_uri_and_color (EelBackground *self,
                                GdkDragAction  action,
                                const gchar   *image_uri,
                                const gchar   *color)
{
    if (self->details->is_desktop &&
        !mate_bg_get_draw_background (self->details->bg))
    {
        mate_bg_set_draw_background (self->details->bg, TRUE);
    }

    eel_bg_set_image_uri_helper (self, image_uri, FALSE);
    eel_background_set_color (self, color);

    /* We always emit, even if the color didn't change, because the image change
       relies on us doing it here. */
    g_signal_emit (self, signals[SETTINGS_CHANGED], 0, action);
}

void
eel_bg_set_placement (EelBackground   *self,
		      MateBGPlacement  placement)
{
    if (self->details->bg)
        mate_bg_set_placement (self->details->bg,
        		       placement);
}

void
eel_bg_save_to_gsettings (EelBackground *self,
			  GSettings     *settings)
{
    if (self->details->bg)
        mate_bg_save_to_gsettings (self->details->bg,
        			   settings);
}

void
eel_bg_load_from_gsettings (EelBackground *self,
			    GSettings     *settings)
{
    char *picture_filename;

    picture_filename = g_settings_get_string (settings,
                                              MATE_BG_KEY_PICTURE_FILENAME);
    if ((*picture_filename != '\0') &&
        !g_file_test (picture_filename, G_FILE_TEST_EXISTS))
    {
        *picture_filename = '\0';
        g_settings_set_string (settings,
                               MATE_BG_KEY_PICTURE_FILENAME,
                               picture_filename);
    }
    g_free (picture_filename);

    if (self->details->bg)
        mate_bg_load_from_gsettings (self->details->bg,
        			     settings);
}

void
eel_bg_load_from_system_gsettings (EelBackground *self,
				   GSettings     *settings,
				   gboolean       apply)
{
    if (self->details->bg)
        mate_bg_load_from_system_gsettings (self->details->bg,
        				    settings,
        				    apply);
}

/* handle dropped images */
void
eel_background_set_dropped_image (EelBackground *self,
                                  GdkDragAction  action,
                                  const gchar   *image_uri)
{
    /* Currently, we only support tiled images. So we set the placement. */
    mate_bg_set_placement (self->details->bg, MATE_BG_PLACEMENT_TILED);

    eel_bg_set_image_uri_and_color (self, action, image_uri, NULL);
}

/* GTK4 TODO: GtkSelectionData was removed; drag & drop payloads now arrive
 * as GdkContentProvider via GtkDropController.  Until the src/ DnD code is
 * ported, interpret the payload using the GTK3 GtkSelectionData struct
 * layout so existing callers keep working.  The color payload is 8 bytes:
 * three guint16 RGB channels in the selection's own format. */
typedef struct
{
    /* GTK4: GdkAtom is gone; these fields are never dereferenced, they
     * only preserve the GTK3 GtkSelectionData layout/offsets. */
    guint          selection;
    guint          target;
    guint          type;
    gint           format;
    const guchar  *data;
    gint           length;
    GdkDisplay    *display;
} EelLegacySelectionData;

/* handle dropped colors */
void
eel_background_set_dropped_color (EelBackground *self,
                                  GtkWidget     *widget,
                                  GdkDragAction  action,
                                  int            drop_location_x,
                                  int            drop_location_y,
                                  gconstpointer  selection_data)
{
    guint16 *channels;
    char *color_spec, *gradient_spec;
    char *new_gradient_spec;
    int left_border, right_border, top_border, bottom_border;
    int allocation_width, allocation_height;
    const EelLegacySelectionData *legacy_data = selection_data;

    g_return_if_fail (EEL_IS_BACKGROUND (self));
    g_return_if_fail (GTK_IS_WIDGET (widget));
    g_return_if_fail (selection_data != NULL);

    /* Convert the selection data into a color spec. */
    if (legacy_data->length != 8 ||
            legacy_data->format != 16)
    {
        g_warning ("received invalid color data");
        return;
    }
    channels = (guint16 *) legacy_data->data;
    color_spec = g_strdup_printf ("#%02X%02X%02X",
                                  channels[0] >> 8,
                                  channels[1] >> 8,
                                  channels[2] >> 8);

    /* Figure out if the color was dropped close enough to an edge to create a gradient.
       For the moment, this is hard-wired, but later the widget will have to have some
       say in where the borders are.
    */
    allocation_width = gtk_widget_get_size (widget, GTK_ORIENTATION_HORIZONTAL);
    allocation_height = gtk_widget_get_size (widget, GTK_ORIENTATION_VERTICAL);
    left_border = 32;
    right_border = allocation_width - 32;
    top_border = 32;
    bottom_border = allocation_height - 32;

    /* If a custom background color isn't set, get the GtkStyleContext's bg color. */

    if (!self->details->color)
    {

        /* GTK4 TODO: see eel_background_ensure_realized() - no public
         * API to resolve CSS background-color; fall back to white. */
        gradient_spec = g_strdup ("white");

    }
    else
    {
        gradient_spec = g_strdup (self->details->color);
    }

    if (drop_location_x < left_border && drop_location_x <= right_border)
    {
        new_gradient_spec = eel_gradient_set_left_color_spec (gradient_spec, color_spec);
    }
    else if (drop_location_x >= left_border && drop_location_x > right_border)
    {
        new_gradient_spec = eel_gradient_set_right_color_spec (gradient_spec, color_spec);
    }
    else if (drop_location_y < top_border && drop_location_y <= bottom_border)
    {
        new_gradient_spec = eel_gradient_set_top_color_spec (gradient_spec, color_spec);
    }
    else if (drop_location_y >= top_border && drop_location_y > bottom_border)
    {
        new_gradient_spec = eel_gradient_set_bottom_color_spec (gradient_spec, color_spec);
    }
    else
    {
        new_gradient_spec = g_strdup (color_spec);
    }

    g_free (color_spec);
    g_free (gradient_spec);

    eel_bg_set_image_uri_and_color (self, action, NULL, new_gradient_spec);

    g_free (new_gradient_spec);
}

EelBackground *
eel_background_new (void)
{
    return EEL_BACKGROUND (g_object_new (EEL_TYPE_BACKGROUND, NULL));
}

/*
 * self check code
 */

#if !defined (EEL_OMIT_SELF_CHECK)

void
eel_self_check_background (void)
{
    EelBackground *self = eel_background_new ();

    eel_background_set_color (self, NULL);
    eel_background_set_color (self, "");
    eel_background_set_color (self, "red");
    eel_background_set_color (self, "red-blue");
    eel_background_set_color (self, "red-blue:h");

    g_object_ref_sink (self);
    g_object_unref (self);
}

#endif
