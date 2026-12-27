/*
 * Copyright (C) 2006 Sergey V. Udaltsov <svu@gnome.org>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */
#include <config.h>

#include <memory.h>

#include <cairo.h>

#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

/* Wayland-only build: the XKL layout engine needs an X11 display.
 * The X11 code paths below are all guarded by GDK_WINDOWING_X11 and
 * have no-op fallbacks, so compile them out. */
#undef GDK_WINDOWING_X11
#include <glib/gi18n-lib.h>
#include <glib/gprintf.h>

#include <nexariskbd-status.h>

#include <nexariskbd-desktop-config.h>
#include <nexariskbd-indicator-config.h>

typedef struct _gki_globals {
	XklEngine *engine;
	XklConfigRegistry *registry;

	NexariskbdDesktopConfig cfg;
	NexariskbdIndicatorConfig ind_cfg;
	NexariskbdKeyboardConfig kbd_cfg;

	const gchar *tooltips_format;
	gchar **full_group_names;
	gchar **short_group_names;

	gint current_width;
	gint current_height;
	int real_width;

	GSList *icons;		/* list of GdkPixbuf */
	GSList *widget_instances;	/* list of NexariskbdStatus */
	gulong state_changed_handler;
	gulong config_changed_handler;
} gki_globals;

static gchar *settings_signal_names[] = {
	"notify::gtk-theme-name",
	"notify::gtk-key-theme-name",
	"notify::gtk-font-name",
	"notify::font-options",
};

struct _NexariskbdStatusPrivate {
	gdouble angle;
	NexariskbdStatusIcon *icon;
	gulong settings_signal_handlers[sizeof (settings_signal_names) /
					sizeof (settings_signal_names[0])];
};

#ifdef GDK_WINDOWING_X11
static Display      *xevt_display = NULL;
static GThread      *xevt_thread = NULL;
static volatile gint xevt_running = 0;
#endif

/* one instance for ALL widgets */
static gki_globals globals;

#define ForAllIndicators() \
	{ \
		GSList* cur; \
		for (cur = globals.widget_instances; cur != NULL; cur = cur->next) { \
			NexariskbdStatus * gki = (NexariskbdStatus*)cur->data;
#define NextIndicator() \
		} \
	}

G_DEFINE_TYPE (NexariskbdStatus, nexariskbd_status, G_TYPE_OBJECT)
static void
nexariskbd_status_global_init (void);
static void
nexariskbd_status_global_term (void);
static GdkPixbuf *
nexariskbd_status_prepare_drawing (NexariskbdStatus * gki, int group);
static void
nexariskbd_status_set_current_page_for_group (NexariskbdStatus * gki, int group);
static void
nexariskbd_status_set_current_page (NexariskbdStatus * gki);
static void
nexariskbd_status_global_cleanup (NexariskbdStatus * gki);
static void
nexariskbd_status_global_fill (NexariskbdStatus * gki);
static void
nexariskbd_status_set_tooltips (NexariskbdStatus * gki, const char *str);

void
nexariskbd_status_set_tooltips (NexariskbdStatus * gki, const char *str)
{
	g_assert (str == NULL || g_utf8_validate (str, -1, NULL));

	if (gki->priv->icon != NULL)
		nexariskbd_status_icon_set_tooltip_text (gki->priv->icon, str);
}

void
nexariskbd_status_global_cleanup (NexariskbdStatus * gki)
{
	while (globals.icons) {
		if (globals.icons->data)
			g_object_unref (G_OBJECT (globals.icons->data));
		globals.icons =
		    g_slist_delete_link (globals.icons, globals.icons);
	}
}

void
nexariskbd_status_global_fill (NexariskbdStatus * gki)
{
	int grp;
	int total_groups = xkl_engine_get_num_groups (globals.engine);

	for (grp = 0; grp < total_groups; grp++) {
		GdkPixbuf *page = nexariskbd_status_prepare_drawing (gki, grp);
		globals.icons = g_slist_append (globals.icons, page);
	}
}

static void
nexariskbd_status_activate (NexariskbdStatus * gki)
{
	xkl_debug (150, "Mouse button pressed on applet\n");
	nexariskbd_desktop_config_lock_next_group (&globals.cfg);
}

/* hackish xref */
extern gchar *nexariskbd_indicator_extract_layout_name (int group,
						  XklEngine * engine,
						  NexariskbdKeyboardConfig *
						  kbd_cfg,
						  gchar **
						  short_group_names,
						  gchar **
						  full_group_names);

extern gchar *nexariskbd_indicator_create_label_title (int group,
						 GHashTable **
						 ln2cnt_map,
						 gchar * layout_name);

static void
nexariskbd_status_render_cairo (cairo_t * cr, int group)
{
	double r, g, b;
	PangoFontDescription *pfd;
	PangoContext *pcc;
	PangoLayout *pl;
	int lwidth, lheight;
	gchar *layout_name, *lbl_title;
	double screen_res;
	cairo_font_options_t *fo;
	static GHashTable *ln2cnt_map = NULL;

	xkl_debug (160, "Rendering cairo for group %d\n", group);
	if (globals.ind_cfg.background_color != NULL &&
	    globals.ind_cfg.background_color[0] != 0) {
		if (sscanf
		    (globals.ind_cfg.background_color, "%lg %lg %lg", &r,
		     &g, &b) == 3) {
			cairo_set_source_rgb (cr, r, g, b);
			cairo_rectangle (cr, 0, 0, globals.current_width,
					 globals.current_height);
			cairo_fill (cr);
		}
	}

	if (globals.ind_cfg.foreground_color != NULL &&
	    globals.ind_cfg.foreground_color[0] != 0) {
		if (sscanf
		    (globals.ind_cfg.foreground_color, "%lg %lg %lg", &r,
		     &g, &b) == 3) {
			cairo_set_source_rgb (cr, r, g, b);
		}
	}

	pcc = pango_cairo_create_context (cr);

#ifdef GDK_WINDOWING_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
		Display *xdpy = GDK_DISPLAY_XDISPLAY (gdk_display_get_default ());
		int xdpy_fd = ConnectionNumber (xdpy);
		Window root = DefaultRootWindow (xdpy);
		XWindowAttributes attrs;

		if (XGetWindowAttributes (xdpy, root, &attrs)) {
			double wmm = DisplayWidthMM (xdpy, DefaultScreen (xdpy));
			double hmm = DisplayHeightMM (xdpy, DefaultScreen (xdpy));

			if (wmm > 0 && hmm > 0)
				screen_res = DisplayWidth (xdpy, DefaultScreen (xdpy)) * 25.4 / wmm;
		}
		(void) xdpy_fd;
	}
#endif
	if (screen_res > 0)
		pango_cairo_context_set_resolution (pcc, screen_res);

	fo = cairo_font_options_create ();
	/* SUBPIXEL antialiasing gives bad results on in-memory images */
	if (cairo_font_options_get_antialias (fo) ==
	    CAIRO_ANTIALIAS_SUBPIXEL)
		cairo_font_options_set_antialias (fo,
						  CAIRO_ANTIALIAS_GRAY);
	pango_cairo_context_set_font_options (pcc, fo);

	pl = pango_layout_new (pcc);

	layout_name = nexariskbd_indicator_extract_layout_name (group,
							  globals.engine,
							  &globals.kbd_cfg,
							  globals.short_group_names,
							  globals.full_group_names);
	lbl_title =
	    nexariskbd_indicator_create_label_title (group, &ln2cnt_map,
					       layout_name);

	if (group + 1 == xkl_engine_get_num_groups (globals.engine)) {
		g_hash_table_destroy (ln2cnt_map);
		ln2cnt_map = NULL;
	}

	pango_layout_set_text (pl, lbl_title, -1);

	g_free (lbl_title);

	pfd = pango_font_description_from_string (globals.ind_cfg.font_family);

	pango_layout_set_font_description (pl, pfd);
	pango_layout_get_size (pl, &lwidth, &lheight);

	cairo_move_to (cr,
		       (globals.current_width - lwidth / PANGO_SCALE) / 2,
		       (globals.current_height -
			lheight / PANGO_SCALE) / 2);

	pango_cairo_show_layout (cr, pl);

	pango_font_description_free (pfd);
	g_object_unref (pl);
	g_object_unref (pcc);
	cairo_font_options_destroy (fo);
	cairo_destroy (cr);

	globals.real_width = (lwidth / PANGO_SCALE) + 4;
	if (globals.real_width > globals.current_width)
		globals.real_width = globals.current_width;
	if (globals.real_width < globals.current_height)
		globals.real_width = globals.current_height;
}

static inline guint8
convert_color_channel (guint8 src, guint8 alpha)
{
	return alpha ? ((((guint) src) << 8) - src) / alpha : 0;
}

static void
convert_bgra_to_rgba (guint8 const *src, guint8 * dst, int width,
		      int height, int new_width)
{
	int xoffset = width - new_width;

	/* *4 */
	int ptr_step = xoffset << 2;

	int x, y;

	/* / 2 * 4 */
	src = src + ((xoffset >> 1) << 2);

	for (y = height; --y >= 0; src += ptr_step) {
		for (x = new_width; --x >= 0;) {
#if G_BYTE_ORDER == G_LITTLE_ENDIAN
			dst[0] = convert_color_channel (src[2], src[3]);
			dst[1] = convert_color_channel (src[1], src[3]);
			dst[2] = convert_color_channel (src[0], src[3]);
			dst[3] = src[3];
#else
			dst[0] = convert_color_channel (src[1], src[0]);
			dst[1] = convert_color_channel (src[2], src[0]);
			dst[2] = convert_color_channel (src[3], src[0]);
			dst[3] = src[0];
#endif
			dst += 4;
			src += 4;
		}
	}
}

static GdkPixbuf *
nexariskbd_status_prepare_drawing (NexariskbdStatus * gki, int group)
{
	GError *gerror = NULL;
	char *image_filename;
	GdkPixbuf *image;

	if (globals.current_width == 0)
		return NULL;

	if (globals.ind_cfg.show_flags) {

		image_filename =
		    (char *) g_slist_nth_data (globals.
					       ind_cfg.image_filenames,
					       group);

		image = gdk_pixbuf_new_from_file_at_size (image_filename,
							  globals.current_width,
							  globals.current_height,
							  &gerror);

		if (image == NULL) {
			GtkWidget *dialog = gtk_message_dialog_new (NULL,
								    GTK_DIALOG_DESTROY_WITH_PARENT,
								    GTK_MESSAGE_ERROR,
								    GTK_BUTTONS_OK,
								    _
								    ("There was an error loading an image: %s"),
								    gerror
								    ==
								    NULL ?
								    "Unknown"
								    :
								    gerror->message);
			g_signal_connect (G_OBJECT (dialog), "response",
					  G_CALLBACK (gtk_window_destroy),
					  NULL);

			gtk_window_set_resizable (GTK_WINDOW (dialog),
						  FALSE);

			gtk_widget_set_visible (dialog, TRUE);
			g_error_free (gerror);

			return NULL;
		}
		xkl_debug (150,
			   "Image %d[%s] loaded -> %p[%dx%d], alpha: %d\n",
			   group, image_filename, image,
			   gdk_pixbuf_get_width (image),
			   gdk_pixbuf_get_height (image),
			   gdk_pixbuf_get_has_alpha (image));

		return image;
	} else {
		cairo_surface_t *cs =
		    cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
						globals.current_width,
						globals.current_height);
		unsigned char *cairo_data;
		guchar *pixbuf_data;
		nexariskbd_status_render_cairo (cairo_create (cs), group);
		cairo_data = cairo_image_surface_get_data (cs);
#if 0
		char pngfilename[20];
		g_sprintf (pngfilename, "label%d.png", group);
		cairo_surface_write_to_png (cs, pngfilename);
#endif
		pixbuf_data =
		    g_new0 (guchar,
			    4 * globals.real_width *
			    globals.current_height);
		convert_bgra_to_rgba (cairo_data, pixbuf_data,
				      globals.current_width,
				      globals.current_height,
				      globals.real_width);

		cairo_surface_destroy (cs);

		image = gdk_pixbuf_new_from_data (pixbuf_data,
						  GDK_COLORSPACE_RGB,
						  TRUE,
						  8,
						  globals.real_width,
						  globals.current_height,
						  globals.real_width *
						  4,
						  (GdkPixbufDestroyNotify)
						  g_free, NULL);
		xkl_debug (150,
			   "Image %d created -> %p[%dx%d], alpha: %d\n",
			   group, image, gdk_pixbuf_get_width (image),
			   gdk_pixbuf_get_height (image),
			   gdk_pixbuf_get_has_alpha (image));

		return image;
	}
	return NULL;
}

static void
nexariskbd_status_update_tooltips (NexariskbdStatus * gki)
{
	XklState *state = xkl_engine_get_current_state (globals.engine);
	gchar *buf;
	if (state == NULL || state->group < 0
	    || state->group >= g_strv_length (globals.full_group_names))
		return;

	buf = g_strdup_printf (globals.tooltips_format,
			       globals.full_group_names[state->group]);

	nexariskbd_status_set_tooltips (gki, buf);
	g_free (buf);
}

void
nexariskbd_status_reinit_ui (NexariskbdStatus * gki)
{
	nexariskbd_status_global_cleanup (gki);
	nexariskbd_status_global_fill (gki);

	nexariskbd_status_set_current_page (gki);
}

/* Should be called once for all widgets */
static void
nexariskbd_status_cfg_changed (GSettings *settings,
			    gchar     *key,
			    gpointer   user_data)
{
	xkl_debug (100,
		   "General configuration changed in settings - reiniting...\n");
	nexariskbd_desktop_config_load_from_gsettings (&globals.cfg);
	nexariskbd_desktop_config_activate (&globals.cfg);
	ForAllIndicators () {
		nexariskbd_status_reinit_ui (gki);
	} NextIndicator ();
}

/* Should be called once for all widgets */
static void
nexariskbd_status_ind_cfg_changed (GSettings *settings,
				gchar     *key,
				gpointer   user_data)
{
	xkl_debug (100,
		   "Applet configuration changed in settings - reiniting...\n");
	nexariskbd_indicator_config_load_from_gsettings (&globals.ind_cfg);

	nexariskbd_indicator_config_free_image_filenames (&globals.ind_cfg);
	nexariskbd_indicator_config_load_image_filenames (&globals.ind_cfg,
						    &globals.kbd_cfg);

	nexariskbd_indicator_config_activate (&globals.ind_cfg);

	ForAllIndicators () {
		nexariskbd_status_reinit_ui (gki);
	} NextIndicator ();
}

static void
nexariskbd_status_load_group_names (const gchar ** layout_ids,
			      const gchar ** variant_ids)
{
	if (!nexariskbd_desktop_config_load_group_descriptions
	    (&globals.cfg, globals.registry, layout_ids, variant_ids,
	     &globals.short_group_names, &globals.full_group_names)) {
		/* We just populate no short names (remain NULL) -
		 * full names are going to be used anyway */
		gint i, total_groups =
		    xkl_engine_get_num_groups (globals.engine);
		xkl_debug (150, "group descriptions loaded: %d!\n",
			   total_groups);
		globals.full_group_names =
		    g_new0 (char *, total_groups + 1);

		if (xkl_engine_get_features (globals.engine) &
		    XKLF_MULTIPLE_LAYOUTS_SUPPORTED) {
			gchar **lst = globals.kbd_cfg.layouts_variants;
			for (i = 0; *lst; lst++, i++) {
				globals.full_group_names[i] =
				    g_strdup ((char *) *lst);
			}
		} else {
			for (i = total_groups; --i >= 0;) {
				globals.full_group_names[i] =
				    g_strdup_printf ("Group %d", i);
			}
		}
	}
}

/* Should be called once for all widgets */
static void
nexariskbd_status_kbd_cfg_callback (NexariskbdStatus * gki)
{
	XklConfigRec *xklrec = xkl_config_rec_new ();
	xkl_debug (100,
		   "XKB configuration changed on X Server - reiniting...\n");

	nexariskbd_keyboard_config_load_from_x_current (&globals.kbd_cfg,
						  xklrec);

	nexariskbd_indicator_config_free_image_filenames (&globals.ind_cfg);
	nexariskbd_indicator_config_load_image_filenames (&globals.ind_cfg,
						    &globals.kbd_cfg);

	g_strfreev (globals.full_group_names);
	globals.full_group_names = NULL;

	if (globals.short_group_names != NULL) {
		g_strfreev (globals.short_group_names);
		globals.short_group_names = NULL;
	}

	nexariskbd_status_load_group_names ((const gchar **) xklrec->layouts,
				      (const gchar **) xklrec->variants);

	ForAllIndicators () {
		nexariskbd_status_reinit_ui (gki);
	} NextIndicator ();
	g_object_unref (G_OBJECT (xklrec));
}

/* Should be called once for all applets */
static void
nexariskbd_status_state_callback (XklEngine * engine,
			    XklEngineStateChange changeType,
			    gint group, gboolean restore)
{
	xkl_debug (150, "group is now %d, restore: %d\n", group, restore);

	if (changeType == GROUP_CHANGED) {
		ForAllIndicators () {
			xkl_debug (200, "do repaint\n");
			nexariskbd_status_set_current_page_for_group (gki,
								group);
		}
		NextIndicator ();
	}
}

void
nexariskbd_status_set_current_page (NexariskbdStatus * gki)
{
	XklState *cur_state;
	cur_state = xkl_engine_get_current_state (globals.engine);
	if (cur_state->group >= 0)
		nexariskbd_status_set_current_page_for_group (gki,
							cur_state->group);
}

void
nexariskbd_status_set_current_page_for_group (NexariskbdStatus * gki, int group)
{
	xkl_debug (200, "Revalidating for group %d\n", group);

	if (gki->priv->icon != NULL)
		nexariskbd_status_icon_set_from_pixbuf (gki->priv->icon,
						     GDK_PIXBUF (g_slist_nth_data
								     (globals.icons,
								      group)));

	nexariskbd_status_update_tooltips (gki);
}

typedef struct {
	XEvent event;
} PendingXklEvent;

static void
nexariskbd_status_filter_x_evt (XEvent *xevent)
{
	xkl_engine_filter_events (globals.engine, xevent);
}

static gboolean
nexariskbd_status_deliver_x_evt (gpointer data)
{
	PendingXklEvent *pending = data;

	nexariskbd_status_filter_x_evt (&pending->event);
	g_free (pending);
	return G_SOURCE_REMOVE;
}

#ifdef GDK_WINDOWING_X11
static gpointer
nexariskbd_status_xevt_thread (gpointer user_data G_GNUC_UNUSED)
{
	int fd = ConnectionNumber (xevt_display);
	struct timeval tv;
	fd_set fds;

	while (g_atomic_int_get (&xevt_running)) {
		FD_ZERO (&fds);
		FD_SET (fd, &fds);
		tv.tv_sec = 0;
		tv.tv_usec = 100 * 1000;
		if (select (fd + 1, &fds, NULL, NULL, &tv) <= 0)
			continue;
		while (XPending (xevt_display) > 0) {
			XEvent xev;
			PendingXklEvent *pending;

			XNextEvent (xevt_display, &xev);
			pending = g_new (PendingXklEvent, 1);
			pending->event = xev;
			g_main_context_invoke (NULL,
					       nexariskbd_status_deliver_x_evt,
					       pending);
		}
	}

	return NULL;
}
#endif /* GDK_WINDOWING_X11 */

/* Should be called once for all widgets */
static void
nexariskbd_status_start_listen (void)
{
#ifdef GDK_WINDOWING_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
		GdkDisplay *display = gdk_display_get_default ();
		Window xroot;
		XWindowAttributes atts;

		/* Private X connection for raw key events: GTK4 has no
		 * Gdk event filters. */
		xevt_display = XOpenDisplay (DisplayString (GDK_DISPLAY_XDISPLAY (display)));
		if (xevt_display != NULL) {
			xroot = XDefaultRootWindow (xevt_display);
			XGetWindowAttributes (xevt_display, xroot, &atts);
			XSelectInput (xevt_display, xroot,
				      atts.your_event_mask |
				      KeyPressMask | KeyReleaseMask |
				      FocusChangeMask |
				      EnterWindowMask | LeaveWindowMask);
			g_atomic_int_set (&xevt_running, TRUE);
			xevt_thread = g_thread_new ("nexariskbd-x-events",
						    nexariskbd_status_xevt_thread,
						    NULL);
		}
	}
#endif /* GDK_WINDOWING_X11 */

	xkl_engine_start_listen (globals.engine,
				 XKLL_TRACK_KEYBOARD_STATE);
}

/* Should be called once for all widgets */
static void
nexariskbd_status_stop_listen (void)
{
	xkl_engine_stop_listen (globals.engine, XKLL_TRACK_KEYBOARD_STATE);

#ifdef GDK_WINDOWING_X11
	if (xevt_thread != NULL) {
		g_atomic_int_set (&xevt_running, FALSE);
		g_thread_join (xevt_thread);
		xevt_thread = NULL;
	}
	if (xevt_display != NULL) {
		XCloseDisplay (xevt_display);
		xevt_display = NULL;
	}
#endif
}

static void
nexariskbd_status_size_changed (NexariskbdStatus * gki, gint size G_GNUC_UNUSED)
{
	/* GtkStatusIcon "size-changed" is gone in GTK4; the SNI icon is
	 * rendered at a fixed size instead. */
}

static void
nexariskbd_status_theme_changed (GtkSettings * settings, GParamSpec * pspec,
			   NexariskbdStatus * gki)
{
	nexariskbd_indicator_config_refresh_style (&globals.ind_cfg);
	nexariskbd_status_reinit_ui (gki);
}

static void
nexariskbd_status_init (NexariskbdStatus * gki)
{
	int i;

	if (!g_slist_length (globals.widget_instances))
		nexariskbd_status_global_init ();

	gki->priv = g_new0 (NexariskbdStatusPrivate, 1);
	gki->priv->icon = nexariskbd_status_icon_new_from_icon_name ("input-keyboard");

	xkl_debug (100, "Initiating the widget startup process for %p\n",
		   gki);

	if (globals.engine == NULL) {
		nexariskbd_status_set_tooltips (gki,
					  _("XKB initialization error"));
		return;
	}

	nexariskbd_status_set_tooltips (gki, NULL);

	/* fixed rendering size in place of GtkStatusIcon "size-changed" */
	if (globals.current_height == 0) {
		globals.current_height = 22;
		globals.current_width = 33;
	}

	nexariskbd_status_global_fill (gki);
	nexariskbd_status_set_current_page (gki);

	/* append AFTER all initialization work is finished */
	globals.widget_instances =
	    g_slist_append (globals.widget_instances, gki);

	g_signal_connect (gki->priv->icon, "activate",
			  G_CALLBACK (nexariskbd_status_activate), NULL);

	for (i = sizeof (settings_signal_names) /
	     sizeof (settings_signal_names[0]); --i >= 0;)
		gki->priv->settings_signal_handlers[i] =
		    g_signal_connect_after (gtk_settings_get_default (),
					    settings_signal_names[i],
					    G_CALLBACK
					    (nexariskbd_status_theme_changed),
					    gki);
}

static void
nexariskbd_status_finalize (GObject * obj)
{
	int i;
	NexariskbdStatus *gki = NexarisKBD_STATUS (obj);
	xkl_debug (100,
		   "Starting the nexaris-kbd-status widget shutdown process for %p\n",
		   gki);

	for (i = sizeof (settings_signal_names) /
	     sizeof (settings_signal_names[0]); --i >= 0;)
		g_signal_handler_disconnect (gtk_settings_get_default (),
					     gki->
					     priv->settings_signal_handlers
					     [i]);

	/* remove BEFORE all termination work is finished */
	globals.widget_instances =
	    g_slist_remove (globals.widget_instances, gki);

	nexariskbd_status_global_cleanup (gki);

	g_clear_object (&gki->priv->icon);

	xkl_debug (100,
		   "The instance of nexaris-kbd-status successfully finalized\n");

	g_free (gki->priv);

	G_OBJECT_CLASS (nexariskbd_status_parent_class)->finalize (obj);

	if (!g_slist_length (globals.widget_instances))
		nexariskbd_status_global_term ();
}

static void
nexariskbd_status_global_term (void)
{
	xkl_debug (100, "*** Last  NexariskbdStatus instance *** \n");

	/* On Wayland the XKL engine is never created (libxklavier needs an
	 * X11 display), so nexariskbd_status_global_init() bailed out early
	 * and none of the globals below were set up.  Tearing them down
	 * anyway would call xkl_engine_stop_listen(NULL) and
	 * g_object_unref(NULL) (on the never-created settings objects),
	 * producing GLib criticals.  Nothing to do in that case. */
	if (globals.engine == NULL)
		return;

	nexariskbd_status_stop_listen ();

	nexariskbd_desktop_config_stop_listen (&globals.cfg);
	nexariskbd_indicator_config_stop_listen (&globals.ind_cfg);

	nexariskbd_indicator_config_term (&globals.ind_cfg);
	nexariskbd_keyboard_config_term (&globals.kbd_cfg);
	nexariskbd_desktop_config_term (&globals.cfg);

#if GLIB_CHECK_VERSION(2,62,0)
	if ((globals.state_changed_handler != 0) &&
	    g_signal_handler_is_connected (globals.engine,
	                                   globals.state_changed_handler))
		g_clear_signal_handler (&globals.state_changed_handler,
		                        globals.engine);
	if ((globals.config_changed_handler != 0) &&
	    g_signal_handler_is_connected (globals.engine,
	                                   globals.config_changed_handler))
		g_clear_signal_handler (&globals.config_changed_handler,
		                        globals.engine);
#else
	if (g_signal_handler_is_connected
	    (globals.engine, globals.state_changed_handler)) {
		g_signal_handler_disconnect (globals.engine,
					     globals.state_changed_handler);
		globals.state_changed_handler = 0;
	}
	if (g_signal_handler_is_connected
	    (globals.engine, globals.config_changed_handler)) {
		g_signal_handler_disconnect (globals.engine,
					     globals.config_changed_handler);
		globals.config_changed_handler = 0;
	}
#endif

	g_object_unref (G_OBJECT (globals.registry));
	globals.registry = NULL;
	g_object_unref (G_OBJECT (globals.engine));
	globals.engine = NULL;
	xkl_debug (100, "*** Terminated globals *** \n");
}

static void
nexariskbd_status_class_init (NexariskbdStatusClass * klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	xkl_debug (100, "*** First NexariskbdStatus instance *** \n");

	memset (&globals, 0, sizeof (globals));

	/* Initing some global vars */
	globals.tooltips_format = "%s";

	/* Initing vtable */
	object_class->finalize = nexariskbd_status_finalize;

	/* Signals */
}

static void
nexariskbd_status_global_init (void)
{
	XklConfigRec *xklrec = xkl_config_rec_new ();

#ifdef GDK_WINDOWING_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
		globals.engine = xkl_engine_get_instance (gdk_x11_display_get_xdisplay (gdk_display_get_default ()));
#endif

	if (globals.engine == NULL) {
		xkl_debug (0, "Libxklavier initialization error");
		return;
	}

	globals.state_changed_handler =
	    g_signal_connect (globals.engine, "X-state-changed",
			      G_CALLBACK (nexariskbd_status_state_callback),
			      NULL);
	globals.config_changed_handler =
	    g_signal_connect (globals.engine, "X-config-changed",
			      G_CALLBACK (nexariskbd_status_kbd_cfg_callback),
			      NULL);

	nexariskbd_desktop_config_init (&globals.cfg, globals.engine);
	nexariskbd_keyboard_config_init (&globals.kbd_cfg, globals.engine);
	nexariskbd_indicator_config_init (&globals.ind_cfg, globals.engine);

	nexariskbd_desktop_config_start_listen (&globals.cfg,
					  (GCallback)
					  nexariskbd_status_cfg_changed, NULL);
	nexariskbd_indicator_config_start_listen (&globals.ind_cfg,
					    (GCallback)
					    nexariskbd_status_ind_cfg_changed,
					    NULL);

	nexariskbd_desktop_config_load_from_gsettings (&globals.cfg);
	nexariskbd_desktop_config_activate (&globals.cfg);

	globals.registry =
	    xkl_config_registry_get_instance (globals.engine);
	xkl_config_registry_load (globals.registry,
				  globals.cfg.load_extra_items);

	nexariskbd_keyboard_config_load_from_x_current (&globals.kbd_cfg,
						  xklrec);

	nexariskbd_indicator_config_load_from_gsettings (&globals.ind_cfg);

	nexariskbd_indicator_config_load_image_filenames (&globals.ind_cfg,
						    &globals.kbd_cfg);

	nexariskbd_indicator_config_activate (&globals.ind_cfg);

	nexariskbd_status_load_group_names ((const gchar **) xklrec->layouts,
				      (const gchar **) xklrec->variants);
	g_object_unref (G_OBJECT (xklrec));

	nexariskbd_status_start_listen ();

	xkl_debug (100, "*** Inited globals *** \n");
}

NexariskbdStatus *
nexariskbd_status_new (void)
{
	return
	    NexarisKBD_STATUS (g_object_new (nexariskbd_status_get_type (), NULL));
}

NexariskbdStatusIcon *
nexariskbd_status_get_icon (NexariskbdStatus *gki)
{
	return gki->priv->icon;
}

/**
 * nexariskbd_status_get_xkl_engine:
 *
 * Returns: (transfer none): The engine shared by all NexariskbdStatus objects
 */
XklEngine *
nexariskbd_status_get_xkl_engine ()
{
	return globals.engine;
}

/**
 * nexariskbd_status_get_group_names:
 *
 * Returns: (transfer none) (array zero-terminated=1): List of group names
 */
gchar **
nexariskbd_status_get_group_names ()
{
	return globals.full_group_names;
}

gchar *
nexariskbd_status_get_image_filename (guint group)
{
	if (!globals.ind_cfg.show_flags)
		return NULL;
	return nexariskbd_indicator_config_get_images_file (&globals.ind_cfg,
						      &globals.kbd_cfg,
						      group);
}

void
nexariskbd_status_set_angle (NexariskbdStatus * gki, gdouble angle)
{
	gki->priv->angle = angle;
}
