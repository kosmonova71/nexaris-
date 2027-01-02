/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2026 Nexaris Developers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"

#include <glib.h>
#include <glib/gi18n.h>
#include <gdk/gdk.h>
#include <gdk/wayland/gdkwayland.h>
#include <gdk/wayland/gdkwaylandsurface.h>
#include <gtk/gtk.h>
#include <wayland-client.h>

#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <gtk4-layer-shell.h>

#define Nexaris_DESKTOP_USE_UNSTABLE_API
#include <libnexaris-desktop/nexaris-bg.h>

#include "msd-background-manager-wayland.h"

static cairo_surface_t *
nexaris_pixbuf_to_cairo_surface (const GdkPixbuf *pixbuf)
{
    cairo_surface_t *surface;
    const guchar *src;
    guchar *dst;
    int sw, sh, src_stride, dst_stride, row, col;
    gboolean has_alpha;

    if (pixbuf == NULL)
        return NULL;
    sw = gdk_pixbuf_get_width (pixbuf);
    sh = gdk_pixbuf_get_height (pixbuf);
    if (sw <= 0 || sh <= 0)
        return NULL;
    surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, sw, sh);
    dst = cairo_image_surface_get_data (surface);
    dst_stride = cairo_image_surface_get_stride (surface);
    src = gdk_pixbuf_get_pixels (pixbuf);
    src_stride = gdk_pixbuf_get_rowstride (pixbuf);
    has_alpha = gdk_pixbuf_get_has_alpha (pixbuf);
    for (row = 0; row < sh; row++)
    {
        const guchar *sp = src + row * src_stride;
        guint32 *dp = (guint32 *) (dst + row * dst_stride);
        for (col = 0; col < sw; col++)
        {
            const guchar *px = sp + col * gdk_pixbuf_get_n_channels (pixbuf);
            guint a = has_alpha ? px[3] : 255;
            dp[col] = (a << 24) | (((guint) px[0] * a / 255) << 16) |
                      (((guint) px[1] * a / 255) << 8) | ((guint) px[2] * a / 255);
        }
    }
    cairo_surface_mark_dirty (surface);
    return surface;
}

struct _MsdBackgroundManagerWayland
{
	GdkDisplay   *display;
	GSettings    *settings;
	NexarisBG       *bg;
	GPtrArray    *monitor_windows;
	gboolean      caja_desktop_active;
};

typedef struct
{
	GtkWidget                 *window;
	GdkMonitor                *monitor;
	MsdBackgroundManagerWayland *manager;
	cairo_surface_t           *surface;
	cairo_surface_t           *fading_surface;
	cairo_surface_t           *end_surface;
	guint                      fade_timeout_id;
	gdouble                    fade_start_time;
	gdouble                    fade_total_duration;
	gboolean                   fade_is_first_frame;
	int                        width;
	int                        height;
	guint                      resize_idle_id;
} MonitorWindow;

static void
free_monitor_window_surface (MonitorWindow *mw)
{
	if (mw->surface != NULL) {
		cairo_surface_destroy (mw->surface);
		mw->surface = NULL;
	}
}

static gdouble
get_current_time (void)
{
	return g_get_monotonic_time () / 1000000.0;
}

/* Check the GSettings key that indicates whether Caja is configured to
 * draw desktop icons. When this is enabled Caja draws the desktop itself
 * so we must not create our own layer-shell background windows.
 */
static gboolean
caja_desktop_is_showing (MsdBackgroundManagerWayland *manager)
{
	return g_settings_get_boolean (manager->settings, Nexaris_BG_KEY_SHOW_DESKTOP);
}

static gboolean
animations_are_disabled (MonitorWindow *mw G_GNUC_UNUSED)
{
	GtkSettings *settings;
	gboolean    enabled;

	settings = gtk_settings_get_default ();
	if (settings == NULL)
		return TRUE;

	g_object_get (settings, "gtk-enable-animations", &enabled, NULL);

	return !enabled;
}

static void
cancel_fade (MonitorWindow *mw)
{
	if (mw->fade_timeout_id == 0)
		return;

	g_source_remove (mw->fade_timeout_id);
	mw->fade_timeout_id = 0;
}

static void
on_fade_finished (MonitorWindow *mw)
{
	cairo_t *cr;

	mw->fade_timeout_id = 0;

	if (mw->fading_surface == NULL || mw->end_surface == NULL) {
		if (mw->end_surface != NULL) {
			cairo_surface_destroy (mw->end_surface);
			mw->end_surface = NULL;
		}
		return;
	}

	cr = cairo_create (mw->fading_surface);
	cairo_set_source_surface (cr, mw->end_surface, 0, 0);
	cairo_paint (cr);
	cairo_destroy (cr);

	cairo_surface_destroy (mw->end_surface);
	mw->end_surface = NULL;

	free_monitor_window_surface (mw);
	mw->surface = mw->fading_surface;
	mw->fading_surface = NULL;

	gtk_widget_queue_draw (mw->window);
}

static gboolean
on_fade_tick (MonitorWindow *mw)
{
	gdouble         now, percent_done;
	cairo_t        *cr;
	cairo_status_t  status;

	if (mw->fading_surface == NULL || mw->end_surface == NULL)
		return FALSE;

	now = get_current_time ();
	percent_done = (now - mw->fade_start_time) / mw->fade_total_duration;
	percent_done = CLAMP (percent_done, 0.0, 1.0);

	/* If it's taking a long time to get to the first frame,
	 * then lengthen the duration, so the user will get to see
	 * the effect.
	 */
	if (mw->fade_is_first_frame && percent_done > .33) {
		mw->fade_is_first_frame = FALSE;
		mw->fade_total_duration *= 1.5;
		return TRUE;
	}

	if (animations_are_disabled (mw)) {
		on_fade_finished (mw);
		return FALSE;
	}

	/* Accumulate the end surface in place, so the fade is
	 * exponential rather than linear (looks good, matches X11).
	 */
	cr = cairo_create (mw->fading_surface);
	cairo_set_source_surface (cr, mw->end_surface, 0, 0);
	cairo_paint_with_alpha (cr, percent_done);
	status = cairo_status (cr);
	cairo_destroy (cr);

	if (status == CAIRO_STATUS_SUCCESS)
		gtk_widget_queue_draw (mw->window);

	return percent_done <= .99;
}

static void
set_surface_instantly (MonitorWindow *mw, cairo_surface_t *new_surface)
{
	if (mw->fade_timeout_id != 0) {
		if (mw->fading_surface != NULL) {
			cairo_surface_destroy (mw->fading_surface);
			mw->fading_surface = NULL;
		}
		if (mw->end_surface != NULL) {
			cairo_surface_destroy (mw->end_surface);
			mw->end_surface = NULL;
		}
		g_source_remove (mw->fade_timeout_id);
		mw->fade_timeout_id = 0;
	}
	free_monitor_window_surface (mw);
	mw->surface = new_surface;
	gtk_widget_queue_draw (mw->window);
}

static void
start_or_continue_fade (MsdBackgroundManagerWayland *manager,
			MonitorWindow               *mw,
			cairo_surface_t             *new_surface)
{
	gboolean fade_enabled;
	gboolean animations_enabled;
	cairo_t *cr;
	GSource *source;

	fade_enabled = g_settings_get_boolean (manager->settings,
					       Nexaris_BG_KEY_BACKGROUND_FADE);
	animations_enabled = !animations_are_disabled (mw);

	if (!fade_enabled || !animations_enabled || mw->surface == NULL) {
		/* No fade: swap instantly. This also covers the first render
		 * after startup.
		 */
		set_surface_instantly (mw, new_surface);
		return;
	}

	/* If a fade is already running, restart from the current blended
	 * state (its completion commits the blend into mw->surface).
	 */
	cancel_fade (mw);

	if (mw->fading_surface != NULL) {
		cairo_surface_t *old_fading_surface = mw->fading_surface;

		mw->fading_surface = cairo_surface_create_similar (old_fading_surface,
								   cairo_surface_get_content (old_fading_surface),
								   mw->width, mw->height);
		cr = cairo_create (mw->fading_surface);
		cairo_set_source_surface (cr, old_fading_surface, 0, 0);
		cairo_paint (cr);
		cairo_destroy (cr);
		cairo_surface_destroy (old_fading_surface);
	} else {
		mw->fading_surface = cairo_surface_create_similar (mw->surface,
								   cairo_surface_get_content (mw->surface),
								   mw->width, mw->height);
		cr = cairo_create (mw->fading_surface);
		cairo_set_source_surface (cr, mw->surface, 0, 0);
		cairo_paint (cr);
		cairo_destroy (cr);
	}

	if (mw->end_surface != NULL)
		cairo_surface_destroy (mw->end_surface);

	mw->end_surface = new_surface;
	mw->fade_start_time = get_current_time ();
	mw->fade_total_duration = 0.75;
	mw->fade_is_first_frame = TRUE;

	source = g_timeout_source_new (1000 / 60.0);
	g_source_set_callback (source, (GSourceFunc) on_fade_tick, mw,
			       (GDestroyNotify) on_fade_finished);
	mw->fade_timeout_id = g_source_attach (source, NULL);
	g_source_unref (source);

	gtk_widget_queue_draw (mw->window);
}

static void
render_surface_at_size (MsdBackgroundManagerWayland *manager,
			MonitorWindow               *mw,
			int                          width,
			int                          height,
			gboolean                     animate)
{
	GdkPixbuf       *pixbuf;
	cairo_surface_t *new_surface;
	cairo_t         *cr;

	if (width <= 0 || height <= 0)
		return;

	pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8,
				 width, height);
	if (pixbuf == NULL) {
		g_warning ("msd-background-wayland: unable to create %dx%d pixbuf",
			   width, height);
		return;
	}

	nexaris_bg_draw (manager->bg, pixbuf, NULL, FALSE);

	new_surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
						  width, height);
	cr = cairo_create (new_surface);
	{ cairo_surface_t *nexaris_src = nexaris_pixbuf_to_cairo_surface (pixbuf); cairo_set_source_surface (cr, nexaris_src, 0, 0); cairo_surface_destroy (nexaris_src); }
	cairo_paint (cr);
	cairo_destroy (cr);

	g_object_unref (pixbuf);

	mw->width = width;
	mw->height = height;

	if (animate)
		start_or_continue_fade (manager, mw, new_surface);
	else
		set_surface_instantly (mw, new_surface);
}

static void
render_surface_for_monitor (MsdBackgroundManagerWayland *manager,
			    MonitorWindow               *mw,
			    gboolean                     animate)
{
	GdkRectangle rect;

	gdk_monitor_get_geometry (mw->monitor, &rect);
	render_surface_at_size (manager, mw, rect.width, rect.height, animate);
}

static gboolean
rerender_on_resize_idle (MonitorWindow *mw)
{
	mw->resize_idle_id = 0;

	if (mw->surface == NULL)
		return FALSE;

	g_debug ("msd-background-wayland: widget resized to %dx%d, re-rendering",
		 mw->width, mw->height);
	render_surface_at_size (mw->manager, mw,
				mw->width, mw->height, FALSE);
	gtk_widget_queue_draw (mw->window);

	return FALSE;
}

static void
on_draw_area_draw (GtkDrawingArea *area G_GNUC_UNUSED,
		   cairo_t        *cr,
		   int             width,
		   int             height,
		   gpointer        data)
{
	MonitorWindow  *mw = data;
	cairo_surface_t *src;

	/* The layer surface is anchored to the output edges, so when the
	 * output resolution or scale changes the compositor resizes the
	 * window. GTK4 has no size-allocate signal, so detect the size
	 * change here and re-render at the new size so the wallpaper
	 * adapts even if no monitors-changed event arrives.
	 */
	if ((width > 0 && height > 0) &&
	    (width != mw->width || height != mw->height) &&
	    mw->resize_idle_id == 0) {
		mw->width = width;
		mw->height = height;
		mw->resize_idle_id = g_idle_add ((GSourceFunc) rerender_on_resize_idle, mw);
	}

	if (mw->surface == NULL && mw->fading_surface == NULL)
		return;

	src = (mw->fading_surface != NULL) ? mw->fading_surface : mw->surface;

	if (width <= 0 || height <= 0)
		return;

	cairo_save (cr);
	cairo_scale (cr,
		     width / (gdouble) cairo_image_surface_get_width (src),
		     height / (gdouble) cairo_image_surface_get_height (src));
	cairo_set_source_surface (cr, src, 0, 0);
	cairo_paint (cr);
	cairo_restore (cr);
}

static void
redraw_all (MsdBackgroundManagerWayland *manager)
{
	guint i;

	for (i = 0; i < manager->monitor_windows->len; i++) {
		MonitorWindow *mw = g_ptr_array_index (manager->monitor_windows, i);
		render_surface_for_monitor (manager, mw, TRUE);
		gtk_widget_queue_draw (mw->window);
	}
}

static void
on_window_destroy (GtkWidget     *widget G_GNUC_UNUSED,
		   MonitorWindow *mw)
{
	/* The window can be destroyed outside destroy_all_monitor_windows
	 * (e.g. the compositor dropping the layer surface), so remove the
	 * entry here to keep the array free of stale pointers.
	 */
	if (mw->manager != NULL && mw->manager->monitor_windows != NULL) {
		guint i;

		for (i = 0; i < mw->manager->monitor_windows->len; i++) {
			if (g_ptr_array_index (mw->manager->monitor_windows, i) == mw) {
				g_ptr_array_remove_index (mw->manager->monitor_windows, i);
				break;
			}
		}
	}

	if (mw->resize_idle_id != 0) {
		g_source_remove (mw->resize_idle_id);
		mw->resize_idle_id = 0;
	}
	if (mw->fade_timeout_id != 0) {
		/* Make on_fade_finished a no-op, then drop the source */
		if (mw->fading_surface != NULL) {
			cairo_surface_destroy (mw->fading_surface);
			mw->fading_surface = NULL;
		}
		if (mw->end_surface != NULL) {
			cairo_surface_destroy (mw->end_surface);
			mw->end_surface = NULL;
		}
		g_source_remove (mw->fade_timeout_id);
		mw->fade_timeout_id = 0;
	}
	free_monitor_window_surface (mw);
	if (mw->monitor != NULL)
		g_object_unref (mw->monitor);
	g_free (mw);
}

static void
set_input_region_empty (GtkWidget *window)
{
	GtkNative   *native;
	GdkSurface  *surface;
	struct wl_surface *wl_surface;

	native = gtk_widget_get_native (window);
	if (native == NULL)
		return;

	surface = gtk_native_get_surface (native);
	if (surface == NULL || !GDK_IS_WAYLAND_SURFACE (surface))
		return;

	wl_surface = gdk_wayland_surface_get_wl_surface (surface);
	if (wl_surface != NULL)
		wl_surface_set_input_region (wl_surface, NULL);
}

static void
on_window_realize (GtkWidget     *widget G_GNUC_UNUSED,
		   MonitorWindow *mw G_GNUC_UNUSED)
{
	/* The wl_surface only exists once the window is realized. */
	set_input_region_empty (mw->window);
}

/* ------------------------------------------------------------------ */
/* Wayfire IPC: per-output workarea                                    */
/* ------------------------------------------------------------------ */
/*
 * Layer-shell positions surfaces inside the layer's effective geometry,
 * which excludes the exclusive zones claimed by higher layers (panels,
 * docks). A wallpaper should cover the whole output, so we need those
 * insets to counteract them with negative margins. No standard Wayland
 * protocol exposes the workarea; wayfire provides it through its JSON
 * IPC socket ($WAYFIRE_SOCKET, 4-byte little-endian length + payload).
 * When the socket is absent (other compositors) we fall back to zero
 * insets.
 */

static int
ipc_connect (void)
{
	const gchar   *path = g_getenv ("WAYFIRE_SOCKET");
	gchar          fallback[512];
	struct sockaddr_un addr;
	int            fd;

	if (path == NULL) {
		const gchar *runtime = g_getenv ("XDG_RUNTIME_DIR");
		const gchar *display = g_getenv ("WAYLAND_DISPLAY");
		int          i;

		if (runtime == NULL || display == NULL)
			return -1;
		/* nexaris-compositor- first: that is the compositor shipped
		 * here; wayfire- covers upstream builds. */
		for (i = 0; i < 2; i++) {
			g_snprintf (fallback, sizeof (fallback),
				    "%s/%s-%s-.socket", runtime,
				    i == 0 ? "nexaris-compositor" : "wayfire",
				    display);
			fd = socket (AF_UNIX, SOCK_STREAM, 0);
			if (fd < 0)
				return -1;

			memset (&addr, 0, sizeof (addr));
			addr.sun_family = AF_UNIX;
			g_strlcpy (addr.sun_path, fallback, sizeof (addr.sun_path));

			if (connect (fd, (struct sockaddr *) &addr, sizeof (addr)) == 0)
				return fd;

			close (fd);
		}

		/* Some compositor builds use an IPC socket name that does not
		 * include WAYLAND_DISPLAY verbatim. Last-resort scan, matching
		 * the same naming filters used by the panel and shared IPC client.
		 */
		if (runtime != NULL) {
			GDir *dir = g_dir_open (runtime, 0, NULL);
			const gchar *name;

			if (dir != NULL) {
				while ((name = g_dir_read_name (dir)) != NULL) {
					gchar *candidate_path;

					if ((!g_str_has_prefix (name, "nexaris-compositor-") &&
					     !g_str_has_prefix (name, "wayfire-")) ||
					    !g_str_has_suffix (name, ".socket"))
						continue;

					candidate_path = g_build_filename (runtime, name, NULL);
					fd = socket (AF_UNIX, SOCK_STREAM, 0);
					if (fd >= 0) {
						memset (&addr, 0, sizeof (addr));
						addr.sun_family = AF_UNIX;
						g_strlcpy (addr.sun_path, candidate_path,
							   sizeof (addr.sun_path));

						if (connect (fd, (struct sockaddr *) &addr,
							     sizeof (addr)) == 0) {
							g_free (candidate_path);
							g_dir_close (dir);
							return fd;
						}
						close (fd);
					}
					g_free (candidate_path);
				}
				g_dir_close (dir);
			}
		}
		return -1;
	}

	fd = socket (AF_UNIX, SOCK_STREAM, 0);
	if (fd < 0)
		return -1;

	memset (&addr, 0, sizeof (addr));
	addr.sun_family = AF_UNIX;
	g_strlcpy (addr.sun_path, path, sizeof (addr.sun_path));

	if (connect (fd, (struct sockaddr *) &addr, sizeof (addr)) < 0) {
		close (fd);
		return -1;
	}

	return fd;
}

static gchar *
ipc_query (const gchar *method)
{
	gchar         req[256];
	gchar        *payload = NULL;
	guint32       len, rlen;
	struct timeval tv = { 1, 0 };
	int           fd, n;
	gsize         payload_len = 0;

	fd = ipc_connect ();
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
json_find_object (const gchar *start, const gchar *end, const gchar *key)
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
json_match_brace (const gchar *open, const gchar *end)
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
json_rect_in_object (const gchar *open, const gchar *end,
		     const gchar *obj_key,
		     GdkRectangle *rect)
{
	const gchar *obj, *obj_end, *p;

	obj = json_find_object (open, end, obj_key);
	if (obj == NULL)
		return FALSE;
	obj_end = json_match_brace (obj, end);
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
ipc_get_workarea (const GdkRectangle *geom,
		  GdkRectangle       *workarea)
{
	gchar       *json, *p, *end;
	gboolean     found = FALSE;

	json = ipc_query ("window-rules/list-outputs");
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

		obj_end = json_match_brace (p, end);
		if (obj_end == NULL)
			break;

		if (json_rect_in_object (p, obj_end, "geometry", &o_geom) &&
		    json_rect_in_object (p, obj_end, "workarea", &o_work) &&
		    o_geom.x == geom->x && o_geom.y == geom->y &&
		    o_geom.width == geom->width && o_geom.height == geom->height) {
			*workarea = o_work;
			found = TRUE;
			break;
		}

		p = (gchar *) (obj_end + 1);
	}

	g_free (json);
	return found;
}

static MonitorWindow *
create_monitor_window (MsdBackgroundManagerWayland *manager,
		       GdkMonitor                  *monitor)
{
	MonitorWindow *mw;
	GtkWidget     *window;
	GtkWidget     *draw_area;
	GdkRectangle   rect, workarea;
	int            zone_top, zone_bottom, zone_left, zone_right;
	guint          i;

	gdk_monitor_get_geometry (monitor, &rect);

	/* The compositor's workarea (output minus layer-shell exclusive
	 * zones) is not exposed by GDK; query it via wayfire IPC when
	 * available. Without it we cannot know the panel insets, so fall
	 * back to zero margins and let the surface sit inside the
	 * effective geometry.
	 */
	if (!ipc_get_workarea (&rect, &workarea))
		workarea = rect;

	/* Layer-shell effective geometry excludes the exclusive zones of
	 * higher layers (panels, docks). A wallpaper should cover the whole
	 * output, so counteract those insets with negative margins.
	 */
	zone_top    = workarea.y - rect.y;
	zone_left   = workarea.x - rect.x;
	zone_bottom = (rect.y + rect.height) - (workarea.y + workarea.height);
	zone_right  = (rect.x + rect.width) - (workarea.x + workarea.width);

	window = gtk_window_new ();
	gtk_window_set_default_size (GTK_WINDOW (window), rect.width, rect.height);
	gtk_window_set_resizable (GTK_WINDOW (window), FALSE);

	g_debug ("msd-background-wayland: monitor %dx%d at %d,%d zones t%d b%d l%d r%d",
		 rect.width, rect.height, rect.x, rect.y,
		 zone_top, zone_bottom, zone_left, zone_right);

	gtk_layer_init_for_window (GTK_WINDOW (window));
	gtk_layer_set_layer (GTK_WINDOW (window), GTK_LAYER_SHELL_LAYER_BACKGROUND);
	gtk_layer_set_namespace (GTK_WINDOW (window), "nexaris-background");
	gtk_layer_set_monitor (GTK_WINDOW (window), monitor);
	for (i = 0; i < GTK_LAYER_SHELL_EDGE_ENTRY_NUMBER; i++)
		gtk_layer_set_anchor (GTK_WINDOW (window), i, TRUE);
	gtk_layer_set_margin (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_TOP,
			      -zone_top);
	gtk_layer_set_margin (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_BOTTOM,
			      -zone_bottom);
	gtk_layer_set_margin (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_LEFT,
			      -zone_left);
	gtk_layer_set_margin (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_RIGHT,
			      -zone_right);
	gtk_layer_set_keyboard_mode (GTK_WINDOW (window), GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);

	/* GTK4 has no window-level draw signal; render into a
	 * GtkDrawingArea that fills the layer window.
	 */
	draw_area = gtk_drawing_area_new ();
	gtk_widget_set_hexpand (draw_area, TRUE);
	gtk_widget_set_vexpand (draw_area, TRUE);
	gtk_widget_set_halign (draw_area, GTK_ALIGN_FILL);
	gtk_widget_set_valign (draw_area, GTK_ALIGN_FILL);
	gtk_window_set_child (GTK_WINDOW (window), draw_area);

	mw = g_new0 (MonitorWindow, 1);
	mw->window = window;
	mw->monitor = g_object_ref (monitor);
	mw->manager = manager;
	mw->width = rect.width;
	mw->height = rect.height;

	gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (draw_area),
					 on_draw_area_draw, mw, NULL);
	g_signal_connect (window, "realize", G_CALLBACK (on_window_realize), mw);
	g_signal_connect (window, "destroy", G_CALLBACK (on_window_destroy), mw);

	/* Track the window before presenting it: if the compositor drops
	 * the surface immediately, on_window_destroy removes the entry.
	 */
	g_ptr_array_add (manager->monitor_windows, mw);

	gtk_window_present (GTK_WINDOW (window));

	return mw;
}

static void
destroy_all_monitor_windows (MsdBackgroundManagerWayland *manager)
{
	/* on_window_destroy removes each entry from the array as the
	 * window is destroyed, so always destroy index 0.
	 */
	while (manager->monitor_windows->len > 0) {
		MonitorWindow *mw = g_ptr_array_index (manager->monitor_windows, 0);
		gtk_window_destroy (GTK_WINDOW (mw->window));
	}
}

static void
rebuild_monitor_windows (MsdBackgroundManagerWayland *manager)
{
	GdkDisplay   *display = manager->display;
	GListModel   *monitors;
	guint         n_monitors;
	guint         i;

	destroy_all_monitor_windows (manager);

	/* Caja's desktop window (layer "desktop", BACKGROUND) owns the
	 * wallpaper and icons. When the "show-desktop-icons" setting is
	 * enabled we must not map our own layer windows, or we would
	 * cover it.
	 */
	if (caja_desktop_is_showing (manager)) {
		manager->caja_desktop_active = TRUE;
		g_debug ("msd-background-wayland: caja desktop detected, background disabled");
		return;
	}
	manager->caja_desktop_active = FALSE;

	monitors = gdk_display_get_monitors (display);
	if (monitors == NULL)
		return;

	n_monitors = g_list_model_get_n_items (monitors);
	for (i = 0; i < n_monitors; i++) {
		GdkMonitor *monitor;

		monitor = g_list_model_get_item (monitors, i);
		if (monitor == NULL)
			continue;

		create_monitor_window (manager, monitor);
		g_object_unref (monitor);
	}
}

static void
on_show_desktop_icons_changed (GSettings                  *settings G_GNUC_UNUSED,
			       const gchar                *key G_GNUC_UNUSED,
			       MsdBackgroundManagerWayland *manager)
{
	gboolean active;

	active = caja_desktop_is_showing (manager);
	if (active == manager->caja_desktop_active)
		return;

	manager->caja_desktop_active = active;

	if (active) {
		g_debug ("msd-background-wayland: caja desktop icons enabled, hiding background");
		destroy_all_monitor_windows (manager);
	} else {
		g_debug ("msd-background-wayland: caja desktop icons disabled, showing background");
		rebuild_monitor_windows (manager);
		redraw_all (manager);
	}
}

static void
on_monitors_changed (GListModel                    *model G_GNUC_UNUSED,
		     guint                        position G_GNUC_UNUSED,
		     guint                        removed G_GNUC_UNUSED,
		     guint                        added G_GNUC_UNUSED,
		     MsdBackgroundManagerWayland *manager)
{
	GListModel *monitors = gdk_display_get_monitors (manager->display);
	guint       n_monitors = monitors ? g_list_model_get_n_items (monitors) : 0;
	guint       i;

	/* A monitor set change (added/removed) requires recreating the
	 * layer windows. A pure geometry/scale change (e.g. the compositor
	 * output is being resized) keeps the same window count, so just
	 * re-render in place at the new size - destroying and recreating
	 * windows mid-resize races with the compositor and leaves the
	 * wallpaper missing.
	 */
	if (n_monitors != manager->monitor_windows->len) {
		g_debug ("msd-background-wayland: monitors changed, rebuilding (%u monitors)",
			 n_monitors);
		rebuild_monitor_windows (manager);
		redraw_all (manager);
		return;
	}

	g_debug ("msd-background-wayland: monitors changed, re-rendering in place (%u monitors)",
		 n_monitors);

	for (i = 0; i < manager->monitor_windows->len; i++) {
		MonitorWindow *mw = g_ptr_array_index (manager->monitor_windows, i);
		render_surface_for_monitor (manager, mw, FALSE);
		gtk_widget_queue_draw (mw->window);
	}
}

static void
on_bg_changed (NexarisBG                       *bg G_GNUC_UNUSED,
	       MsdBackgroundManagerWayland *manager)
{
	if (manager->caja_desktop_active)
		return;

	g_debug ("msd-background-wayland: background changed, redrawing");
	redraw_all (manager);
}

static gboolean
settings_change_event_idle_cb (MsdBackgroundManagerWayland *manager)
{
	g_debug ("msd-background-wayland: applying settings change");
	nexaris_bg_load_from_preferences (manager->bg);
	return FALSE;
}

static gboolean
settings_change_event_cb (GSettings                  *settings G_GNUC_UNUSED,
			  gpointer                    keys G_GNUC_UNUSED,
			  gint                        n_keys G_GNUC_UNUSED,
			  MsdBackgroundManagerWayland *manager)
{
	g_idle_add ((GSourceFunc) settings_change_event_idle_cb, manager);
	return FALSE;
}

MsdBackgroundManagerWayland *
msd_background_manager_wayland_new (GError **error)
{
	MsdBackgroundManagerWayland *manager;
	GdkDisplay                  *display;

	display = gdk_display_get_default ();
	if (display == NULL || !GDK_IS_WAYLAND_DISPLAY (display)) {
		g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
			     "A Wayland display is required for the Wayland background backend");
		return NULL;
	}

	manager = g_new0 (MsdBackgroundManagerWayland, 1);
	manager->display = display;
	manager->monitor_windows = g_ptr_array_new ();

	manager->settings = g_settings_new (Nexaris_BG_SCHEMA);
	manager->bg = nexaris_bg_new ();

	g_signal_connect (manager->bg, "changed",
			  G_CALLBACK (on_bg_changed), manager);
	g_signal_connect (manager->bg, "transitioned",
			  G_CALLBACK (on_bg_changed), manager);
	g_signal_connect (manager->settings, "change-event",
			  G_CALLBACK (settings_change_event_cb), manager);

	{
		/* GTK4 has no GdkDisplay::monitors-changed signal; monitor
		 * add/remove is reported through the monitors GListModel.
		 * (Geometry/scale changes are caught by the draw func's
		 * size-change detection instead.)
		 */
		GListModel *monitors = gdk_display_get_monitors (display);
		g_signal_connect (monitors, "items-changed",
				  G_CALLBACK (on_monitors_changed), manager);
		g_debug ("msd-background-wayland: initializing on %u monitors",
			 g_list_model_get_n_items (monitors));
	}

	nexaris_bg_load_from_gsettings (manager->bg, manager->settings);

	rebuild_monitor_windows (manager);
	redraw_all (manager);

	g_signal_connect (manager->settings, "changed::show-desktop-icons",
			  G_CALLBACK (on_show_desktop_icons_changed), manager);

	return manager;
}

void
msd_background_manager_wayland_destroy (MsdBackgroundManagerWayland *manager)
{
	if (manager == NULL)
		return;

	{
		GListModel *monitors = gdk_display_get_monitors (manager->display);
		if (monitors != NULL)
			g_signal_handlers_disconnect_by_func (monitors,
							      G_CALLBACK (on_monitors_changed), manager);
	}

	destroy_all_monitor_windows (manager);
	g_ptr_array_free (manager->monitor_windows, TRUE);

	if (manager->settings != NULL) {
		g_signal_handlers_disconnect_by_func (manager->settings,
						      G_CALLBACK (settings_change_event_cb), manager);
		g_signal_handlers_disconnect_by_func (manager->settings,
						      G_CALLBACK (on_show_desktop_icons_changed), manager);
		g_object_unref (manager->settings);
	}

	if (manager->bg != NULL) {
		g_signal_handlers_disconnect_by_func (manager->bg,
						      G_CALLBACK (on_bg_changed), manager);
		g_object_unref (manager->bg);
	}

	g_free (manager);
}
