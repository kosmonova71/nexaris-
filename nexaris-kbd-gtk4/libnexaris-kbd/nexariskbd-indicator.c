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

#include <gtk/gtk.h>
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>

/* Wayland-only build: the XKL layout engine needs an X11 display.
 * The X11 code paths below are all guarded by GDK_WINDOWING_X11 and
 * have no-op fallbacks, so compile them out. */
#undef GDK_WINDOWING_X11

#include <glib/gi18n-lib.h>

#include <nexariskbd-indicator.h>
#include <nexariskbd-indicator-marshal.h>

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
	GSList *widget_instances;
	GSList *images;
} gki_globals;

struct _NexariskbdIndicatorPrivate {
	gboolean set_parent_tooltips;
	gdouble angle;
	GtkWidget *notebook;
};

/* one instance for ALL widgets */
static gki_globals globals;

#define ForAllIndicators() \
	{ \
		GSList* cur; \
		for (cur = globals.widget_instances; cur != NULL; cur = cur->next) { \
			NexariskbdIndicator * gki = (NexariskbdIndicator*)cur->data;
#define NextIndicator() \
		} \
	}

G_DEFINE_TYPE (NexariskbdIndicator, nexariskbd_indicator, GTK_TYPE_WIDGET)

static void
nexariskbd_indicator_global_init (void);
static void
nexariskbd_indicator_global_term (void);
static GtkWidget *
nexariskbd_indicator_prepare_drawing (NexariskbdIndicator * gki, int group);
static void
nexariskbd_indicator_set_current_page_for_group (NexariskbdIndicator * gki, int group);
static void
nexariskbd_indicator_set_current_page (NexariskbdIndicator * gki);
static void
nexariskbd_indicator_cleanup (NexariskbdIndicator * gki);
static void
nexariskbd_indicator_fill (NexariskbdIndicator * gki);
static void
nexariskbd_indicator_set_tooltips (NexariskbdIndicator * gki, const char *str);

void
nexariskbd_indicator_load_images ()
{
	int i;
	GSList *image_filename;

	globals.images = NULL;
	nexariskbd_indicator_config_load_image_filenames (&globals.ind_cfg,
						    &globals.kbd_cfg);

	if (!globals.ind_cfg.show_flags)
		return;

	image_filename = globals.ind_cfg.image_filenames;

	for (i = xkl_engine_get_max_num_groups (globals.engine);
	     --i >= 0; image_filename = image_filename->next) {
		GdkPixbuf *image = NULL;
		char *image_file = (char *) image_filename->data;

		if (image_file != NULL) {
			GError *gerror = NULL;
			image =
			    gdk_pixbuf_new_from_file (image_file, &gerror);
			if (image == NULL) {
				GtkWidget *dialog =
				    gtk_message_dialog_new (NULL,
							    GTK_DIALOG_DESTROY_WITH_PARENT,
							    GTK_MESSAGE_ERROR,
							    GTK_BUTTONS_OK,
							    _
							    ("There was an error loading an image: %s"),
							    gerror->
							    message);
				g_signal_connect (G_OBJECT (dialog),
						  "response",
						  G_CALLBACK
						  (gtk_window_destroy),
						  NULL);

				gtk_window_set_resizable (GTK_WINDOW
							  (dialog), FALSE);

				gtk_widget_set_visible (dialog, TRUE);
				g_error_free (gerror);
			}
			xkl_debug (150,
				   "Image %d[%s] loaded -> %p[%dx%d]\n",
				   i, image_file, image,
				   gdk_pixbuf_get_width (image),
				   gdk_pixbuf_get_height (image));
		}
		/* We append the image anyway - even if it is NULL! */
		globals.images = g_slist_append (globals.images, image);
	}
}

static void
nexariskbd_indicator_free_images ()
{
	GdkPixbuf *pi;
	GSList *img_node;

	nexariskbd_indicator_config_free_image_filenames (&globals.ind_cfg);

	while ((img_node = globals.images) != NULL) {
		pi = GDK_PIXBUF (img_node->data);
		/* It can be NULL - some images may be missing */
		if (pi != NULL) {
			g_object_unref (pi);
		}
		globals.images =
		    g_slist_remove_link (globals.images, img_node);
		g_slist_free_1 (img_node);
	}
}

static void
nexariskbd_indicator_update_images (void)
{
	nexariskbd_indicator_free_images ();
	nexariskbd_indicator_load_images ();
}

void
nexariskbd_indicator_set_tooltips (NexariskbdIndicator * gki, const char *str)
{
	g_assert (str == NULL || g_utf8_validate (str, -1, NULL));

	gtk_widget_set_tooltip_text (GTK_WIDGET (gki), str);

	if (gki->priv->set_parent_tooltips) {
		GtkWidget *parent =
		    gtk_widget_get_parent (GTK_WIDGET (gki));
		if (parent) {
			gtk_widget_set_tooltip_text (parent, str);
		}
	}
}

void
nexariskbd_indicator_cleanup (NexariskbdIndicator * gki)
{
	int i;
	GtkNotebook *notebook = GTK_NOTEBOOK (gki->priv->notebook);

	/* Do not remove the first page! It is the default page */
	for (i = gtk_notebook_get_n_pages (notebook); --i > 0;) {
		gtk_notebook_remove_page (notebook, i);
	}
}

void
nexariskbd_indicator_fill (NexariskbdIndicator * gki)
{
	int grp;
	int total_groups = xkl_engine_get_num_groups (globals.engine);
	GtkNotebook *notebook = GTK_NOTEBOOK (gki->priv->notebook);

	for (grp = 0; grp < total_groups; grp++) {
		GtkWidget *page;
		page = nexariskbd_indicator_prepare_drawing (gki, grp);

		if (page == NULL)
			page = gtk_label_new ("");

		gtk_notebook_append_page (notebook, page, NULL);
		gtk_widget_set_visible (page, TRUE);
	}
}

static void
nexariskbd_indicator_gesture_pressed (GtkGestureClick *gesture,
				   int             n_press G_GNUC_UNUSED,
				   double          x G_GNUC_UNUSED,
				   double          y G_GNUC_UNUSED,
				   NexariskbdIndicator *gki)
{
	if (gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture)) == 1) {
		xkl_debug (150, "Mouse button pressed on applet\n");
		nexariskbd_desktop_config_lock_next_group (&globals.cfg);
	}
}

static gboolean
nexariskbd_indicator_key_pressed (GtkEventControllerKey *controller G_GNUC_UNUSED,
			       guint                 keyval,
			       guint                 keycode G_GNUC_UNUSED,
			       GdkModifierType       state G_GNUC_UNUSED,
			       NexariskbdIndicator     *gki G_GNUC_UNUSED)
{
	switch (keyval) {
		case GDK_KEY_KP_Enter:
		case GDK_KEY_ISO_Enter:
		case GDK_KEY_3270_Enter:
		case GDK_KEY_Return:
		case GDK_KEY_space:
		case GDK_KEY_KP_Space:
			nexariskbd_desktop_config_lock_next_group (&globals.cfg);
			return TRUE;
		default:
			break;
	}

	return FALSE;
}

static gboolean
nexariskbd_indicator_scroll (GtkEventControllerScroll *controller G_GNUC_UNUSED,
			  gdouble                  dx G_GNUC_UNUSED,
			  gdouble                  dy G_GNUC_UNUSED,
			  NexariskbdIndicator        *gki G_GNUC_UNUSED)
{
	/* mouse wheel events should be ignored, otherwise funny effects appear */
	return TRUE;
}

gchar *
nexariskbd_indicator_extract_layout_name (int group, XklEngine * engine,
				    NexariskbdKeyboardConfig * kbd_cfg,
				    gchar ** short_group_names,
				    gchar ** full_group_names)
{
	char *layout_name = NULL;
	if (group < g_strv_length (short_group_names)) {
		if (xkl_engine_get_features (engine) &
		    XKLF_MULTIPLE_LAYOUTS_SUPPORTED) {
			char *full_layout_name =
			    kbd_cfg->layouts_variants[group];
			char *variant_name;
			if (!nexariskbd_keyboard_config_split_items
			    (full_layout_name, &layout_name,
			     &variant_name))
				/* just in case */
				layout_name = full_layout_name;

			/* make it freeable */
			layout_name = g_strdup (layout_name);

			if (short_group_names != NULL) {
				char *short_group_name =
				    short_group_names[group];
				if (short_group_name != NULL
				    && *short_group_name != '\0') {
					/* drop the long name */
					g_free (layout_name);
					layout_name =
					    g_strdup (short_group_name);
				}
			}
		} else {
			layout_name = g_strdup (full_group_names[group]);
		}
	}

	if (layout_name == NULL)
		layout_name = g_strdup ("");

	return layout_name;
}

gchar *
nexariskbd_indicator_create_label_title (int group, GHashTable ** ln2cnt_map,
				   gchar * layout_name)
{
	gpointer pcounter = NULL;
	char *prev_layout_name = NULL;
	char *lbl_title = NULL;
	int counter = 0;

	if (group == 0) {
		*ln2cnt_map =
		    g_hash_table_new_full (g_str_hash, g_str_equal,
					   g_free, NULL);
	}

	/* Process layouts with repeating description */
	if (g_hash_table_lookup_extended
	    (*ln2cnt_map, layout_name, (gpointer *) & prev_layout_name,
	     &pcounter)) {
		/* "next" same description */
		gchar appendix[10] = "";
		gint utf8length;
		gunichar cidx;
		counter = GPOINTER_TO_INT (pcounter);
		/* Unicode subscript 2, 3, 4 */
		cidx = 0x2081 + counter;
		utf8length = g_unichar_to_utf8 (cidx, appendix);
		appendix[utf8length] = '\0';
		lbl_title = g_strconcat (layout_name, appendix, NULL);
	} else {
		/* "first" time this description */
		lbl_title = g_strdup (layout_name);
	}
	g_hash_table_insert (*ln2cnt_map, layout_name,
			     GINT_TO_POINTER (counter + 1));
	return lbl_title;
}

static GtkWidget *
nexariskbd_indicator_prepare_drawing (NexariskbdIndicator * gki, int group)
{
	gpointer pimage;
	GdkPixbuf *image;

	pimage = g_slist_nth_data (globals.images, group);
	if (globals.ind_cfg.show_flags) {
		GtkWidget *flag;
		GdkTexture *texture;

		if (pimage == NULL)
			return NULL;
		image = GDK_PIXBUF (pimage);
		{ GBytes *bytes = g_bytes_new (gdk_pixbuf_get_pixels (image), (gsize) gdk_pixbuf_get_rowstride (image) * gdk_pixbuf_get_height (image)); texture = gdk_memory_texture_new (gdk_pixbuf_get_width (image), gdk_pixbuf_get_height (image), gdk_pixbuf_get_has_alpha (image) ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8, bytes, gdk_pixbuf_get_rowstride (image)); g_bytes_unref (bytes); }
		flag = gtk_picture_new_for_paintable (GDK_PAINTABLE (texture));
		gtk_picture_set_content_fit (GTK_PICTURE (flag),
					     GTK_CONTENT_FIT_CONTAIN);
		gtk_widget_set_halign (flag, GTK_ALIGN_CENTER);
		gtk_widget_set_valign (flag, GTK_ALIGN_CENTER);
		gtk_widget_set_hexpand (flag, TRUE);
		gtk_widget_set_vexpand (flag, TRUE);
		g_object_unref (texture);
		return flag;
	} else {
		char *lbl_title = NULL;
		char *layout_name = NULL;
		GtkWidget *label;
		static GHashTable *ln2cnt_map = NULL;

		layout_name =
		    nexariskbd_indicator_extract_layout_name (group,
							globals.engine,
							&globals.kbd_cfg,
							globals.short_group_names,
							globals.full_group_names);

		lbl_title =
		    nexariskbd_indicator_create_label_title (group,
						       &ln2cnt_map,
						       layout_name);

		label = gtk_label_new (lbl_title);
		gtk_widget_set_halign (label, GTK_ALIGN_CENTER);
		gtk_widget_set_valign (label, GTK_ALIGN_CENTER);
		gtk_widget_set_margin_start (label, 2);
		gtk_widget_set_margin_end (label, 2);
		gtk_widget_set_margin_top (label, 2);
		gtk_widget_set_margin_bottom (label, 2);
		g_free (lbl_title);
		/* GTK4 has no label rotation; priv->angle is kept for API compat */

		if (group + 1 ==
		    xkl_engine_get_num_groups (globals.engine)) {
			g_hash_table_destroy (ln2cnt_map);
			ln2cnt_map = NULL;
		}

		return label;
	}
}

static void
nexariskbd_indicator_update_tooltips (NexariskbdIndicator * gki)
{
	XklState *state = xkl_engine_get_current_state (globals.engine);
	gchar *buf;
	if (state == NULL || state->group < 0
	    || state->group >= g_strv_length (globals.full_group_names))
		return;

	buf = g_strdup_printf (globals.tooltips_format,
			       globals.full_group_names[state->group]);

	nexariskbd_indicator_set_tooltips (gki, buf);
	g_free (buf);
}

static void
nexariskbd_indicator_map (GtkWidget *gki, gpointer user_data G_GNUC_UNUSED)
{
	nexariskbd_indicator_update_tooltips (NexarisKBD_INDICATOR (gki));
}

void
nexariskbd_indicator_reinit_ui (NexariskbdIndicator * gki)
{
	nexariskbd_indicator_cleanup (gki);
	nexariskbd_indicator_fill (gki);

	nexariskbd_indicator_set_current_page (gki);

	g_signal_emit_by_name (gki, "reinit-ui");
}

/* Should be called once for all widgets */
static void
nexariskbd_indicator_cfg_changed (GSettings *settings,
			       gchar     *key,
			       gpointer   user_data)
{
	xkl_debug (100,
		   "General configuration changed in GSettings - reiniting...\n");
	nexariskbd_desktop_config_load_from_gsettings (&globals.cfg);
	nexariskbd_desktop_config_activate (&globals.cfg);
	ForAllIndicators () {
		nexariskbd_indicator_reinit_ui (gki);
	} NextIndicator ();
}

/* Should be called once for all widgets */
static void
nexariskbd_indicator_ind_cfg_changed (GSettings *settings,
				   gchar     *key,
				   gpointer   user_data)
{
	xkl_debug (100,
		   "Applet configuration changed in GSettings - reiniting...\n");
	nexariskbd_indicator_config_load_from_gsettings (&globals.ind_cfg);
	nexariskbd_indicator_update_images ();
	nexariskbd_indicator_config_activate (&globals.ind_cfg);

	ForAllIndicators () {
		nexariskbd_indicator_reinit_ui (gki);
	} NextIndicator ();
}

static void
nexariskbd_indicator_load_group_names (const gchar ** layout_ids,
				 const gchar ** variant_ids)
{
	if (!nexariskbd_desktop_config_load_group_descriptions
	    (&globals.cfg, globals.registry, layout_ids, variant_ids,
	     &globals.short_group_names, &globals.full_group_names)) {
		/* We just populate no short names (remain NULL) -
		 * full names are going to be used anyway */
		gint i, total_groups =
		    xkl_engine_get_num_groups (globals.engine);
		globals.full_group_names =
		    g_new0 (gchar *, total_groups + 1);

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
nexariskbd_indicator_kbd_cfg_callback (NexariskbdIndicator * gki)
{
	XklConfigRec *xklrec = xkl_config_rec_new ();
	xkl_debug (100,
		   "XKB configuration changed on X Server - reiniting...\n");

	nexariskbd_keyboard_config_load_from_x_current (&globals.kbd_cfg,
						  xklrec);
	nexariskbd_indicator_update_images ();

	g_strfreev (globals.full_group_names);
	globals.full_group_names = NULL;

	if (globals.short_group_names != NULL) {
		g_strfreev (globals.short_group_names);
		globals.short_group_names = NULL;
	}

	nexariskbd_indicator_load_group_names ((const gchar **) xklrec->layouts,
					 (const gchar **)
					 xklrec->variants);

	ForAllIndicators () {
		nexariskbd_indicator_reinit_ui (gki);
	} NextIndicator ();
	g_object_unref (G_OBJECT (xklrec));
}

/* Should be called once for all applets */
static void
nexariskbd_indicator_state_callback (XklEngine * engine,
			       XklEngineStateChange changeType,
			       gint group, gboolean restore)
{
	xkl_debug (150, "group is now %d, restore: %d\n", group, restore);

	if (changeType == GROUP_CHANGED) {
		ForAllIndicators () {
			xkl_debug (200, "do repaint\n");
			nexariskbd_indicator_set_current_page_for_group
			    (gki, group);
		}
		NextIndicator ();
	}
}

void
nexariskbd_indicator_set_current_page (NexariskbdIndicator * gki)
{
	XklState *cur_state;
	cur_state = xkl_engine_get_current_state (globals.engine);
	if (cur_state->group >= 0)
		nexariskbd_indicator_set_current_page_for_group (gki,
							   cur_state->
							   group);
}

void
nexariskbd_indicator_set_current_page_for_group (NexariskbdIndicator * gki, int group)
{
	xkl_debug (200, "Revalidating for group %d\n", group);

	gtk_notebook_set_current_page (GTK_NOTEBOOK (gki), group + 1);

	nexariskbd_indicator_update_tooltips (gki);
}

typedef struct {
	XEvent event;
} PendingXklEventInd;

static void
nexariskbd_indicator_filter_x_evt (XEvent *xevent)
{
	xkl_engine_filter_events (globals.engine, xevent);
}

static gboolean
nexariskbd_indicator_deliver_x_evt (gpointer data)
{
	PendingXklEventInd *pending = data;

	nexariskbd_indicator_filter_x_evt (&pending->event);
	g_free (pending);
	return G_SOURCE_REMOVE;
}

#ifdef GDK_WINDOWING_X11
static Display      *xevt_display = NULL;
static GThread      *xevt_thread = NULL;
static volatile gint xevt_running = 0;

static gpointer
nexariskbd_indicator_xevt_thread (gpointer user_data G_GNUC_UNUSED)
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
			PendingXklEventInd *pending;

			XNextEvent (xevt_display, &xev);
			pending = g_new (PendingXklEventInd, 1);
			pending->event = xev;
			g_main_context_invoke (NULL,
					       nexariskbd_indicator_deliver_x_evt,
					       pending);
		}
	}

	return NULL;
}
#endif /* GDK_WINDOWING_X11 */

/* Should be called once for all widgets */
static void
nexariskbd_indicator_start_listen (void)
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
			xevt_thread = g_thread_new ("nexariskbd-ind-x-events",
						    nexariskbd_indicator_xevt_thread,
						    NULL);
		}
	}
#endif /* GDK_WINDOWING_X11 */

	xkl_engine_start_listen (globals.engine,
				 XKLL_TRACK_KEYBOARD_STATE);
}

/* Should be called once for all widgets */
static void
nexariskbd_indicator_stop_listen (void)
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

static void nexariskbd_indicator_init(NexariskbdIndicator* gki)
{
	GtkWidget *def_drawing;
	GtkNotebook *notebook;

	if (!g_slist_length(globals.widget_instances))
	{
		nexariskbd_indicator_global_init();
	}

	gki->priv = g_new0 (NexariskbdIndicatorPrivate, 1);

	notebook = GTK_NOTEBOOK (gtk_notebook_new ());
	gki->priv->notebook = GTK_WIDGET (notebook);

	xkl_debug (100, "Initiating the widget startup process for %p\n", gki);

	gtk_notebook_set_show_tabs (notebook, FALSE);
	gtk_notebook_set_show_border (notebook, FALSE);
	gtk_widget_set_hexpand (gki->priv->notebook, TRUE);
	gtk_widget_set_vexpand (gki->priv->notebook, TRUE);

	def_drawing = gtk_image_new_from_icon_name ("process-stop");
	gtk_image_set_pixel_size (GTK_IMAGE (def_drawing), 16);

	gtk_notebook_append_page (notebook, def_drawing,
				  gtk_label_new (""));
	gtk_widget_set_parent (gki->priv->notebook, GTK_WIDGET (gki));

	{
		GtkGesture *click = gtk_gesture_click_new ();
		GtkEventController *key = gtk_event_controller_key_new ();
		GtkEventController *scroll = gtk_event_controller_scroll_new (GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);

		g_signal_connect (click, "pressed",
				  G_CALLBACK (nexariskbd_indicator_gesture_pressed),
				  gki);
		g_signal_connect (key, "key-pressed",
				  G_CALLBACK (nexariskbd_indicator_key_pressed),
				  gki);
		g_signal_connect (scroll, "scroll",
				  G_CALLBACK (nexariskbd_indicator_scroll),
				  gki);

		gtk_widget_add_controller (GTK_WIDGET (gki), GTK_EVENT_CONTROLLER (click));
		gtk_widget_add_controller (GTK_WIDGET (gki), key);
		gtk_widget_add_controller (GTK_WIDGET (gki), scroll);
	}

	g_signal_connect (GTK_WIDGET (gki), "map",
			  G_CALLBACK (nexariskbd_indicator_map), NULL);

	if (globals.engine == NULL) {
		nexariskbd_indicator_set_tooltips (gki,
					     _
					     ("XKB initialization error"));
		return;
	}

	nexariskbd_indicator_set_tooltips (gki, NULL);

	nexariskbd_indicator_fill (gki);
	nexariskbd_indicator_set_current_page (gki);

	/* append AFTER all initialization work is finished */
	globals.widget_instances =
	    g_slist_append (globals.widget_instances, gki);
}

static void
nexariskbd_indicator_finalize (GObject * obj)
{
	NexariskbdIndicator *gki = NexarisKBD_INDICATOR (obj);
	xkl_debug (100,
		   "Starting the nexaris-kbd-indicator widget shutdown process for %p\n",
		   gki);

	/* remove BEFORE all termination work is finished */
	globals.widget_instances =
	    g_slist_remove (globals.widget_instances, gki);

	nexariskbd_indicator_cleanup (gki);

	xkl_debug (100,
		   "The instance of nexaris-kbd-indicator successfully finalized\n");

	g_free (gki->priv);

	G_OBJECT_CLASS (nexariskbd_indicator_parent_class)->finalize (obj);

	if (!g_slist_length (globals.widget_instances))
		nexariskbd_indicator_global_term ();
}

static void
nexariskbd_indicator_global_term (void)
{
	xkl_debug (100, "*** Last  NexariskbdIndicator instance *** \n");
	nexariskbd_indicator_stop_listen ();

	nexariskbd_desktop_config_stop_listen (&globals.cfg);
	nexariskbd_indicator_config_stop_listen (&globals.ind_cfg);

	nexariskbd_indicator_config_term (&globals.ind_cfg);
	nexariskbd_keyboard_config_term (&globals.kbd_cfg);
	nexariskbd_desktop_config_term (&globals.cfg);

	g_object_unref (G_OBJECT (globals.registry));
	globals.registry = NULL;
	g_object_unref (G_OBJECT (globals.engine));
	globals.engine = NULL;
	xkl_debug (100, "*** Terminated globals *** \n");
}

static void
nexariskbd_indicator_measure (GtkWidget      *widget,
			   GtkOrientation  orientation,
			   int              for_size,
			   int             *minimum,
			   int             *natural,
			   int             *minimum_baseline,
			   int             *natural_baseline)
{
	NexariskbdIndicator *gki = NexarisKBD_INDICATOR (widget);

	gtk_widget_measure (gki->priv->notebook, orientation, for_size,
			    minimum, natural,
			    minimum_baseline, natural_baseline);
}

static void
nexariskbd_indicator_size_allocate (GtkWidget *widget, int width, int height, int baseline)
{
	NexariskbdIndicator *gki = NexarisKBD_INDICATOR (widget);
	GtkAllocation allocation = { 0, 0, width, height };

	gtk_widget_size_allocate (gki->priv->notebook, &allocation, baseline);
}

static void
nexariskbd_indicator_snapshot (GtkWidget   *widget,
			    GtkSnapshot *snapshot)
{
	NexariskbdIndicator *gki = NexarisKBD_INDICATOR (widget);

	gtk_widget_snapshot_child (widget, gki->priv->notebook, snapshot);
}

static void
nexariskbd_indicator_class_init (NexariskbdIndicatorClass * klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

	xkl_debug (100, "*** First NexariskbdIndicator instance *** \n");

	memset (&globals, 0, sizeof (globals));

	/* Initing some global vars */
	globals.tooltips_format = "%s";

	/* Initing vtable */
	object_class->finalize = nexariskbd_indicator_finalize;



	widget_class->measure = nexariskbd_indicator_measure;
	widget_class->size_allocate = nexariskbd_indicator_size_allocate;
	widget_class->snapshot = nexariskbd_indicator_snapshot;

	/* Signals */
	g_signal_new ("reinit-ui", NexarisKBD_TYPE_INDICATOR,
		      G_SIGNAL_RUN_LAST,
		      G_STRUCT_OFFSET (NexariskbdIndicatorClass, reinit_ui),
		      NULL, NULL, nexariskbd_indicator_VOID__VOID,
		      G_TYPE_NONE, 0);
}

static void
nexariskbd_indicator_global_init (void)
{
	XklConfigRec *xklrec = xkl_config_rec_new ();

#ifdef GDK_WINDOWING_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
		globals.engine = xkl_engine_get_instance (gdk_x11_display_get_xdisplay (gdk_display_get_default ()));
#endif

	if (globals.engine == NULL)
	{
		xkl_debug (0, "Libxklavier initialization error");
		return;
	}

	g_signal_connect (globals.engine, "X-state-changed",
			  G_CALLBACK (nexariskbd_indicator_state_callback),
			  NULL);
	g_signal_connect (globals.engine, "X-config-changed",
			  G_CALLBACK (nexariskbd_indicator_kbd_cfg_callback),
			  NULL);

	nexariskbd_desktop_config_init (&globals.cfg, globals.engine);
	nexariskbd_keyboard_config_init (&globals.kbd_cfg, globals.engine);
	nexariskbd_indicator_config_init (&globals.ind_cfg, globals.engine);

	nexariskbd_desktop_config_start_listen (&globals.cfg,
					  (GCallback)
					  nexariskbd_indicator_cfg_changed,
					  NULL);
	nexariskbd_indicator_config_start_listen (&globals.ind_cfg,
					    (GCallback)
					    nexariskbd_indicator_ind_cfg_changed,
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
	nexariskbd_indicator_update_images ();
	nexariskbd_indicator_config_activate (&globals.ind_cfg);

	nexariskbd_indicator_load_group_names ((const gchar **) xklrec->layouts,
					 (const gchar **)
					 xklrec->variants);
	g_object_unref (G_OBJECT (xklrec));

	nexariskbd_indicator_start_listen ();

	xkl_debug (100, "*** Inited globals *** \n");
}

GtkWidget *
nexariskbd_indicator_new (void)
{
	return
	    GTK_WIDGET (g_object_new (nexariskbd_indicator_get_type (), NULL));
}

void
nexariskbd_indicator_set_parent_tooltips (NexariskbdIndicator * gki, gboolean spt)
{
	gki->priv->set_parent_tooltips = spt;
	nexariskbd_indicator_update_tooltips (gki);
}

void
nexariskbd_indicator_set_tooltips_format (const gchar format[])
{
	globals.tooltips_format = format;
	ForAllIndicators ()
	    nexariskbd_indicator_update_tooltips (gki);
	NextIndicator ()
}

/**
 * nexariskbd_indicator_get_xkl_engine:
 *
 * Returns: (transfer none): The engine shared by all NexariskbdIndicator objects
 */
XklEngine *
nexariskbd_indicator_get_xkl_engine ()
{
	return globals.engine;
}

/**
 * nexariskbd_indicator_get_group_names:
 *
 * Returns: (transfer none) (array zero-terminated=1): List of group names
 */
gchar **
nexariskbd_indicator_get_group_names ()
{
	return globals.full_group_names;
}

gchar *
nexariskbd_indicator_get_image_filename (guint group)
{
	if (!globals.ind_cfg.show_flags)
		return NULL;
	return nexariskbd_indicator_config_get_images_file (&globals.ind_cfg,
						      &globals.kbd_cfg,
						      group);
}

gdouble
nexariskbd_indicator_get_max_width_height_ratio (void)
{
	gdouble rv = 0.0;
	GSList *ip = globals.images;
	if (!globals.ind_cfg.show_flags)
		return 0;
	while (ip != NULL) {
		GdkPixbuf *img = GDK_PIXBUF (ip->data);
		gdouble r =
		    1.0 * gdk_pixbuf_get_width (img) /
		    gdk_pixbuf_get_height (img);
		if (r > rv)
			rv = r;
		ip = ip->next;
	}
	return rv;
}

void
nexariskbd_indicator_set_angle (NexariskbdIndicator * gki, gdouble angle)
{
	gki->priv->angle = angle;
}
