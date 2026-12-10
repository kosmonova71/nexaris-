/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * On-screen-display (OSD) window for mate-settings-daemon's plugins
 *
 * Copyright (C) 2006-2007 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2009 Novell, Inc
 * Copyright (C) 2012-2021 MATE Developers
 *
 * Authors:
 *   William Jon McCann <mccann@jhu.edu>
 *   Federico Mena-Quintero <federico@novell.com>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be
 * useful, but WITHOUT ANY WARRANTY; without even the implied
 * warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 * PURPOSE.  See the GNU Lesser General Public License for more
 * details.
 *
 * You should have received a copy of the GNU Lesser General
 * Public License along with this program; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <glib.h>
#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <gdk/gdk.h>

#include "msd-osd-window.h"

#define DIALOG_TIMEOUT 2000     /* dialog timeout in ms */
#define DIALOG_FADE_TIMEOUT 1500 /* timeout before fade starts */
#define FADE_TIMEOUT 10        /* timeout in ms between each frame of the fade */

#define BG_ALPHA 0.75

struct MsdOsdWindowPrivate
{
        guint                    is_composited : 1;
        guint                    hide_timeout_id;
        guint                    fade_timeout_id;
        double                   fade_out_alpha;
        gint                     scale_factor;
};

enum {
        DRAW_WHEN_COMPOSITED,
        LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE_WITH_PRIVATE (MsdOsdWindow, msd_osd_window, GTK_TYPE_WINDOW)

static gboolean
fade_timeout (MsdOsdWindow *window)
{
        if (window->priv->fade_out_alpha <= 0.0) {
                gtk_widget_set_visible (GTK_WIDGET (window), FALSE);

                /* Reset it for the next time */
                window->priv->fade_out_alpha = 1.0;
                window->priv->fade_timeout_id = 0;

                return FALSE;
        } else {
                window->priv->fade_out_alpha -= 0.10;
                gtk_widget_queue_draw (GTK_WIDGET (window));
        }

        return TRUE;
}

static gboolean
hide_timeout (MsdOsdWindow *window)
{
        if (window->priv->is_composited) {
                window->priv->hide_timeout_id = 0;
                window->priv->fade_timeout_id = g_timeout_add (FADE_TIMEOUT,
                                                               (GSourceFunc) fade_timeout,
                                                               window);
        } else {
                gtk_widget_set_visible (GTK_WIDGET (window), FALSE);
        }

        return FALSE;
}

static void
remove_hide_timeout (MsdOsdWindow *window)
{
        if (window->priv->hide_timeout_id != 0) {
                g_source_remove (window->priv->hide_timeout_id);
                window->priv->hide_timeout_id = 0;
        }

        if (window->priv->fade_timeout_id != 0) {
                g_source_remove (window->priv->fade_timeout_id);
                window->priv->fade_timeout_id = 0;
                window->priv->fade_out_alpha = 1.0;
        }
}

static void
add_hide_timeout (MsdOsdWindow *window)
{
        int timeout;

        if (window->priv->is_composited) {
                timeout = DIALOG_FADE_TIMEOUT;
        } else {
                timeout = DIALOG_TIMEOUT;
        }
        window->priv->hide_timeout_id = g_timeout_add (timeout,
                                                       (GSourceFunc) hide_timeout,
                                                       window);
}

static void
msd_osd_window_map_cb (GtkWidget *widget,
                       gpointer   user_data)
{
        MsdOsdWindow *window = MSD_OSD_WINDOW (widget);

        remove_hide_timeout (window);
        add_hide_timeout (window);
}

static void
msd_osd_window_unmap_cb (GtkWidget *widget,
                         gpointer   user_data)
{
        MsdOsdWindow *window = MSD_OSD_WINDOW (widget);

        remove_hide_timeout (window);
}

static void
rounded_rect (cairo_t *cr,
              double   x,
              double   y,
              double   width,
              double   height,
              double   radius)
{
        radius = MIN (radius, MIN (width, height) / 2.0);

        cairo_new_sub_path (cr);
        cairo_arc (cr, x + width - radius, y + radius, radius, -G_PI_2, 0);
        cairo_arc (cr, x + width - radius, y + height - radius, radius, 0, G_PI_2);
        cairo_arc (cr, x + radius, y + height - radius, radius, G_PI_2, G_PI);
        cairo_arc (cr, x + radius, y + radius, radius, G_PI, 3 * G_PI_2);
        cairo_close_path (cr);
}

/* GTK4 snapshot handler.  Everything translucent is drawn into a single
 * cairo node so the fade-out alpha applies uniformly; the child widget is
 * then snapshotted on top, matching the old draw handler's ordering.
 */
static void
msd_osd_window_snapshot (GtkWidget   *widget,
                         GtkSnapshot *snapshot)
{
        MsdOsdWindow *window = MSD_OSD_WINDOW (widget);
        GtkWidget *child;
        int width, height;
        double radius;
        graphene_rect_t bounds;
        cairo_t *cr;

        width = gtk_widget_get_width (widget);
        height = gtk_widget_get_height (widget);

        if (width <= 0 || height <= 0)
                return;

        bounds = GRAPHENE_RECT_INIT (0, 0, width, height);
        radius = 8.0 * window->priv->scale_factor;

        gtk_snapshot_push_opacity (snapshot,
                                   window->priv->is_composited ?
                                   window->priv->fade_out_alpha : 1.0);

        cr = gtk_snapshot_append_cairo (snapshot, &bounds);

        rounded_rect (cr, 0, 0, width, height, radius);

        if (window->priv->is_composited)
        {
                /* translucent rounded background */
                cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, BG_ALPHA);
                cairo_fill_preserve (cr);

                /* let the plugin paint its content (volume bar etc.) */
                g_signal_emit (window, signals[DRAW_WHEN_COMPOSITED], 0, cr);
        }
        else
        {
                /* non-composited: simple frame around the child widgets */
                cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.85);
                cairo_set_line_width (cr, 2.0);
                cairo_stroke (cr);
        }

        gtk_snapshot_pop (snapshot);

        child = gtk_window_get_child (GTK_WINDOW (widget));
        if (child != NULL)
                gtk_widget_snapshot_child (widget, child, snapshot);
}

static GObject *
msd_osd_window_constructor (GType                  type,
                            guint                  n_construct_properties,
                            GObjectConstructParam *construct_params)
{
        GObject *object;

        object = G_OBJECT_CLASS (msd_osd_window_parent_class)->constructor (type, n_construct_properties, construct_params);

        GtkWidget *widget = GTK_WIDGET (object);
        GtkStyleContext *style_context = gtk_widget_get_style_context (widget);
        gtk_style_context_add_class (style_context, "osd");

        return object;
}

static void
msd_osd_window_class_init (MsdOsdWindowClass *klass)
{
        GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
        GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

        gobject_class->constructor = msd_osd_window_constructor;

        widget_class->snapshot = msd_osd_window_snapshot;

        signals[DRAW_WHEN_COMPOSITED] = g_signal_new ("draw-when-composited",
                                                        G_TYPE_FROM_CLASS (gobject_class),
                                                        G_SIGNAL_RUN_FIRST,
                                                        G_STRUCT_OFFSET (MsdOsdWindowClass, draw_when_composited),
                                                        NULL, NULL,
                                                        g_cclosure_marshal_VOID__POINTER,
                                                        G_TYPE_NONE, 1,
                                                        G_TYPE_POINTER);

        gtk_widget_class_set_css_name (widget_class, "MsdOsdWindow");
}

/**
 * msd_osd_window_is_composited:
 * @window: a #MsdOsdWindow
 *
 * Return value: whether the display is composited.
 */
gboolean
msd_osd_window_is_composited (MsdOsdWindow *window)
{
        return window->priv->is_composited;
}

/**
 * msd_osd_window_is_valid:
 * @window: a #MsdOsdWindow
 *
 * Return value: TRUE if the @window's idea of being composited matches the
 * current display and the scale factor has not changed since last draw.
 */
gboolean
msd_osd_window_is_valid (MsdOsdWindow *window)
{
        GdkDisplay *display = gdk_display_get_default ();
        gint scale_factor = gtk_widget_get_scale_factor (GTK_WIDGET (window));

        if (display == NULL)
                return FALSE;

        return gdk_display_is_composited (display) == window->priv->is_composited
            && scale_factor == window->priv->scale_factor;
}

static void
msd_osd_window_init (MsdOsdWindow *window)
{
        GdkDisplay *display;
        GListModel *monitors;
        GdkMonitor *monitor = NULL;
        GdkRectangle geom;
        double scalew, scaleh, scale;
        gint size;

        window->priv = msd_osd_window_get_instance_private (window);

        display = gdk_display_get_default ();

        window->priv->is_composited =
                display != NULL && gdk_display_is_composited (display);
        window->priv->scale_factor = gtk_widget_get_scale_factor (GTK_WIDGET (window));

        g_signal_connect (window, "map",
                          G_CALLBACK (msd_osd_window_map_cb), NULL);
        g_signal_connect (window, "unmap",
                          G_CALLBACK (msd_osd_window_unmap_cb), NULL);

        if (window->priv->is_composited)
        {
                gtk_window_set_decorated (GTK_WINDOW (window), FALSE);

                /* assume 110x110 on a 640x480 display and scale from there */
                geom.x = geom.y = 0;
                geom.width = 640;
                geom.height = 480;

                if (display != NULL)
                {
                        monitors = gdk_display_get_monitors (display);
                        if (monitors != NULL && g_list_model_get_n_items (monitors) > 0)
                                monitor = g_list_model_get_item (monitors, 0);
                        if (monitor != NULL)
                        {
                                gdk_monitor_get_geometry (monitor, &geom);
                                g_object_unref (monitor);
                        }
                        g_clear_object (&monitors);
                }

                scalew = geom.width / (640.0 * window->priv->scale_factor);
                scaleh = geom.height / (480.0 * window->priv->scale_factor);
                scale = MIN (scalew, scaleh);
                size = 110 * MAX (1, scale);

                gtk_window_set_default_size (GTK_WINDOW (window), size, size);

                window->priv->fade_out_alpha = 1.0;
        }
}

GtkWidget *
msd_osd_window_new (void)
{
        return g_object_new (MSD_TYPE_OSD_WINDOW, NULL);
}

/**
 * msd_osd_window_update_and_hide:
 * @window: a #MsdOsdWindow
 *
 * Queues the @window for immediate drawing, and queues a timer to hide the window.
 */
void
msd_osd_window_update_and_hide (MsdOsdWindow *window)
{
        remove_hide_timeout (window);
        add_hide_timeout (window);

        if (window->priv->is_composited) {
                gtk_widget_queue_draw (GTK_WIDGET (window));
        }
}
