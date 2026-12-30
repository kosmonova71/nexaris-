/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/*
 * Caja
 *
 * Copyright (C) 2000 Eazel, Inc.
 *
 * Caja is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * Caja is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * Authors: Darin Adler <darin@bentspoon.com>
 */

#include <config.h>

#include <gtk/gtk.h>
#include "caja-gtk4-compat.h"
#include <gio/gio.h>
#include <glib/gi18n.h>
#ifdef GDK_WINDOWING_X11
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <gdk/x11/gdkx.h>
#endif /* GDK_WINDOWING_X11 */
#if defined(HAVE_WAYLAND) && defined(GDK_WINDOWING_WAYLAND)
#include <gdk/wayland/gdkwayland.h>
#include <gtk4-layer-shell.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif
#include <eel/eel-background.h>
#include <eel/eel-vfs-extensions.h>

#include <libcaja-private/caja-file-utilities.h>
#include <libcaja-private/caja-icon-names.h>

#include "caja-desktop-window.h"
#include "caja-window-private.h"
#include "caja-actions.h"

struct _CajaDesktopWindowPrivate
{
    gulong size_changed_id;

    gboolean loaded;
};

G_DEFINE_TYPE_WITH_PRIVATE (CajaDesktopWindow, caja_desktop_window,
               CAJA_TYPE_SPATIAL_WINDOW);

static void
caja_desktop_window_init (CajaDesktopWindow *window)
{
    window->details = caja_desktop_window_get_instance_private (window);


    gtk_widget_add_css_class (GTK_WIDGET (window), "caja-desktop-window");

    /* shouldn't really be needed given our semantic type
     * of _NET_WM_TYPE_DESKTOP, but why not
     */
    gtk_window_set_resizable (GTK_WINDOW (window),
                              FALSE);

    g_object_set_data (G_OBJECT (window), "is_desktop_window",
                       GINT_TO_POINTER (1));

    gtk_widget_set_visible (CAJA_WINDOW (window)->details->statusbar, FALSE);
    gtk_widget_set_visible (CAJA_WINDOW (window)->details->menubar, FALSE);

    /* TODO: GTK4 - GtkActionGroup/gtk_action_group_get_action() are gone.
     * The "don't allow close" logic needs porting to GtkAction/GAction
     * (or handled via the window's close-request handler). */

    /* TODO: GTK4 - ATK is gone; set GtkAccessible properties instead if
     * a "desktop" accessible name is still needed. */
}

static gboolean
caja_desktop_window_close_request (GtkWindow *window)
{
    /* Returning true tells GTK+ not to delete the window. */
    return TRUE;
}

void
caja_desktop_window_update_directory (CajaDesktopWindow *window)
{
    GFile *location;

    g_assert (CAJA_IS_DESKTOP_WINDOW (window));

    location = g_file_new_for_uri (EEL_DESKTOP_URI);
    caja_window_go_to (CAJA_WINDOW (window), location);
    window->details->loaded = TRUE;

    g_object_unref (location);
}

/* GTK4 removed gdk_display_get_monitor()/gdk_display_get_primary_monitor();
 * fall back to the first monitor on the display. */
static GdkMonitor *
caja_desktop_window_get_monitor (GdkDisplay *display)
{
    GListModel *monitors;
    GdkMonitor *monitor = NULL;

    monitors = gdk_display_get_monitors (display);
    if (monitors != NULL && G_IS_LIST_MODEL (monitors) &&
        g_list_model_get_n_items (monitors) > 0)
        monitor = GDK_MONITOR (g_list_model_get_item (monitors, 0));

    return monitor;
}

static void caja_desktop_window_screen_size_changed (GdkDisplay          *display,
        CajaDesktopWindow *window);

/* GTK4: the monitors GListModel emits "items-changed" (position,
 * removed, added) rather than a display-level "monitors-changed". */
static void
desktop_window_monitors_changed_cb (GListModel  *monitors,
                                    guint         position,
                                    guint         removed,
                                    guint         added,
                                    gpointer      user_data)
{
    GdkDisplay *display = gdk_display_get_default ();

    (void) monitors; (void) position; (void) removed; (void) added;
    caja_desktop_window_screen_size_changed (display,
                                             CAJA_DESKTOP_WINDOW (user_data));
}

static void
caja_desktop_window_screen_size_changed (GdkDisplay          *display,
        CajaDesktopWindow *window)
{
    int width_request, height_request;

#ifdef GDK_WINDOWING_X11
    if (GDK_IS_X11_DISPLAY (display))
    {
        Display *xdisplay = gdk_x11_display_get_xdisplay (display);
        int screen_no = DefaultScreen (xdisplay);

        width_request = DisplayWidth (xdisplay, screen_no);
        height_request = DisplayHeight (xdisplay, screen_no);
    }
    else
#endif /* GDK_WINDOWING_X11 */
    {
        /*No root window or primary monitor in wayland unless compositors add it back*/
        GdkRectangle geometry = {0};
        GdkMonitor *monitor;
        monitor = caja_desktop_window_get_monitor (display);
        if (monitor != NULL)
            gdk_monitor_get_geometry (monitor, &geometry);
        width_request = geometry.width;
        height_request = geometry.height;
    }

    g_object_set (window,
                  "width_request", width_request,
                  "height_request", height_request,
                  NULL);
}

#if defined(HAVE_WAYLAND) && defined(GDK_WINDOWING_WAYLAND)
/* Wayfire IPC: per-output workarea.                            */
/* ------------------------------------------------------------------ */
/*
 * Layer-shell positions surfaces inside the layer's effective geometry,
 * which excludes the exclusive zones claimed by higher layers (panels,
 * docks). The desktop should cover the whole output so its icons line up
 * with physical screen coordinates, so we counteract those insets with
 * negative margins. No standard Wayland protocol exposes the workarea;
 * wayfire provides it through its JSON IPC socket ($WAYFIRE_SOCKET,
 * 4-byte little-endian length + payload). When the socket is absent
 * (other compositors) we fall back to zero insets.
 */

static int
caja_wayland_ipc_connect (void)
{
    const gchar   *path = g_getenv ("WAYFIRE_SOCKET");
    gchar          fallbacks[2][512];
    int            n_paths = 0, i;
    struct sockaddr_un addr;
    int            fd;

    if (path == NULL) {
        const gchar *runtime = g_getenv ("XDG_RUNTIME_DIR");
        const gchar *display = g_getenv ("WAYLAND_DISPLAY");

        if (runtime == NULL || display == NULL)
            return -1;
        /* nexaris-compositor- first: that is the compositor shipped here;
         * wayfire- covers upstream builds. */
        g_snprintf (fallbacks[0], sizeof (fallbacks[0]),
                    "%s/nexaris-compositor-%s-.socket", runtime, display);
        g_snprintf (fallbacks[1], sizeof (fallbacks[1]),
                    "%s/wayfire-%s-.socket", runtime, display);
        n_paths = 2;
    }

    for (i = 0; i < (n_paths > 0 ? n_paths : 1); i++) {
        if (n_paths > 0)
            path = fallbacks[i];

        fd = socket (AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0)
            return -1;

        memset (&addr, 0, sizeof (addr));
        addr.sun_family = AF_UNIX;
        g_strlcpy (addr.sun_path, path, sizeof (addr.sun_path));

        if (connect (fd, (struct sockaddr *) &addr, sizeof (addr)) == 0)
            return fd;

        close (fd);
    }

    return -1;
}

static gchar *
caja_wayland_ipc_query (const gchar *method)
{
    gchar         req[256];
    gchar        *payload = NULL;
    guint32       len, rlen;
    struct timeval tv = { 1, 0 };
    int           fd, n;
    gsize         payload_len = 0;

    fd = caja_wayland_ipc_connect ();
    if (fd < 0)
        return NULL;

    setsockopt (fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof (tv));

    len = g_snprintf (req, sizeof (req),
                      "{\"method\":\"%s\",\"data\":{}}", method);
    if (send (fd, &len, sizeof (len), 0) != sizeof (len) ||
        send (fd, req, len, 0) != (ssize_t) len) {
        close (fd);
        return NULL;
    }

    /* Response: 4-byte LE length followed by the JSON payload. */
    if (recv (fd, &rlen, sizeof (rlen), MSG_WAITALL) != sizeof (rlen) ||
        rlen > (1u << 20)) {
        close (fd);
        return NULL;
    }

    payload = g_malloc (rlen + 1);
    payload_len = 0;
    while (payload_len < rlen) {
        n = recv (fd, payload + payload_len, rlen - payload_len, 0);
        if (n <= 0)
            break;
        payload_len += n;
    }
    close (fd);

    if (payload_len != rlen) {
        g_free (payload);
        return NULL;
    }

    payload[rlen] = '\0';
    return payload;
}

/* Locate the '{' opening the object value of "key" within [start,end). */
static const gchar *
caja_json_find_object (const gchar *start, const gchar *end, const gchar *key)
{
    gsize klen = strlen (key);
    const gchar *p = start;

    while (p && p < end - (gssize)(klen + 4)) {
        p = strstr (p, "\"");
        if (p == NULL || p >= end)
            break;
        p++;
        if (end - p < (gssize) klen || strncmp (p, key, klen) != 0 ||
            p[klen] != '"') {
            continue;
        }
        p += klen + 1;
        while (p < end && (*p == ' ' || *p == '\t' || *p == ':'))
            p++;
        if (p < end && *p == '{')
            return p;
        return NULL;
    }
    return NULL;
}

/* Find the matching '}' for the '{' at @open. */
static const gchar *
caja_json_match_brace (const gchar *open, const gchar *end)
{
    int depth = 0;
    gboolean in_str = FALSE, esc = FALSE;
    const gchar *p;

    for (p = open; p < end; p++) {
        if (in_str) {
            if (esc)
                esc = FALSE;
            else if (*p == '\\')
                esc = TRUE;
            else if (*p == '"')
                in_str = FALSE;
            continue;
        }
        if (*p == '"')
            in_str = TRUE;
        else if (*p == '{')
            depth++;
        else if (*p == '}' && --depth == 0)
            return p;
    }
    return NULL;
}

static gboolean
caja_json_rect_in_object (const gchar *open, const gchar *end,
                          const gchar *obj_key,
                          GdkRectangle *rect)
{
    const gchar *obj, *obj_end, *p;

    obj = caja_json_find_object (open, end, obj_key);
    if (obj == NULL)
        return FALSE;
    obj_end = caja_json_match_brace (obj, end);
    if (obj_end == NULL)
        return FALSE;

    for (p = obj; p < obj_end; p++) {
        if (*p == '"') {
            const gchar *k = p + 1;
            const gchar *colon, *v;
            gsize        klen;
            gint64       val;

            while (k < obj_end && *k != '"')
                k++;
            if (k >= obj_end)
                break;
            klen = k - (p + 1);
            colon = k + 1;
            while (colon < obj_end && (*colon == ' ' || *colon == '\t'))
                colon++;
            if (colon >= obj_end || *colon != ':') {
                p = k;
                continue;
            }
            v = colon + 1;
            while (v < obj_end && (*v == ' ' || *v == '\t'))
                v++;
            val = g_ascii_strtoll (v, NULL, 10);

            if (klen == 1 && p[1] == 'x')
                rect->x = (int) val;
            else if (klen == 1 && p[1] == 'y')
                rect->y = (int) val;
            else if (klen == 5 && strncmp (p + 1, "width", 5) == 0)
                rect->width = (int) val;
            else if (klen == 6 && strncmp (p + 1, "height", 6) == 0)
                rect->height = (int) val;
            p = k;
        }
    }

    return rect->width > 0 && rect->height > 0;
}

/* Query wayfire for the workarea of the output matching @geom.
 * Returns TRUE and fills @workarea on success. */
static gboolean
caja_wayland_get_workarea (const GdkRectangle *geom,
                           GdkRectangle       *workarea,
                           GdkRectangle       *out_geom)
{
    gchar       *json, *p, *end;
    gboolean     found = FALSE;

    json = caja_wayland_ipc_query ("window-rules/list-outputs");
    if (json == NULL)
        return FALSE;

    p = strchr (json, '[');
    if (p == NULL) {
        g_free (json);
        return FALSE;
    }
    end = json + strlen (json);
    p++;

    /* Iterate the top-level array elements (one object per output). */
    while (p < end) {
        const gchar *obj_end;
        GdkRectangle o_geom = { 0 }, o_work = { 0 };

        while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' ||
                           *p == '\r' || *p == ','))
            p++;
        if (p >= end || *p == ']')
            break;
        if (*p != '{') {
            p++;
            continue;
        }

        obj_end = caja_json_match_brace (p, end);
        if (obj_end == NULL)
            break;

        if (caja_json_rect_in_object (p, obj_end, "geometry", &o_geom) &&
            caja_json_rect_in_object (p, obj_end, "workarea", &o_work)) {
            /* With no monitor geometry to match against, take the
             * first output (covers the common single-output case). */
            if (geom->width <= 0 ||
                (o_geom.x == geom->x && o_geom.y == geom->y &&
                 o_geom.width == geom->width && o_geom.height == geom->height)) {
                *workarea = o_work;
                if (out_geom != NULL)
                    *out_geom = o_geom;
                found = TRUE;
                break;
            }
        }

        p = (gchar *) (obj_end + 1);
    }

    g_free (json);
    return found;
}
#endif /* HAVE_WAYLAND && GDK_WINDOWING_WAYLAND */

CajaDesktopWindow *
caja_desktop_window_new (CajaApplication *application,
                         GdkDisplay         *display)
{
    CajaDesktopWindow *window;
    int width_request, height_request;
#ifdef GDK_WINDOWING_X11
    int scale;
#endif /* GDK_WINDOWING_X11 */

#ifdef GDK_WINDOWING_X11
    if (GDK_IS_X11_DISPLAY (display))
    {
        Display *xdisplay = gdk_x11_display_get_xdisplay (display);
        int screen_no = DefaultScreen (xdisplay);

        GdkRectangle geometry = {0};
        GdkMonitor *monitor = caja_desktop_window_get_monitor (display);

        scale = monitor != NULL ? gdk_monitor_get_scale (monitor) : 1;
        if (scale <= 0)
            scale = 1;
        width_request = DisplayWidth (xdisplay, screen_no) / scale;
        height_request = DisplayHeight (xdisplay, screen_no) / scale;
    }
    else
#endif /* GDK_WINDOWING_X11 */
    {
        /*FIXME: There is no primary monitor in wayland itself
        *compositors can implement this but as this is written
        *only a few wayland compositors allow setting a primary monitor
        *and they all do it differently. For now, use the first monitor
        */
        GdkRectangle geometry = {0};
        GdkMonitor *monitor = caja_desktop_window_get_monitor (display);

        if (monitor != NULL)
            gdk_monitor_get_geometry (monitor, &geometry);
        width_request = geometry.width;
        height_request = geometry.height;
    }

    window = CAJA_DESKTOP_WINDOW
             (g_object_new (caja_desktop_window_get_type (),
                            "app", application,
                            "width_request", width_request,
                            "height_request", height_request,
                            "decorated", FALSE,
                            NULL));

    /* GTK4: GtkWindow has no "screen" property; set the display instead */
    gtk_window_set_display (GTK_WINDOW (window), display);

    /* TODO: GTK4 - gtk_window_move() was removed; windows cannot be
     * positioned programmatically anymore. */

    /* Stop wrong desktop window size in GTK 3.20*/
    /* We don't want to set a default size, which the parent does, since this */
    /* will cause the desktop window to open at the wrong size in gtk 3.20 */
    gtk_window_set_default_size (GTK_WINDOW (window), -1, -1);

    /*For wayland only
     *Code taken from gtk-layer-shell simple-example.c
     */
#if defined(HAVE_WAYLAND) && defined(GDK_WINDOWING_WAYLAND)
    if (GDK_IS_WAYLAND_DISPLAY (display))
    {
        GtkWindow *gtkwin;
        gtkwin = (GTK_WINDOW(window));

        /* Before the window is first realized, set it up to be a layer surface */
        gtk_layer_init_for_window (gtkwin);

        /* Order below normal windows */
        gtk_layer_set_layer (gtkwin, GTK_LAYER_SHELL_LAYER_BACKGROUND);

        gtk_layer_set_namespace (gtkwin, "desktop");

        /*Anchor the desktop to all four corners
         *This is much simpler than on x11 and
         *should always render the desktop across
         *all of the screen
         */
        gtk_layer_set_anchor (gtkwin, GTK_LAYER_SHELL_EDGE_TOP, TRUE);
        gtk_layer_set_anchor (gtkwin, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
        gtk_layer_set_anchor (gtkwin, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
        gtk_layer_set_anchor (gtkwin, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);

        /*Enable keyboard use on the desktop*/
        gtk_layer_set_keyboard_mode (gtkwin, GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);

        /* Layer-shell effective geometry excludes the exclusive zones of
         * higher layers (panels). The desktop should cover the whole
         * output so icon positions match physical screen coordinates;
         * counteract the insets with negative margins. The workarea is
         * not exposed by GDK; query it via wayfire IPC when available.
         */
        {
            GdkRectangle geom = { 0 }, workarea = { 0 }, out_geom = { 0 };
            GdkMonitor  *monitor = caja_desktop_window_get_monitor (display);

            if (monitor != NULL)
                gdk_monitor_get_geometry (monitor, &geom);
            if (!caja_wayland_get_workarea (&geom, &workarea, &out_geom))
            {
                workarea = geom;
                out_geom = geom;
            }
            /* When the monitor list is unavailable the IPC output
             * geometry is the best approximation of the surface's
             * output geometry for computing the exclusive-zone
             * insets. */
            if (geom.width <= 0)
                geom = out_geom;

            gtk_layer_set_margin (gtkwin, GTK_LAYER_SHELL_EDGE_TOP,
                                  geom.y - workarea.y);
            gtk_layer_set_margin (gtkwin, GTK_LAYER_SHELL_EDGE_BOTTOM,
                                  (workarea.y + workarea.height) -
                                  (geom.y + geom.height));
            gtk_layer_set_margin (gtkwin, GTK_LAYER_SHELL_EDGE_LEFT,
                                  geom.x - workarea.x);
            gtk_layer_set_margin (gtkwin, GTK_LAYER_SHELL_EDGE_RIGHT,
                                  (workarea.x + workarea.width) -
                                  (geom.x + geom.width));
        }
    }
#endif
    /* Special sawmill setting*/
#ifdef GDK_WINDOWING_X11
    if (GDK_IS_X11_DISPLAY (display))
        gtk_widget_realize (GTK_WIDGET (window));
    else
#endif /* GDK_WINDOWING_X11 */
        gtk_widget_set_visible (GTK_WIDGET (window), TRUE);

#ifdef GDK_WINDOWING_X11
    {
        GdkSurface *gdkwin;
        GtkNative *native = gtk_widget_get_native (GTK_WIDGET (window));
        gdkwin = native != NULL ? gtk_native_get_surface (native) : NULL;
        if ((GDK_IS_X11_DISPLAY (display)) && (gdkwin != NULL))
        {
            Display *disp = GDK_DISPLAY_XDISPLAY (gdk_surface_get_display (gdkwin));
            XClassHint *xch = XAllocClassHint ();
            xch->res_name = "desktop_window";
            xch->res_class = "Caja";
            XSetClassHint (disp, gdk_x11_surface_get_xid (gdkwin), xch);
            XFree(xch);
        }
    }
#endif /* GDK_WINDOWING_X11 */

    gtk_window_set_title (GTK_WINDOW (window), _("Desktop"));

    g_signal_connect (window, "close-request", G_CALLBACK (caja_desktop_window_close_request), NULL);

    /* Point window at the desktop folder.
     * Note that caja_desktop_window_init is too early to do this.
     */
    caja_desktop_window_update_directory (window);

    return window;
}

static void
map (GtkWidget *widget)
{
    /* Chain up to realize our children */
    GTK_WIDGET_CLASS (caja_desktop_window_parent_class)->map (widget);

    /* TODO: GTK4 - gdk_window_lower() has no equivalent for
     * GdkSurface; on X11 this can be done with XLowerWindow. */
}

static void
unrealize (GtkWidget *widget)
{
    CajaDesktopWindow *window;
    CajaDesktopWindowPrivate *details;
    GdkDisplay *display;

    window = CAJA_DESKTOP_WINDOW (widget);
    details = window->details;
    display = gtk_widget_get_display (widget);

    /*Avoid root window on wayland-it's not supposed to work*/
#ifdef GDK_WINDOWING_X11
    if (GDK_IS_X11_DISPLAY (display))
    {
        Display *xdisplay = gdk_x11_display_get_xdisplay (display);
        Window root = gdk_x11_display_get_xrootwindow (display);

        XDeleteProperty (xdisplay, root,
                         XInternAtom (xdisplay, "CAJA_DESKTOP_WINDOW_ID", True));
    }
#endif /* GDK_WINDOWING_X11 */

    if (details->size_changed_id != 0) {
        /* The handler lives on the monitors GListModel, not the display. */
        GListModel *monitors = gdk_display_get_monitors (display);
        if (monitors != NULL)
            g_signal_handler_disconnect (monitors, details->size_changed_id);
        details->size_changed_id = 0;
    }

    GTK_WIDGET_CLASS (caja_desktop_window_parent_class)->unrealize (widget);
}

#ifdef GDK_WINDOWING_X11
/*This should only be reached in x11*/
static void
set_wmspec_desktop_hint (GtkWindow *gtkwindow)
{
    GtkNative *native = gtk_widget_get_native (GTK_WIDGET (gtkwindow));
    GdkSurface *surface;
    GdkDisplay *display;
    Display *xdisplay;
    Window root, xid;
    Atom type_atom, hint_atom;
    Atom atoms[1];

    if (native == NULL)
        return;

    surface = gtk_native_get_surface (native);
    display = gdk_surface_get_display (surface);
    xdisplay = gdk_x11_display_get_xdisplay (display);
    xid = gdk_x11_surface_get_xid (surface);
    root = gdk_x11_display_get_xrootwindow (display);

    type_atom = XInternAtom (xdisplay, "_NET_WM_WINDOW_TYPE", False);
    hint_atom = XInternAtom (xdisplay, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
    atoms[0] = hint_atom;

    XChangeProperty (xdisplay, xid, type_atom, XA_ATOM, 32,
                     PropModeReplace, (unsigned char *) atoms, 1);
}

/*This should only be reached in x11*/
static void
set_desktop_window_id (CajaDesktopWindow *window,
                       GtkWindow           *gtkwindow)
{
    /* Tuck the desktop windows xid in the root to indicate we own the desktop in x11 */
    GtkNative *native = gtk_widget_get_native (GTK_WIDGET (gtkwindow));
    GdkSurface *surface;
    GdkDisplay *display;
    Display *xdisplay;
    Window root, window_xid;
    Atom id_atom;

    if (native == NULL)
        return;

    surface = gtk_native_get_surface (native);
    display = gdk_surface_get_display (surface);
    xdisplay = gdk_x11_display_get_xdisplay (display);
    window_xid = gdk_x11_surface_get_xid (surface);
    root = gdk_x11_display_get_xrootwindow (display);

    id_atom = XInternAtom (xdisplay, "CAJA_DESKTOP_WINDOW_ID", False);
    XChangeProperty (xdisplay, root, id_atom, XA_WINDOW, 32,
                     PropModeReplace, (unsigned char *) &window_xid, 1);
}
#endif /* GDK_WINDOWING_X11 */

static void
realize (GtkWidget *widget)
{
    CajaDesktopWindow *window;
    CajaDesktopWindowPrivate *details;
    window = CAJA_DESKTOP_WINDOW (widget);
    details = window->details;
    GdkDisplay *display;

    display = gtk_widget_get_display (widget);
#ifdef GDK_WINDOWING_X11
    if (GDK_IS_X11_DISPLAY (display))
    {
        /* TODO: GTK4 removed gtk_widget_set_events(); configure an
         * event controller if keyboard events are still needed. */
    }
#endif /* GDK_WINDOWING_X11 */

    /*Do the work of realizing. */
    GTK_WIDGET_CLASS (caja_desktop_window_parent_class)->realize (widget);

    /* This is the new way to set up the desktop window in x11 but not for wayland */
#ifdef GDK_WINDOWING_X11
    display = gtk_widget_get_display (widget);
    if (GDK_IS_X11_DISPLAY (display))
    {
        set_wmspec_desktop_hint (GTK_WINDOW (window));
        set_desktop_window_id (window, GTK_WINDOW (window));
    }
#endif /* GDK_WINDOWING_X11 */

    /* GTK4: GdkDisplay has no "monitors-changed"; watch the monitors
     * GListModel's "items-changed" instead. */
    {
        GListModel *monitors = gdk_display_get_monitors (display);
        if (monitors != NULL)
            details->size_changed_id =
                g_signal_connect (monitors, "items-changed",
                                  G_CALLBACK (desktop_window_monitors_changed_cb),
                                  window);
    }
}

/* Should only reached in x11*/
static void
draw (GtkWidget   *widget,
      GtkSnapshot *snapshot)
{
    cairo_t *cr;
    graphene_rect_t bounds;
    int width = 0, height = 0;
    GtkWidget *child;

    width = gtk_widget_get_size (widget, GTK_ORIENTATION_HORIZONTAL);
    height = gtk_widget_get_size (widget, GTK_ORIENTATION_VERTICAL);
    graphene_rect_init (&bounds, 0, 0, width, height);

    cr = gtk_snapshot_append_cairo (snapshot, &bounds);

#ifdef GDK_WINDOWING_X11
    g_assert (GDK_IS_X11_DISPLAY (gdk_display_get_default()));
#endif /* GDK_WINDOWING_X11 */
    eel_background_draw (widget, cr);
    cairo_destroy (cr);

    /* Draw the window's content child (icon container) */
    child = gtk_window_get_child (GTK_WINDOW (widget));
    if (child != NULL)
        gtk_widget_snapshot_child (widget, child, snapshot);
}

static CajaIconInfo *
real_get_icon (CajaWindow *window,
               CajaWindowSlot *slot)
{
    gint scale = gtk_widget_get_scale_factor (GTK_WIDGET (window));
    return caja_icon_info_lookup_from_name (CAJA_ICON_DESKTOP, 48, scale);
}

static void
caja_desktop_window_class_init (CajaDesktopWindowClass *klass)
{
    GtkWidgetClass *wclass = GTK_WIDGET_CLASS (klass);
    CajaWindowClass *nclass = CAJA_WINDOW_CLASS (klass);

    wclass->realize = realize;
    wclass->unrealize = unrealize;
    wclass->map = map;
   /*Drawing the desktop background from here gives a black background in wayland
    *So manage desktop background from the icon container as in navigation windows
    */
#ifdef GDK_WINDOWING_X11
    if (GDK_IS_X11_DISPLAY (gdk_display_get_default()))
        wclass->snapshot = draw;
#endif /* GDK_WINDOWING_X11 */

    gtk_widget_class_set_accessible_role (wclass, GTK_ACCESSIBLE_ROLE_WINDOW);

    nclass->window_type = CAJA_WINDOW_DESKTOP;
    nclass->get_icon = real_get_icon;
}

gboolean
caja_desktop_window_loaded (CajaDesktopWindow *window)
{
    return window->details->loaded;
}
