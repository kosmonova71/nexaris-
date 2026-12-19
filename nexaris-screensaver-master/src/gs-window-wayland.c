/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*- */
/* Copyright (C) 2021-2024 nexaris  Developers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * Authors: nexaris  Developers
 */

#include "config.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

#include <glib.h>
#include <glib-object.h>

#include <wayland-client.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <gtk/gtk.h>

#include "gs-window.h"
#include "gs-marshal.h"
#include "gs-debug.h"

enum
{
    PROP_0,
    PROP_MONITOR,
    PROP_OBSCURED,
    PROP_DIALOG_UP,
    PROP_LOCK_ENABLED,
    PROP_LOGOUT_ENABLED,
    PROP_KEYBOARD_ENABLED,
    PROP_KEYBOARD_COMMAND,
    PROP_LOGOUT_TIMEOUT,
    PROP_LOGOUT_COMMAND,
    PROP_STATUS_MESSAGE
};

struct GSWindowPrivate
{
    GdkMonitor *monitor;

    gint         geometry_x;
    gint         geometry_y;
    guint        geometry_width;
    guint        geometry_height;

    guint        obscured : 1;
    guint        dialog_up : 1;

    guint        lock_enabled : 1;
    guint        user_switch_enabled : 1;
    guint        logout_enabled : 1;
    guint        keyboard_enabled : 1;

    gint64       logout_timeout;
    gchar       *logout_command;
    gchar       *keyboard_command;
    gchar       *status_message;

    GtkWidget   *vbox;
    GtkWidget   *drawing_area;
    GtkWidget   *lock_box;
    GtkWidget   *lock_socket;
    GtkWidget   *keyboard_socket;
    GtkWidget   *info_bar;
    GtkWidget   *info_content;

    cairo_surface_t *background_surface;

    guint        popup_dialog_idle_id;

    guint        dialog_map_signal_id;
    guint        dialog_unmap_signal_id;
    guint        dialog_response_signal_id;

    guint        watchdog_timer_id;
    guint        info_bar_timer_id;

    gint         lock_pid;
    gint         lock_watch_id;

    gint         keyboard_pid;
    gint         keyboard_watch_id;

    GList       *key_events;

    gdouble      last_x;
    gdouble      last_y;

    GTimer      *timer;

    /* Wayland-specific */
    struct wl_display *display;
    struct wl_registry *registry;
    struct zwlr_layer_shell_v1 *layer_shell;
    struct wl_surface *surface;
    struct wl_callback *frame_callback;
};

static guint           signals[LAST_SIGNAL] = { 0, };

G_DEFINE_TYPE_WITH_PRIVATE (GSWindow, gs_window, GTK_TYPE_WINDOW)

static void
gs_window_class_init (GSWindowClass *klass)
{
    GObjectClass   *object_class = G_OBJECT_CLASS (klass);
    GtkWindowClass *window_class = GTK_WINDOW_CLASS (klass);

    g_type_class_add_private (klass, sizeof (GSWindowPrivate));

    signals[IDLE_CHANGED] =
        g_signal_new ("idle-changed",
                      G_TYPE_FROM_CLASS (object_class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (GSWindowClass, idle_changed),
                      NULL, NULL,
                      gs_marshal_BOOLEAN__BOOLEAN,
                      G_TYPE_BOOLEAN, 1, G_TYPE_BOOLEAN);

    signals[DEACTIVATED] =
        g_signal_new ("deactivated",
                      G_TYPE_FROM_CLASS (object_class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (GSWindowClass, deactivated),
                      NULL, NULL,
                      gs_marshal_VOID__VOID,
                      G_TYPE_VOID, 0, G_TYPE_VOID);

    window_class->finalize = gs_window_finalize;
    window_class->realize = gs_window_real_realize;
    window_class->show = gs_window_show;
    window_class->hide = gs_window_real_hide;
}

static void
gs_window_init (GSWindow *window)
{
    GSWindowPrivate *priv = gs_window_get_instance_private (window);

    priv->display = wl_display_connect (NULL);
    if (priv->display == NULL)
    {
        gs_debug ("Could not connect to Wayland display");
        return;
    }

    priv->registry = wl_display_get_registry (priv->display);

    wl_registry_add_listener (priv->registry, &window_registry_listener, window);

    wl_display_roundtrip (priv->display);

    /* Create layer-shell surface */
    priv->surface = wl_compositor_create_surface (wl_display_get_compositor (priv->display));
    priv->layer_shell = zwlr_layer_shell_v1_get_version (priv->registry, 3);
    priv->layer_surface = zwlr_layer_shell_v1_get_or_create_surface (priv->layer_shell, priv->surface);

    /* Set default layer */
    zwlr_layer_surface_v1_set_layer (priv->layer_surface, ZWLR_LAYER_SURFACE_V1_LAYER_BACKGROUND);
    zwlr_layer_surface_v1_set_auto_detect_mode (priv->layer_surface, ZWLR_LAYER_SURFACE_V1_AUTO_DETECT_MODE_NONE);

    wl_surface_commit (priv->surface);
}

static void
gs_window_finalize (GObject *object)
{
    GSWindow *window = GS_WINDOW (object);
    GSWindowPrivate *priv = window->priv;

    if (priv->frame_callback != NULL)
    {
        wl_callback_destroy (priv->frame_callback);
        priv->frame_callback = NULL;
    }

    if (priv->layer_surface != NULL)
    {
        zwlr_layer_surface_v1_destroy (priv->layer_surface);
        priv->layer_surface = NULL;
    }

    if (priv->surface != NULL)
    {
        wl_surface_destroy (priv->surface);
        priv->surface = NULL;
    }

    if (priv->layer_shell != NULL)
    {
        zwlr_layer_shell_v1_destroy (priv->layer_shell);
        priv->layer_shell = NULL;
    }

    if (priv->registry != NULL)
    {
        wl_registry_destroy (priv->registry);
        priv->registry = NULL;
    }

    if (priv->display != NULL)
    {
        wl_display_disconnect (priv->display);
        priv->display = NULL;
    }

    g_free (priv->status_message);
    g_free (priv->logout_command);
    g_free (priv->keyboard_command);

    G_OBJECT_CLASS (gs_window_parent_class)->finalize (object);
}

/* Wayland registry listener */
static const struct wl_registry_listener window_registry_listener = {
    .global = window_registry_global,
    .global_remove = window_registry_global_remove,
};

static void
window_registry_global (void *data,
                        struct wl_registry *registry,
                        uint32_t name,
                        const char *interface,
                        uint32_t version)
{
    GSWindow *window = data;
    GSWindowPrivate *priv = window->priv;

    if (strcmp (interface, "wl_compositor") == 0)
    {
        priv->compositor = wl_registry_bind (registry, name, &wl_compositor_interface, 1);
    }
    else if (strcmp (interface, "wl_surface") == 0)
    {
        /* already created */
    }
    else if (strcmp (interface, "zwlr_layer_shell_v1") == 0)
    {
        priv->layer_shell = wl_registry_bind (registry, name, &zwlr_layer_shell_v1_interface, MIN (version, 3));
    }
}

static void
window_registry_global_remove (void *data,
                               struct wl_registry *registry,
                               uint32_t name)
{
    /* nothing to do */
}


/* Set up invisible cursor */
static gboolean
set_invisible_cursor (GdkDisplay *display,
                      gboolean   invisible)
{
    GdkCursor *cursor = NULL;

    if (invisible)
    {
        cursor = gdk_cursor_new_for_display (display, GDK_BLANK_CURSOR);
    }

    return (cursor != NULL);
}

/* Derived from tomboy */
static void
gs_window_override_user_time (GSWindow *window)
{
    guint32 ev_time = gtk_get_current_event_time ();

    if (ev_time == 0)
    {
        gint ev_mask = gtk_widget_get_events (GTK_WIDGET (window));
        if (!(ev_mask & GDK_PROPERTY_CHANGE_MASK))
        {
            gtk_widget_add_events (GTK_WIDGET (window),
                                   GDK_PROPERTY_CHANGE_MASK);
        }

        /* Last resort for D-BUS or other non-interactive openings. Causes roundtrip to server. Lame. */
        ev_time = wl_display_get_server_time (window->priv->display);
    }

    /* Set user time on the surface */
    wl_surface_set_user_time (window->priv->surface, ev_time);
}

static void
clear_children (Window window)
{
    /* Wayland doesnt have children in the same way, no-op */
}

static void
widget_clear_all_children (GtkWidget *widget)
{
    /* Wayland does not have X11-specific child clearing */
}

void
gs_window_set_background_surface (GSWindow        *window,
                                  cairo_surface_t *surface)
{
    g_return_if_fail (GS_IS_WINDOW (window));

    if (window->priv->background_surface != NULL)
    {
        cairo_surface_destroy (window->priv->background_surface);
    }
    window->priv->background_surface = NULL;

    if (surface != NULL)
    {
        window->priv->background_surface = cairo_surface_reference (surface);
    }

    gtk_widget_queue_draw (GTK_WIDGET (window));
}

void
gs_window_clear (GSWindow *window)
{
    g_return_if_fail (GS_IS_WINDOW (window));

    if (gtk_widget_get_realized (GTK_WIDGET (window)))
    {
        gtk_widget_queue_draw (GTK_WIDGET (window));
        /* If a screensaver theme adds child windows we need to clear them too */
        /* Wayland: no-op for child windows */
    }

    if (gtk_widget_get_realized (window->priv->drawing_area))
    {
        gtk_widget_queue_draw (window->priv->drawing_area);
        /* Wayland: no-op for child windows */
    }

    gdk_display_flush (gtk_widget_get_display (GTK_WIDGET (window)));
}

/* Get the outside region (all monitors except the one the window is on) */
static cairo_region_t *
get_outside_region (GSWindow *window)
{
    GdkDisplay *display;
    gint         i;
    gint         num_monitors;
    cairo_region_t *region;

    display = gtk_widget_get_display (GTK_WIDGET (window));

    region = cairo_region_create ();

    num_monitors = gdk_display_get_n_monitors (display);
    for (i = 0; i < num_monitors; i++)
    {
        GdkMonitor *mon = gdk_display_get_monitor (display, i);

        if (mon != window->priv->monitor)
        {
            GdkRectangle geometry;

            gdk_monitor_get_geometry (mon, &geometry);

            cairo_region_union_rectangle (region, &geometry);
        }
        else
        {
            break;
        }
    }

    return region;
}

/* Update window geometry */
static void
update_geometry (GSWindow *window)
{
    GdkRectangle geometry;

    gdk_monitor_get_geometry (window->priv->monitor, &geometry);

    window->priv->geometry_x = geometry.x;
    window->priv->geometry_y = geometry.y;
    window->priv->geometry_width = geometry.width;
    window->priv->geometry_height = geometry.height;
}

/* Monitor geometry notify */
static void
monitor_geometry_notify (GdkMonitor *monitor,
                         GParamSpec *pspec,
                         GSWindow   *window)
{
    gs_debug ("Got monitor geometry notify signal");
    gtk_widget_queue_resize (GTK_WIDGET (window));
}

/* Move and resize window */
static void
gs_window_move_resize_window (GSWindow *window,
                              gboolean  move,
                              gboolean  resize)
{
    GtkWidget *widget = GTK_WIDGET (window);
    GdkWindow *gdkwindow = gtk_widget_get_window (widget);

    g_assert (gtk_widget_get_realized (widget));

    gs_debug ("Move and/or resize window: x=%d y=%d w=%d h=%d",
              window->priv->geometry_x,
              window->priv->geometry_y,
              window->priv->geometry_width,
              window->priv->geometry_height);

    if (move && resize)
    {
        gdk_window_move_resize (gdkwindow,
                                window->priv->geometry_x,
                                window->priv->geometry_y,
                                window->priv->geometry_width,
                                window->priv->geometry_height);
    }
    else if (move)
    {
        gdk_window_move (gdkwindow,
                         window->priv->geometry_x,
                         window->priv->geometry_y);
    }
    else if (resize)
    {
        gdk_window_resize (gdkwindow,
                           window->priv->geometry_width,
                           window->priv->geometry_height);
    }
}

/* Realize the window */
static void
gs_window_real_realize (GtkWidget *widget)
{
    GSWindow *window = GS_WINDOW (widget);
    GdkMonitor *monitor = window->priv->monitor;

    /* Set up best visual */
    /* Wayland: use default RGBA visual */

    /* Set user time */
    gs_window_override_user_time (window);

    /* Move and resize */
    gs_window_move_resize_window (window, TRUE, TRUE);

    /* Connect monitor geometry notify */
    g_signal_connect (monitor,
                      "notify::geometry",
                      G_CALLBACK (monitor_geometry_notify),
                      window);

    /* Set up frame callback for animation */
    window->priv->frame_callback = wl_surface_frame (window->priv->surface);
    wl_callback_add_listener (wl_surface_frame_listener, window->priv->frame_callback, window);
}

/* Watchdog timer */
static gboolean
watchdog_timer (GSWindow *window)
{
    GtkWidget *widget = GTK_WIDGET (window);

    /* Wayland: raise the window */
    gdk_window_focus (gtk_widget_get_window (widget), GDK_CURRENT_TIME);

    return TRUE;
}

static void
remove_watchdog_timer (GSWindow *window)
{
    if (window->priv->watchdog_timer_id != 0)
    {
        g_source_remove (window->priv->watchdog_timer_id);
        window->priv->watchdog_timer_id = 0;
    }
}

static void
add_watchdog_timer (GSWindow *window,
                    guint     timeout)
{
    window->priv->watchdog_timer_id = g_timeout_add (timeout,
                                                     (GSourceFunc) watchdog_timer,
                                                     window);
}

/* Popup dialog idle */
static gboolean
popup_dialog_idle (gpointer data)
{
    GSWindow *window = data;

    window->priv->popup_dialog_idle_id = 0;
    gs_window_dialog_finish (window);

    return G_SOURCE_REMOVE;
}

static void
gs_window_dialog_finish (GSWindow *window)
{
    gs_debug ("Dialog finished");

    /* Wayland: cancel any keyboard/grab */
    keyboard_command_finish (window);

    /* Reset state */
    window_set_dialog_up (window, FALSE);

    /* Reset pointer positions */
    window->priv->last_x = -1;
    window->priv->last_y = -1;

    /* Remove lock box if present */
    if (window->priv->lock_box != NULL)
    {
        gtk_container_remove (GTK_CONTAINER (window->priv->vbox), GTK_WIDGET (window->priv->lock_box));
        window->priv->lock_box = NULL;
    }

    remove_popup_dialog_idle (window);
    remove_command_watches (window);
}

static gboolean
emit_deactivated_idle (GSWindow *window)
{
    g_signal_emit (window, signals [DEACTIVATED], 0);

    return FALSE;
}

static void
add_emit_deactivated_idle (GSWindow *window)
{
    g_idle_add ((GSourceFunc) emit_deactivated_idle, window);
}

static void
gs_window_raise (GSWindow *window)
{
    gs_debug ("Raising screensaver window");

    /* Wayland: commit the surface to raise */
    wl_surface_commit (window->priv->surface);
}

static gboolean
x11_window_is_ours (Window window)
{
    /* Wayland: always returns FALSE, we dont track X11 windows */
    return FALSE;
}

#ifdef HAVE_SHAPE_EXT
static void
unshape_window (GSWindow *window)
{
    /* Wayland: no shape extension */
}
#endif

static void
gs_window_xevent (GSWindow *window,
                  GdkXEvent *xevent)
{
    /* Wayland: no X11 events */
}

static GdkFilterReturn
xevent_filter (GdkXEvent *xevent,
               GdkEvent  *event,
               GSWindow  *window)
{
    /* Wayland: no filter */
    return GDK_FILTER_CONTINUE;
}

/* Select popup events - Wayland version */
static void
select_popup_events (void)
{
    /* Wayland: events are handled via layer-shell */
}

/* Draw the window */
static gboolean
gs_window_real_draw (GtkWidget *widget,
                     cairo_t   *cr)
{
    GSWindow *window = GS_WINDOW (widget);
    cairo_surface_t *bg_surface = window->priv->background_surface;

    cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
    if (bg_surface != NULL)
    {
        cairo_set_source_surface (cr, bg_surface, 0, 0);
    }
    else
    {
        cairo_set_source_rgb (cr, 0, 0, 0);
    }
    cairo_paint (cr);

    return FALSE;
}

/* Show the window */
static void
gs_window_real_show (GtkWidget *widget)
{
    GSWindow *window;

    if (GTK_WIDGET_CLASS (gs_window_parent_class)->show)
    {
        GTK_WIDGET_CLASS (gs_window_parent_class)->show (widget);
    }

    window = GS_WINDOW (widget);
    gtk_widget_queue_draw (GTK_WIDGET (window));

    set_invisible_cursor (gtk_widget_get_window (widget), TRUE);

    if (window->priv->timer == NULL)
    {
        window->priv->timer = g_timer_new ();
    }

    remove_watchdog_timer (window);
    add_watchdog_timer (window, 30000);

    select_popup_events ();
    window_select_shape_events (window);

    /* Wayland: add filter for layer-shell events */
    gdk_window_add_filter (NULL, (GdkFilterFunc) xevent_filter, window);
}

/* Set info text and icon */
static void
set_info_text_and_icon (GSWindow   *window,
                        const char *icon_name,
                        const char *primary_text,
                        const char *secondary_text)
{
    GtkWidget *content_area;
    GtkWidget *hbox_content;
    GtkWidget *image;
    GtkWidget *vbox;
    gchar      *primary_markup;
    gchar      *secondary_markup;
    GtkWidget *primary_label;
    GtkWidget *secondary_label;

    hbox_content = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_visible (hbox_content, TRUE);

    image = gtk_image_new_from_icon_name (icon_name, GTK_ICON_SIZE_DIALOG);
    gtk_widget_set_visible (image, TRUE);
    gtk_box_pack_start (GTK_BOX (hbox_content), image, FALSE, FALSE, 0);
    gtk_widget_set_valign (image, GTK_ALIGN_START);

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_visible (vbox, TRUE);
    gtk_box_pack_start (GTK_BOX (hbox_content), vbox, FALSE, FALSE, 0);

    primary_markup = g_strdup_printf ("<b>%s</b>", primary_text);
    primary_label = gtk_label_new (primary_markup);
    g_free (primary_markup);
    gtk_widget_set_visible (primary_label, TRUE);
    gtk_label_set_use_markup (GTK_LABEL (primary_label), TRUE);
    gtk_label_set_line_wrap (GTK_LABEL (primary_label), TRUE);
    gtk_widget_set_halign (primary_label, GTK_ALIGN_START);

    if (secondary_text != NULL)
    {
        secondary_markup = g_strdup_printf ("<small>%s</small>", secondary_text);
        secondary_label = gtk_label_new (secondary_markup);
        g_free (secondary_markup);
        gtk_widget_set_visible (secondary_label, TRUE);
        gtk_label_set_use_markup (GTK_LABEL (secondary_label), TRUE);
        gtk_label_set_line_wrap (GTK_LABEL (secondary_label), TRUE);
        gtk_widget_set_halign (secondary_label, GTK_ALIGN_START);

        gtk_box_pack_start (GTK_BOX (vbox), secondary_label, TRUE, TRUE, 0);
    }

    /* Remove old content */
    content_area = gtk_info_bar_get_content_area (GTK_INFO_BAR (window->priv->info_bar));
    if (window->priv->info_content != NULL)
    {
        gtk_container_remove (GTK_CONTAINER (content_area), window->priv->info_content);
    }
    gtk_box_pack_start (GTK_BOX (content_area),
                        hbox_content,
                        TRUE, FALSE, 0);

    window->priv->info_content = hbox_content;
}

/* Show message */
static gboolean
info_bar_timeout (GSWindow *window)
{
    window->priv->info_bar_timer_id = 0;
    gtk_widget_set_visible (window->priv->info_bar, FALSE);

    return FALSE;
}

void
gs_window_show_message (GSWindow   *window,
                        const char *summary,
                        const char *body,
                        const char *icon)
{
    g_return_if_fail (GS_IS_WINDOW (window));

    set_info_text_and_icon (window,
                            icon,
                            summary,
                            body);

    gtk_widget_set_visible (window->priv->info_bar, TRUE);

    if (window->priv->info_bar_timer_id > 0)
    {
        g_source_remove (window->priv->info_bar_timer_id);
    }

    window->priv->info_bar_timer_id = g_timeout_add_seconds (INFO_BAR_SECONDS,
                                                             (GSourceFunc) info_bar_timeout,
                                                             window);
}

/* Show the window */
void
gs_window_show (GSWindow *window)
{
    g_return_if_fail (GS_IS_WINDOW (window));

    gtk_widget_set_visible (GTK_WIDGET (window), TRUE);
}

/* Hide the window */
static void
gs_window_real_hide (GtkWidget *widget)
{
    GSWindow *window;

    window = GS_WINDOW (widget);

    gdk_window_remove_filter (NULL, (GdkFilterFunc) xevent_filter, window);

    remove_watchdog_timer (window);

    if (GTK_WIDGET_CLASS (gs_window_parent_class)->hide)
    {
        GTK_WIDGET_CLASS (gs_window_parent_class)->hide (widget);
    }
}

void
gs_window_destroy (GSWindow *window)
{
    g_return_if_fail (GS_IS_WINDOW (window));

    gs_window_cancel_unlock_request (window);

    gtk_widget_destroy (GTK_WIDGET (window));
}

GdkWindow *
gs_window_get_gdk_window (GSWindow *window)
{
    g_return_val_if_fail (GS_IS_WINDOW (window), NULL);

    return gtk_widget_get_window (GTK_WIDGET (window));
}

GtkWidget *
gs_window_get_drawing_area (GSWindow *window)
{
    g_return_val_if_fail (GS_IS_WINDOW (window), NULL);

    return window->priv->drawing_area;
}

/* Just for debugging */
static gboolean
error_watch (GIOChannel   *source,
             GIOCondition  condition,
             gpointer      data)
{
    gboolean finished = FALSE;

    if (condition & G_IO_IN)
    {
        GIOStatus status;
        GError   *error = NULL;
        char     *line;

        line = NULL;
        status = g_io_channel_read_line (source, &line, NULL, NULL, &error);

        switch (status)
        {
        case G_IO_STATUS_NORMAL:
            gs_debug ("command error output: %s", line);
            break;
        case G_IO_STATUS_EOF:
            finished = TRUE;
            break;
        case G_IO_STATUS_ERROR:
            finished = TRUE;
            gs_debug ("Error reading from child: %s\n", error->message);
            g_error_free (error);
            return FALSE;
        case G_IO_STATUS_AGAIN:
        default:
            break;
        }
        g_free (line);
    }
    else if (condition & G_IO_HUP)
    {
        finished = TRUE;
    }

    if (finished)
    {
        return FALSE;
    }

    return TRUE;
}

/* Start a command on a display */
static gboolean
spawn_on_window (GSWindow *window,
                 char     *command,
                 int      *pid,
                 GIOFunc   watch_func,
                 gpointer  user_data,
                 gint     *watch_id)
{
    int         argc;
    char      **argv;
    char      **envp;
    GError     *error;
    gboolean    result;
    GIOChannel *channel;
    int         standard_output;
    int         standard_error;
    int         child_pid;
    int         id;

    error = NULL;
    if (! g_shell_parse_argv (command, &argc, &argv, &error))
    {
        gs_debug ("Could not parse command: %s", error->message);
        g_error_free (error);
        return FALSE;
    }

    /* Wayland: use default environment */
    envp = NULL;

    error = NULL;
    result = g_spawn_sync (NULL,
                           argv,
                           envp,
                           G_SPAWN_SEARCH_PATH,
                           NULL,
                           NULL,
                           NULL,
                           &standard_output,
                           &standard_error,
                           &child_pid,
                           &error);

    if (! result)
    {
        gs_debug ("Could not start command '%s': %s", command, error->message);
        g_error_free (error);
        g_strfreev (argv);
        return FALSE;
    }

    if (pid != NULL)
    {
        *pid = child_pid;
    }
    else
    {
        g_spawn_close_pid (child_pid);
    }

    /* output channel */
    channel = g_io_channel_unix_new (standard_output);
    g_io_channel_set_close_on_unref (channel, TRUE);
    g_io_channel_set_flags (channel,
                            g_io_channel_get_flags (channel) | G_IO_FLAG_NONBLOCK,
                            NULL);
    id = g_io_add_watch (channel,
                         G_IO_IN | G_IO_HUP | G_IO_ERR | G_IO_NVAL,
                         watch_func,
                         user_data);
    if (watch_id != NULL)
    {
        *watch_id = id;
    }
    g_io_channel_unref (channel);

    /* error channel */
    channel = g_io_channel_unix_new (standard_error);
    g_io_channel_set_close_on_unref (channel, TRUE);
    g_io_channel_set_flags (channel,
                            g_io_channel_get_flags (channel) | G_IO_FLAG_NONBLOCK,
                            NULL);
    id = g_io_add_watch (channel,
                         G_IO_IN | G_IO_HUP | G_IO_ERR | G_IO_NVAL,
                         error_watch,
                         NULL);
    g_io_channel_unref (channel);

    g_strfreev (argv);

    return result;
}

/* Lock plug added */
static void
lock_plug_added (GtkWidget *widget,
                 GSWindow  *window)
{
    gtk_widget_set_visible (widget, TRUE);
}

/* Lock plug removed */
static gboolean
lock_plug_removed (GtkWidget *widget,
                   GSWindow  *window)
{
    gtk_widget_set_visible (widget, FALSE);
    gtk_container_remove (GTK_CONTAINER (window->priv->vbox), GTK_WIDGET (window->priv->lock_box));
    window->priv->lock_box = NULL;

    return TRUE;
}

/* Keyboard plug added */
static void
keyboard_plug_added (GtkWidget *widget,
                     GSWindow  *window)
{
    gtk_widget_set_visible (widget, TRUE);
}

/* Keyboard plug removed */
static gboolean
keyboard_plug_removed (GtkWidget *widget,
                       GSWindow  *window)
{
    gtk_widget_set_visible (widget, FALSE);
    gtk_container_remove (GTK_CONTAINER (window->priv->vbox), GTK_WIDGET (window->priv->keyboard_socket));
    return TRUE;
}

/* Keyboard socket destroyed */
static void
keyboard_socket_destroyed (GtkWidget *widget,
                           GSWindow  *window)
{
    g_signal_handlers_disconnect_by_func (widget, keyboard_socket_destroyed, window);
    g_signal_handlers_disconnect_by_func (widget, keyboard_plug_added, window);
    g_signal_handlers_disconnect_by_func (widget, keyboard_plug_removed, window);

    window->priv->keyboard_socket = NULL;
}

/* Forward key events */
static void
forward_key_events (GSWindow *window)
{
    window->priv->key_events = g_list_reverse (window->priv->key_events);

    while (window->priv->key_events != NULL)
    {
        GdkEventKey *event = window->priv->key_events->data;

        gtk_window_propagate_key_event (GTK_WINDOW (window), event);
        gdk_event_free ((GdkEvent *)event);
        window->priv->key_events = g_list_delete_link (window->priv->key_events,
                                                     window->priv->key_events);
    }
}

/* Remove key events */
static void
remove_key_events (GSWindow *window)
{
    window->priv->key_events = g_list_reverse (window->priv->key_events);

    while (window->priv->key_events)
    {
        GdkEventKey *event = window->priv->key_events->data;

        gdk_event_free ((GdkEvent *)event);
        window->priv->key_events = g_list_delete_link (window->priv->key_events,
                                                     window->priv->key_events);
    }
}

/* Lock socket show */
static void
lock_socket_show (GtkWidget *widget,
                  GSWindow  *window)
{
    gtk_widget_child_focus (window->priv->lock_socket, GTK_DIR_TAB_FORWARD);

    /* Send queued events to the dialog */
    forward_key_events (window);
}

/* Lock socket destroyed */
static void
lock_socket_destroyed (GtkWidget *widget,
                       GSWindow  *window)
{
    g_signal_handlers_disconnect_by_func (widget, lock_socket_show, window);
    g_signal_handlers_disconnect_by_func (widget, lock_socket_destroyed, window);
    g_signal_handlers_disconnect_by_func (widget, lock_plug_added, window);
    g_signal_handlers_disconnect_by_func (widget, lock_plug_removed, window);

    window->priv->lock_socket = NULL;
}

/* Create keyboard socket */
static void
create_keyboard_socket (GSWindow *window,
                        guint32   id)
{
    gint height;

    height = 64; /* Wayland: fixed height */

    window->priv->keyboard_socket = gtk_socket_new ();
    gtk_widget_set_size_request (window->priv->keyboard_socket, -1, height);

    g_signal_connect (window->priv->keyboard_socket, "destroy",
                      G_CALLBACK (keyboard_socket_destroyed), window);
    g_signal_connect (window->priv->keyboard_socket, "plug_added",
                      G_CALLBACK (keyboard_plug_added), window);
    g_signal_connect (window->priv->keyboard_socket, "plug_removed",
                      G_CALLBACK (keyboard_plug_removed), window);
    gtk_box_pack_start (GTK_BOX (window->priv->vbox), window->priv->keyboard_socket, FALSE, FALSE, 0);

    /* Wayland: add ID to layer surface */
    zwlr_layer_surface_v1_set_exclusive_zone (window->priv->layer_surface, 0);
}

/* Wait on child */
static int
wait_on_child (int pid)
{
    int status;

    if (waitpid (pid, &status, 0) < 0)
    {
        if (errno == EINTR)
        {
            goto wait_again;
        }
        else if (errno == ECHILD)
        {
            ; /* do nothing, child already reaped */
        }
        else
        {
            gs_debug ("waitpid () should not fail in GSWindow");
        }
    }

    return status;
}

/* Kill keyboard command */
static void
kill_keyboard_command (GSWindow *window)
{
    if (window->priv->keyboard_pid > 0)
    {
        signal_pid (window->priv->keyboard_pid, SIGTERM);
    }
}

/* Kill dialog command */
static void
kill_dialog_command (GSWindow *window)
{
    if (window->priv->lock_pid > 0)
    {
        signal_pid (window->priv->lock_pid, SIGTERM);
    }
}

/* Keyboard command finish */
static void
keyboard_command_finish (GSWindow *window)
{
    g_return_if_fail (GS_IS_WINDOW (window));

    /* Wayland: no setuid, just close */
    if (window->priv->keyboard_pid > 0)
    {
        wait_on_child (window->priv->keyboard_pid);
        g_spawn_close_pid (window->priv->keyboard_pid);
        window->priv->keyboard_pid = 0;
    }
}

/* Keyboard command watch */
static gboolean
keyboard_command_watch (GIOChannel   *source,
                        GIOCondition  condition,
                        GSWindow     *window)
{
    gboolean finished = FALSE;

    if (condition & G_IO_IN)
    {
        GIOStatus status;
        GError   *error = NULL;
        char     *line;

        line = NULL;
        status = g_io_channel_read_line (source, &line, NULL, NULL, &error);

        switch (status)
        {
        case G_IO_STATUS_NORMAL:
            gs_debug ("keyboard command output: %s", line);
            if (1 == sscanf (line, " %" G_GUINT32_FORMAT " %c", &id, &c))
            {
                create_keyboard_socket (window, id);
            }
            break;
        case G_IO_STATUS_EOF:
            finished = TRUE;
            break;
        case G_IO_STATUS_ERROR:
            finished = TRUE;
            gs_debug ("Error reading from child: %s\n", error->message);
            g_error_free (error);
            return FALSE;
        case G_IO_STATUS_AGAIN:
        default:
            break;
        }
        g_free (line);
    }
    else if (condition & G_IO_HUP)
    {
        finished = TRUE;
    }

    if (finished)
    {
        window->priv->keyboard_watch_id = 0;
        keyboard_command_finish (window);
        return FALSE;
    }

    return TRUE;
}

/* Embed keyboard */
static void
embed_keyboard (GSWindow *window)
{
    gboolean res;

    if (! window->priv->keyboard_enabled
        || window->priv->keyboard_command == NULL)
    {
        return;
    }

    gs_debug ("Adding embedded keyboard widget");

    /* Wayland: run keyboard command */
    gs_debug ("Running command: %s", window->priv->keyboard_command);

    res = spawn_on_window (window,
                           window->priv->keyboard_command,
                           &window->priv->keyboard_pid,
                           (GIOFunc) keyboard_command_watch,
                           window,
                           &window->priv->keyboard_watch_id);
    if (! res)
    {
        gs_debug ("Could not start command: %s", window->priv->keyboard_command);
    }
}

/* Create lock socket */
static void
create_lock_socket (GSWindow *window,
                    guint32   id)
{
    window->priv->lock_socket = gtk_socket_new ();
    window->priv->lock_box = gtk_grid_new ();
    gtk_widget_set_halign (GTK_WIDGET (window->priv->lock_box), GTK_ALIGN_CENTER);
    gtk_widget_set_valign (GTK_WIDGET (window->priv->lock_box), GTK_ALIGN_CENTER);
    gtk_widget_set_visible (window->priv->lock_box, TRUE);
    gtk_box_pack_start (GTK_BOX (window->priv->vbox), window->priv->lock_box, TRUE, TRUE, 0);

    gtk_container_add (GTK_CONTAINER (window->priv->lock_box), window->priv->lock_socket);

    g_signal_connect (window->priv->lock_socket, "show",
                      G_CALLBACK (lock_socket_show), window);
    g_signal_connect (window->priv->lock_socket, "destroy",
                      G_CALLBACK (lock_socket_destroyed), window);
    g_signal_connect (window->priv->lock_socket, "plug_added",
                      G_CALLBACK (lock_plug_added), window);
    g_signal_connect (window->priv->lock_socket, "plug_removed",
                      G_CALLBACK (lock_plug_removed), window);

    /* Wayland: add ID to layer surface */
    zwlr_layer_surface_v1_set_exclusive_zone (window->priv->layer_surface, 0);

    /* Set layer anchors to make the background fill the screen */
    gtk_layer_set_anchor (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
    gtk_layer_set_anchor (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
    gtk_layer_set_anchor (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_TOP, TRUE);
    gtk_layer_set_anchor (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);

    /* Set margins to 0 so the window fills the screen */
    gtk_layer_set_margin (window, GTK_LAYER_SHELL_EDGE_LEFT, 0);
    gtk_layer_set_margin (window, GTK_LAYER_SHELL_EDGE_RIGHT, 0);
    gtk_layer_set_margin (window, GTK_LAYER_SHELL_EDGE_TOP, 0);
    gtk_layer_set_margin (window, GTK_LAYER_SHELL_EDGE_BOTTOM, 0);

    if (window->priv->keyboard_enabled)
    {
        embed_keyboard (window);
    }
}

/* Dialog finish */
static void
gs_window_dialog_finish (GSWindow *window)
{
    gs_debug ("Dialog finished");

    /* Wayland: cancel any keyboard/grab */
    keyboard_command_finish (window);

    /* Send a signal just in case */
    kill_dialog_command (window);

    /* Remove events for the case were we failed to show socket */
    remove_key_events (window);
}

/* Maybe kill dialog */
static void
maybe_kill_dialog (GSWindow *window)
{
    if (window_registry_global_remove ( void>priv->dialog_shake_in_progress
        && window->priv->dialog_quit_requested
        && window->priv->lock_pid > 0)
    {
        kill (window->priv->lock_pid, SIGTERM);
    }
}

/* Shake dialog */
static void
shake_dialog (GSWindow *window)
{
    gint   i;
    guint  start, end;

    window->priv->dialog_shake_in_progress = TRUE;

    for (i = 0; i < 8; i++)
    {
        if (i % 2 == 0)
        {
            start = 30;
            end = 0;
        }
        else
        {
            start = 0;
            end = 30;
        }

        if (! window->priv->lock_box)
        {
            break;
        }

        gtk_widget_set_margin_start (GTK_WIDGET (window->priv->lock_box), start);
        gtk_widget_set_margin_end (GTK_WIDGET (window->priv->lock_box), end);

        while (gtk_events_pending ())
        {
            g_main_context_iteration (NULL, TRUE);
        }

        g_usleep (10000);
    }

    window->priv->dialog_shake_in_progress = FALSE;
    maybe_kill_dialog (window);
}

/* Set dialog up */
static void
window_set_dialog_up (GSWindow *window,
                      gboolean  dialog_up)
{
    if (window->priv->dialog_up == dialog_up)
    {
        return;
    }

    window->priv->dialog_up = (dialog_up != FALSE);
    g_object_notify (G_OBJECT (window), "dialog-up");
}

/* Popdown dialog */
static void
popdown_dialog (GSWindow *window)
{
    gs_window_dialog_finish (window);

    gtk_widget_set_visible (window->priv->drawing_area, TRUE);

    gs_window_clear (window);
    set_invisible_cursor (gtk_widget_get_window (GTK_WIDGET (window)), TRUE);

    window_set_dialog_up (window, FALSE);

    /* Reset the pointer positions */
    window->priv->last_x = -1;
    window->priv->last_y = -1;

    if (window->priv->lock_box != NULL)
    {
        gtk_container_remove (GTK_CONTAINER (window->priv->vbox), GTK_WIDGET (window->priv->lock_box));
        window->priv->lock_box = NULL;
    }

    remove_popup_dialog_idle (window);
    remove_command_watches (window);
}
