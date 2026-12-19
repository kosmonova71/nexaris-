/* -*- mode: C; c-file-style: "linux" -*- */
/*
 * libwnck based tasklist applet.
 * (C) 2001 Red Hat, Inc
 * (C) 2001 Alexander Larsson
 *
 * Authors: Alexander Larsson
 *
 */

#include <config.h>

#include <string.h>

#include <nexaris-panel-applet.h>
#include <nexaris-panel-applet-gsettings.h>
#include <nexaris-panel-compat.h>

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <gio/gio.h>

#ifdef HAVE_X11
#include <gdk/x11/gdkx.h>
#include <X11/Xatom.h>
#define WNCK_I_KNOW_THIS_IS_UNSTABLE
#endif /* HAVE_X11 */

#ifndef HAVE_X11
#ifdef HAVE_GTK4
#include <gdk/wayland/gdkwayland.h>
#else
#include <gdk/gdkwayland.h>
#endif
#endif

#ifdef WNCKLET_HAVE_WAYLAND
#ifdef HAVE_GTK4
#include <gdk/wayland/gdkwayland.h>
#else
#include <gdk/gdkwayland.h>
#endif
#include "wayland-backend.h"
#endif /* WNCKLET_HAVE_WAYLAND */

#define Nexaris_DESKTOP_USE_UNSTABLE_API
#include <libnexaris-desktop/nexaris-desktop-utils.h>

#include "wncklet.h"
#include "window-list.h"

#define WINDOW_LIST_ICON "nexaris-panel-window-list"
#define WINDOW_LIST_SCHEMA "org.nexaris.panel.applet.window-list"

#define WINDOW_LIST_PREVIEW_SCHEMA "org.nexaris.panel.applet.window-list-previews"

typedef enum {
  TASKLIST_NEVER_GROUP,
  TASKLIST_AUTO_GROUP,
  TASKLIST_ALWAYS_GROUP
} TasklistGroupingType;

typedef struct {
	GtkWidget* applet;
	GtkWidget* tasklist;
	GtkWidget* preview;
	int preview_x;
	int preview_y;

#ifdef HAVE_X11
	WnckHandle* wnck_handle;
#endif /* HAVE_X11 */

	gboolean show_window_thumbnails;
	gint thumbnail_size;
	gboolean include_all_workspaces;

	TasklistGroupingType grouping;
	gboolean move_unminimized_windows;
	gboolean scroll_enable;
	gboolean middle_click_close;

	GtkOrientation orientation;
	int size;
	gint last_alloc_width;
	gint last_alloc_height;
#if !defined(WNCKLET_INPROCESS) && TRUE
	gboolean needs_hints;
#endif

	/* Properties: */
	GtkWidget* properties_dialog;
	GtkWidget* wayland_info_label;
	GtkWidget* show_current_radio;
	GtkWidget* show_all_radio;
	GtkWidget* window_thumbnail_box;
	GtkWidget* show_thumbnails_check;
	GtkWidget* thumbnail_size_label;
	GtkWidget* thumbnail_size_spin;
	GtkWidget* never_group_radio;
	GtkWidget* auto_group_radio;
	GtkWidget* always_group_radio;
	GtkWidget* move_minimized_radio;
	GtkWidget* mouse_scroll_check;
	GtkWidget* middle_click_close_check;
	GtkWidget* change_workspace_radio;
	GtkWidget* minimized_windows_box;
	GtkWidget* window_grouping_box;
	GtkWidget* window_list_content_box;

	GSettings* settings;
	GSettings* preview_settings;
} TasklistData;

static void call_system_monitor(GSimpleAction* action, GVariant* param, TasklistData* tasklist);
static void display_properties_dialog(GSimpleAction* action, GVariant* param, TasklistData* tasklist);
static void display_help_dialog(GSimpleAction* action, GVariant* param, TasklistData* tasklist);
static void display_about_dialog(GSimpleAction* action, GVariant* param, TasklistData* tasklist);
static void destroy_tasklist(GtkWidget* widget, TasklistData* tasklist);

static void tasklist_update(TasklistData* tasklist)
{
	if (tasklist->orientation == GTK_ORIENTATION_HORIZONTAL)
	{
		gtk_widget_set_size_request(GTK_WIDGET(tasklist->tasklist), -1, tasklist->size);
	}
	else
	{
		gtk_widget_set_size_request(GTK_WIDGET(tasklist->tasklist), tasklist->size, -1);
	}

#ifdef HAVE_X11
	if (WNCK_IS_TASKLIST (tasklist->tasklist))
	{
		WnckTasklistGroupingType grouping;
		switch (tasklist->grouping)
		{
			case TASKLIST_NEVER_GROUP:
				grouping = WNCK_TASKLIST_NEVER_GROUP;
				break;
			case TASKLIST_AUTO_GROUP:
				grouping = WNCK_TASKLIST_AUTO_GROUP;
				break;
			case TASKLIST_ALWAYS_GROUP:
				grouping = WNCK_TASKLIST_ALWAYS_GROUP;
				break;
			default:
				grouping = WNCK_TASKLIST_NEVER_GROUP;
		}
		wnck_tasklist_set_grouping(WNCK_TASKLIST(tasklist->tasklist), grouping);
		wnck_tasklist_set_include_all_workspaces(WNCK_TASKLIST(tasklist->tasklist), tasklist->include_all_workspaces);
		wnck_tasklist_set_switch_workspace_on_unminimize(WNCK_TASKLIST(tasklist->tasklist), tasklist->move_unminimized_windows);
		wnck_tasklist_set_scroll_enabled (WNCK_TASKLIST(tasklist->tasklist), tasklist->scroll_enable);
		wnck_tasklist_set_middle_click_close (WNCK_TASKLIST (tasklist->tasklist), tasklist->middle_click_close);
	}
#endif /* HAVE_X11 */
#if defined(HAVE_X11) && !defined(WNCKLET_HAVE_WAYLAND)
	else
	{
		gtk_widget_queue_resize (GTK_WIDGET (tasklist->tasklist));
	}
#endif

#ifdef WNCKLET_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY(gdk_display_get_default()))
	{
		WaylandTasklistGroupingType grouping;
		switch (tasklist->grouping)
		{
			case TASKLIST_NEVER_GROUP:
				grouping = WAYLAND_TASKLIST_NEVER_GROUP;
				break;
			case TASKLIST_AUTO_GROUP:
				grouping = WAYLAND_TASKLIST_AUTO_GROUP;
				break;
			case TASKLIST_ALWAYS_GROUP:
				grouping = WAYLAND_TASKLIST_ALWAYS_GROUP;
				break;
			default:
				grouping = WAYLAND_TASKLIST_NEVER_GROUP;
		}
		wayland_tasklist_set_grouping (tasklist->tasklist, grouping);
		wayland_tasklist_set_scroll_enabled (tasklist->tasklist, tasklist->scroll_enable);
		wayland_tasklist_set_middle_click_close (tasklist->tasklist, tasklist->middle_click_close);
	}
#endif /* WNCKLET_HAVE_WAYLAND */
}

static void tasklist_apply_orientation(TasklistData* tasklist)
{
#ifdef HAVE_X11
	if (WNCK_IS_TASKLIST(tasklist->tasklist))
	{
		wnck_tasklist_set_orientation(WNCK_TASKLIST(tasklist->tasklist), tasklist->orientation);
	}
#endif /* HAVE_X11 */
#if defined(HAVE_X11) && !defined(WNCKLET_HAVE_WAYLAND)
	else
	{
		gtk_widget_queue_resize (GTK_WIDGET (tasklist->tasklist));
	}
#endif

#ifdef WNCKLET_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY(gdk_display_get_default()))
	{
		wayland_tasklist_set_orientation(tasklist->tasklist, tasklist->orientation);
	}
#endif
}

static void tasklist_set_button_relief(TasklistData* tasklist, int relief)
{
#ifdef HAVE_X11
	if (WNCK_IS_TASKLIST(tasklist->tasklist))
	{
		wnck_tasklist_set_button_relief(WNCK_TASKLIST(tasklist->tasklist), relief);
	}
#endif /* HAVE_X11 */

	/* Not implemented for Wayland */
}

static const int* tasklist_get_size_hint_list(TasklistData* tasklist, int* n_elements)
{
#ifdef HAVE_X11
	if (WNCK_IS_TASKLIST(tasklist->tasklist))
	{
		/* GTK4: size hints are derived from the widget's own
		 * measure implementation; no separate hint list. */
		*n_elements = 0;
		return NULL;
	}
	else
#endif /* HAVE_X11 */

	{
		/* Not implemented for Wayland */
		*n_elements = 0;
		return NULL;
	}
}

static void display_properties_help(GtkWidget* widget, TasklistData* tasklist)
{
	wncklet_display_help(widget, "nexaris-user-guide", "windowlist-prefs", WINDOW_LIST_ICON);
}

static void applet_change_orient(NexarisPanelApplet* applet, NexarisPanelAppletOrient orient, TasklistData* tasklist)
{
	GtkOrientation new_orient;

	switch (orient)
	{
		case Nexaris_PANEL_APPLET_ORIENT_LEFT:
		case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
			new_orient = GTK_ORIENTATION_VERTICAL;
			break;
		case Nexaris_PANEL_APPLET_ORIENT_UP:
		case Nexaris_PANEL_APPLET_ORIENT_DOWN:
		default:
			new_orient = GTK_ORIENTATION_HORIZONTAL;
			break;
	}

	if (new_orient == tasklist->orientation)
		return;

	tasklist->orientation = new_orient;
	tasklist_apply_orientation (tasklist);

	tasklist_update(tasklist);
}

static void applet_change_background(NexarisPanelApplet* applet, NexarisPanelAppletBackgroundType type, GdkRGBA* color, cairo_pattern_t* pattern, TasklistData* tasklist)
{
	switch (type)
	{
		case PANEL_NO_BACKGROUND:
		case PANEL_COLOR_BACKGROUND:
		case PANEL_PIXMAP_BACKGROUND:
			tasklist_set_button_relief(tasklist, 0 /* GTK_RELIEF_NONE */);
			break;
	}
}

#ifdef HAVE_X11
static cairo_surface_t*
preview_window_thumbnail (WnckWindow   *wnck_window,
                          TasklistData *tasklist,
                          int          *thumbnail_width,
                          int          *thumbnail_height,
                          int          *thumbnail_scale)
{
	Display *xdpy;
	Window win, frame, parent, root;
	Window *children;
	unsigned int nchildren;
	cairo_surface_t *thumbnail;
	cairo_t *cr;
	cairo_surface_t *src_surface;
	double ratio;
	int width, height, scale;
	int src_x = 0, src_y = 0;
	XImage *ximage;
	XWindowAttributes attrs;

	win = wnck_window_get_xid (wnck_window);
	xdpy = panel_x11_display_get_xdisplay (gdk_display_get_default ());

	/* Find the frame window (WM parent) which includes decorations */
	frame = win;
	if (XQueryTree (xdpy, win, &root, &parent, &children, &nchildren))
	{
		if (children)
			XFree (children);
		if (parent != root)
			frame = parent;
	}

	if (!XGetWindowAttributes (xdpy, frame, &attrs))
	{
		return NULL;
	}

	*thumbnail_scale = scale = gdk_surface_get_scale_factor (
		gtk_native_get_surface (gtk_widget_get_native (tasklist->applet)));
	width = attrs.width;
	height = attrs.height;

	/* Strip invisible resize borders using _NET_FRAME_EXTENTS */
	if (frame != win)
	{
		Atom frame_extents = XInternAtom (xdpy, "_NET_FRAME_EXTENTS", False);
		Atom type;
		int fmt;
		unsigned long nitems, bytes;
		unsigned char *data = NULL;

		if (XGetWindowProperty (xdpy, win, frame_extents, 0, 4, False,
		                        XA_CARDINAL, &type, &fmt, &nitems, &bytes,
		                        &data) == Success && data && nitems >= 4)
		{
			unsigned long *ext = (unsigned long *) data;
			XWindowAttributes wa;

			if (XGetWindowAttributes (xdpy, win, &wa))
			{
				int vis_w = (wa.width  + ext[0] + ext[1]) / scale;
				int vis_h = (wa.height + ext[2] + ext[3]) / scale;
				int border_x = (wa.x - (int) ext[0]) / scale;
				int border_y = (wa.y - (int) ext[2]) / scale;

				if (border_x > 0 && vis_w < width)
				{
					src_x = border_x;
					width = vis_w;
				}
				if (border_y > 0 && vis_h < height)
				{
					src_y = border_y;
					height = vis_h;
				}
			}
		}
		if (data)
			XFree (data);
	}

	/* Scale to configured size while maintaining aspect ratio */
	if (width > height)
	{
		int max_size = MIN (width, tasklist->thumbnail_size);
		ratio = (double) max_size / (double) width;
		*thumbnail_width = max_size * scale;
		*thumbnail_height = (int) ((double) height * ratio) * scale;
	}
	else
	{
		int max_size = MIN (height, tasklist->thumbnail_size);
		ratio = (double) max_size / (double) height;
		*thumbnail_height = max_size * scale;
		*thumbnail_width = (int) ((double) width * ratio) * scale;
	}

	ximage = XGetImage (xdpy, frame, src_x, src_y, width, height,
	                   AllPlanes, ZPixmap);
	if (ximage == NULL)
	{
		return NULL;
	}

	/* Wrap the XImage pixels in a cairo RGB24 surface (BGRX byte order
	 * matches on little-endian X11 32bpp visuals). */
	if (ximage->bits_per_pixel == 32 && ximage->byte_order == LSBFirst)
	{
		src_surface = cairo_image_surface_create_for_data (
			(unsigned char *) ximage->data, CAIRO_FORMAT_RGB24,
			ximage->width, ximage->height, ximage->bytes_per_line);
	}
	else if (ximage->bits_per_pixel == 24)
	{
		/* Fall back to a slower manual copy for 24bpp. */
		cairo_surface_t *tmp = cairo_image_surface_create (CAIRO_FORMAT_RGB24,
		                                                  ximage->width,
		                                                  ximage->height);
		cairo_t *tmp_cr = cairo_create (tmp);
		cairo_surface_t *xsurf = cairo_image_surface_create_for_data (
			(unsigned char *) ximage->data, CAIRO_FORMAT_RGB24,
			ximage->width, ximage->height, ximage->bytes_per_line);
		cairo_set_source_surface (tmp_cr, xsurf, 0, 0);
		cairo_paint (tmp_cr);
		cairo_destroy (tmp_cr);
		cairo_surface_destroy (xsurf);
		src_surface = tmp;
	}
	else
	{
		XDestroyImage (ximage);
		return NULL;
	}

	thumbnail = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
	                                        *thumbnail_width,
	                                        *thumbnail_height);
	cairo_surface_set_device_scale (thumbnail, scale, scale);
	cr = cairo_create (thumbnail);
	cairo_scale (cr,
	             (double) *thumbnail_width / scale / width,
	             (double) *thumbnail_height / scale / height);
	cairo_set_source_surface (cr, src_surface, 0, 0);
	cairo_paint (cr);
	cairo_destroy (cr);
	cairo_surface_destroy (src_surface);
	XDestroyImage (ximage);

	return thumbnail;
}

static int g_int_compare(gconstpointer a, gconstpointer b)
{
	gint a_val = GPOINTER_TO_INT(a);
	gint b_val = GPOINTER_TO_INT(b);
	if (a_val > b_val) return -1;
	if (a_val == b_val) return 0;
	return 1;
}

static int find_offset(GList *list, gdouble target)
{
	GList *node = list;
	while (node != NULL) {
		int value = GPOINTER_TO_INT(node->data);
		if (value <= target)
			return value;
		node = node->next;
	}
	return -1;
}

#define PREVIEW_PADDING 5
static void
preview_window_reposition (WnckTasklist    *tl,
                           TasklistData    *tasklist,
                           int              width,
                           int              height,
                           int              scale)
{
	/* Known issues:
	 * - When grouping is toggled the previews won't be centered correctly until a new window is opened or one is closed.
	 * - Previews are not shown at all for grouped windows, this function is not called when hovering over those.
	 */

	GdkMonitor *monitor;
	GdkRectangle monitor_geom;
	NexarisPanelAppletOrient orient;
	gdouble x_pos, y_pos;
	int x_offset, y_offset;

	Display *xdpy;
	Window root;
	Window child;
	int root_x, root_y;
	int win_x, win_y;
	unsigned int mask;
	graphene_rect_t bounds;
	GtkWidget *toplevel;
	GdkSurface *surface;
	GdkDisplay *display;

	xdpy = panel_x11_display_get_xdisplay (gdk_display_get_default ());
	display = gdk_display_get_default ();

	/* Get mouse position in root coordinates */
	root = DefaultRootWindow (xdpy);
	if (XQueryPointer (xdpy, root, &root, &child, &root_x, &root_y,
	                   &win_x, &win_y, &mask))
	{
		x_pos = root_x;
		y_pos = root_y;
	}
	else
	{
		x_pos = 0;
		y_pos = 0;
	}

	/* Get geometry of the monitor containing the tasklist widget */
	toplevel = gtk_widget_get_ancestor (GTK_WIDGET (tl), GTK_TYPE_WINDOW);
	if (toplevel == NULL)
		toplevel = GTK_WIDGET (tl);
	surface = gtk_native_get_surface (gtk_widget_get_native (toplevel));
	monitor = gdk_display_get_monitor_at_surface (display, surface);
	if (monitor == NULL)
	{
		GListModel *monitors = gdk_display_get_monitors (display);
		if (monitors != NULL && g_list_model_get_n_items (monitors) > 0)
			monitor = g_list_model_get_item (monitors, 0);
	}
	gdk_monitor_get_geometry (monitor, &monitor_geom);

	/* Get the position where the window list applet starts, in
	 * coordinates relative to the toplevel surface. */
	if (gtk_widget_compute_bounds (gtk_widget_get_parent (GTK_WIDGET (tl)),
	                               toplevel, &bounds))
	{
		x_offset = (int) graphene_rect_get_x (&bounds);
		y_offset = (int) graphene_rect_get_y (&bounds);
	}
	else
	{
		x_offset = 0;
		y_offset = 0;
	}

	/* Get panel orientation */
	orient = nexaris_panel_applet_get_orient (Nexaris_PANEL_APPLET (tasklist->applet));

	/* Add padding to clear the panel */
	switch (orient)
	{
		case Nexaris_PANEL_APPLET_ORIENT_LEFT:
			x_pos = monitor_geom.width + monitor_geom.x - width - tasklist->size - PREVIEW_PADDING;
			break;
		case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
			x_pos = monitor_geom.x + tasklist->size + PREVIEW_PADDING;
			break;
		case Nexaris_PANEL_APPLET_ORIENT_UP:
			y_pos = monitor_geom.height + monitor_geom.y - height - tasklist->size - PREVIEW_PADDING;
			break;
		case Nexaris_PANEL_APPLET_ORIENT_DOWN:
		default:
			y_pos = monitor_geom.y + tasklist->size + PREVIEW_PADDING;
			break;
	}

	/* Collect the allocation.x/y values of each button into lists.
	 * We need to iterate over all of them because grouped buttons will be the last children,
	 * even though they are positioned at the beginning. And not all buttons will have the exact same width.
	 * This allows us to avoid off-by-one errors that would cause the preview to be positioned over the adjacent button. */
	GList *alloc_x_list = NULL;
	GList *alloc_y_list = NULL;
	graphene_rect_t last_alloc = GRAPHENE_RECT_INIT (0, 0, 1, 1);
	GtkWidget *wchild;

	for (wchild = gtk_widget_get_first_child (GTK_WIDGET (tl));
	     wchild != NULL;
	     wchild = gtk_widget_get_next_sibling (wchild))
	{
		if (g_strcmp0 (gtk_widget_get_name (wchild), "tasklist-button") == 0) {
			graphene_rect_t bounds;

			if (!gtk_widget_compute_bounds (wchild, GTK_WIDGET (tl), &bounds))
				continue;

			/* Skip grouped buttons: these usually have alloc width/heigh=1, except right after grouping is toggled.
			 * Then simply open or close a new window to get the correct offset. */
			if (graphene_rect_get_width (&bounds) < 2 || graphene_rect_get_height (&bounds) < 2)
			{
				continue;
			}

			/* Keep x and y offsets in sorted lists */
			alloc_x_list = g_list_insert_sorted (alloc_x_list, GINT_TO_POINTER((int) graphene_rect_get_x (&bounds)), g_int_compare);
			alloc_y_list = g_list_insert_sorted (alloc_y_list, GINT_TO_POINTER((int) graphene_rect_get_y (&bounds)), g_int_compare);

			/* The width/height from the last allocation will be used for centering the preview.
			 * It might be off by a pixel because not all buttons have the exact same width/height but this isn't critical. */
			last_alloc = bounds;
		}
	}

	/* Center preview at the midpoint of the tasklist button */
	if (orient == Nexaris_PANEL_APPLET_ORIENT_LEFT || orient == Nexaris_PANEL_APPLET_ORIENT_RIGHT)
	{
		/* Vertical panel */
		y_pos = y_offset + find_offset (alloc_y_list, y_pos - y_offset) + ((int) graphene_rect_get_height (&last_alloc) - height) / 2;
		y_pos = y_pos < PREVIEW_PADDING ? PREVIEW_PADDING : y_pos;
	}
	else if (orient == Nexaris_PANEL_APPLET_ORIENT_UP || orient == Nexaris_PANEL_APPLET_ORIENT_DOWN)
	{
		/* Horizontal panel */
		x_pos = x_offset + find_offset (alloc_x_list, x_pos - x_offset) + ((int) graphene_rect_get_width (&last_alloc) - width) / 2;
		x_pos = x_pos < PREVIEW_PADDING ? PREVIEW_PADDING : x_pos;
	}

	g_list_free (alloc_x_list);
	g_list_free (alloc_y_list);

	tasklist->preview_x = x_pos;
	tasklist->preview_y = y_pos;
}

static void preview_window_snapshot (GtkWidget *widget, GtkSnapshot *snapshot, cairo_surface_t *thumbnail)
{
	cairo_t *cr;
	int w = gtk_widget_get_width (widget);
	int h = gtk_widget_get_height (widget);

	cr = gtk_snapshot_append_cairo (snapshot,
	                                &GRAPHENE_RECT_INIT (0, 0, w, h));
	cairo_set_source_surface (cr, thumbnail, 0, 0);
	cairo_paint (cr);
	cairo_destroy (cr);
}

static gboolean applet_enter_notify_event (WnckTasklist *tl, GList *wnck_windows, TasklistData *tasklist)
{
	cairo_surface_t *thumbnail;
	WnckWindow *wnck_window = NULL;
	int n_windows;
	int thumbnail_width;
	int thumbnail_height;
	int thumbnail_scale;

	if (tasklist->preview != NULL)
	{
		gtk_window_destroy (GTK_WINDOW (tasklist->preview));
		tasklist->preview = NULL;
	}

	if (!tasklist->show_window_thumbnails || wnck_windows == NULL)
		return FALSE;

	n_windows = g_list_length (wnck_windows);
	/* TODO: Display a list of stacked thumbnails for grouped windows. */
	if (n_windows == 1)
	{
		GList* l = wnck_windows;
		if (l != NULL)
			wnck_window = (WnckWindow*)l->data;
	}

	if (wnck_window == NULL)
		return FALSE;

	/* Do not show preview if window is not visible nor in current workspace */
	if (!wnck_window_is_visible_on_workspace (wnck_window,
						  wnck_screen_get_active_workspace (wncklet_get_screen (tasklist->wnck_handle, tasklist->applet))))
		return FALSE;

	thumbnail = preview_window_thumbnail (wnck_window, tasklist, &thumbnail_width, &thumbnail_height, &thumbnail_scale);

	if (thumbnail == NULL)
		return FALSE;

	/* Create window to display preview */
	tasklist->preview = gtk_window_new ();

	gtk_window_set_decorated (GTK_WINDOW (tasklist->preview), FALSE);
	gtk_window_set_default_size (GTK_WINDOW (tasklist->preview), thumbnail_width/thumbnail_scale, thumbnail_height/thumbnail_scale);
	gtk_window_set_resizable (GTK_WINDOW (tasklist->preview), FALSE);
	preview_window_reposition (tl, tasklist, thumbnail_width/thumbnail_scale, thumbnail_height/thumbnail_scale, thumbnail_scale);

	gtk_window_present (GTK_WINDOW (tasklist->preview));

	/* GTK4 has no gtk_window_move(); position the popup via X11. */
	{
		GdkSurface *surface = gtk_native_get_surface (
			gtk_widget_get_native (tasklist->preview));
		if (surface != NULL && GDK_IS_X11_SURFACE (surface))
		{
			Display *xdpy = panel_x11_display_get_xdisplay (gdk_display_get_default ());
			XMoveWindow (xdpy, panel_x11_surface_get_xid (surface),
			             tasklist->preview_x, tasklist->preview_y);
			XFlush (xdpy);
		}
	}

	g_signal_connect_data (tasklist->preview, "snapshot",
	                       G_CALLBACK (preview_window_snapshot), thumbnail,
	                       (GClosureNotify) G_CALLBACK (cairo_surface_destroy),
	                       0);

	return FALSE;
}

static gboolean applet_leave_notify_event (WnckTasklist *tl, GList *wnck_windows, TasklistData *tasklist)
{
	if (tasklist->preview != NULL)
	{
		gtk_window_destroy (GTK_WINDOW (tasklist->preview));
		tasklist->preview = NULL;
	}

	return FALSE;
}
#endif /* HAVE_X11 */

static void applet_change_pixel_size(NexarisPanelApplet* applet, gint size, TasklistData* tasklist)
{
	if (tasklist->size == size)
		return;

	tasklist->size = size;

	tasklist_update(tasklist);
}

/* TODO: this is sad, should be used a function to retrieve  applications from
 *  .desktop or some like that. */
static const char* system_monitors[] = {
	"nexaris-system-monitor",
	"gnome-system-monitor",
};



static void tasklist_properties_update_content_radio(TasklistData* tasklist)
{
	GtkWidget* button;

	if (tasklist->show_current_radio == NULL)
		return;

	if (tasklist->include_all_workspaces)
	{
		button = tasklist->show_all_radio;
	}
	else
	{
		button = tasklist->show_current_radio;
	}

	if (!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)))
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), TRUE);

	gtk_widget_set_sensitive(tasklist->minimized_windows_box, tasklist->include_all_workspaces);
}

static void display_all_workspaces_changed(GSettings* settings, gchar* key, TasklistData* tasklist)
{
	gboolean value;

	value = g_settings_get_boolean(settings, key);

	tasklist->include_all_workspaces = (value != 0);
	tasklist_update(tasklist);

	tasklist_properties_update_content_radio(tasklist);
}

static void tasklist_update_thumbnail_size_spin(TasklistData* tasklist)
{
	GtkWidget* button;

	if (!tasklist->thumbnail_size)
		return;

	button = tasklist->thumbnail_size_spin;

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(button), (gdouble)tasklist->thumbnail_size);
}

static void show_thumbnails_changed(GSettings* settings, gchar* key, TasklistData* tasklist)
{
    tasklist->show_window_thumbnails = g_settings_get_boolean (settings, key);
}

static void thumbnail_size_changed(GSettings *settings, gchar* key, TasklistData* tasklist)
{
	tasklist->thumbnail_size = g_settings_get_int(settings, key);
	tasklist_update_thumbnail_size_spin(tasklist);
}

static GtkWidget* get_grouping_button(TasklistData* tasklist, TasklistGroupingType type)
{
	switch (type)
	{
		default:
		case TASKLIST_NEVER_GROUP:
			return tasklist->never_group_radio;
			break;
		case TASKLIST_AUTO_GROUP:
			return tasklist->auto_group_radio;
			break;
		case TASKLIST_ALWAYS_GROUP:
			return tasklist->always_group_radio;
			break;
	}
}

static void group_windows_changed(GSettings* settings, gchar* key, TasklistData* tasklist)
{
	TasklistGroupingType type;
	GtkWidget* button;

	type = g_settings_get_enum (settings, key);

	tasklist->grouping = type;
	tasklist_update(tasklist);

	button = get_grouping_button(tasklist, type);

	if (button && !gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)))
	{
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), TRUE);
	}
}

static void tasklist_update_unminimization_radio(TasklistData* tasklist)
{
	GtkWidget* button;

	if (tasklist->move_minimized_radio == NULL)
		return;

	if (tasklist->move_unminimized_windows)
	{
		button = tasklist->move_minimized_radio;
	}
	else
	{
		button = tasklist->change_workspace_radio;
	}

	if (!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)))
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), TRUE);
}

static void move_unminimized_windows_changed(GSettings* settings, gchar* key, TasklistData* tasklist)
{
	gboolean value;

	value = g_settings_get_boolean(settings, key);

	tasklist->move_unminimized_windows = (value != 0);
	tasklist_update(tasklist);

	tasklist_update_unminimization_radio(tasklist);
}

static void scroll_enabled_changed (GSettings* settings, gchar* key, TasklistData* tasklist)
{
	tasklist->scroll_enable = g_settings_get_boolean (settings, key);
	tasklist_update(tasklist);
}

static void middle_click_close_changed (GSettings* settings, gchar* key, TasklistData* tasklist)
{
	tasklist->middle_click_close = g_settings_get_boolean (settings, key);
	tasklist_update(tasklist);
}

static void setup_gsettings(TasklistData* tasklist)
{
	tasklist->settings = nexaris_panel_applet_settings_new (Nexaris_PANEL_APPLET (tasklist->applet), WINDOW_LIST_SCHEMA);

	g_signal_connect (tasklist->settings,
					  "changed::display-all-workspaces",
					  G_CALLBACK (display_all_workspaces_changed),
					  tasklist);

	tasklist->preview_settings = nexaris_panel_applet_settings_new (Nexaris_PANEL_APPLET (tasklist->applet), WINDOW_LIST_PREVIEW_SCHEMA);

	g_signal_connect (tasklist->preview_settings,
					  "changed::show-window-thumbnails",
					  G_CALLBACK (show_thumbnails_changed),
					  tasklist);

	g_signal_connect (tasklist->preview_settings,
					  "changed::thumbnail-window-size",
					  G_CALLBACK (thumbnail_size_changed),
					  tasklist);
	g_signal_connect (tasklist->settings,
					  "changed::group-windows",
					  G_CALLBACK (group_windows_changed),
					  tasklist);
	g_signal_connect (tasklist->settings,
					  "changed::move-unminimized-windows",
					  G_CALLBACK (move_unminimized_windows_changed),
					  tasklist);
	g_signal_connect (tasklist->settings,
					  "changed::scroll-enabled",
					  G_CALLBACK (scroll_enabled_changed),
					  tasklist);
	g_signal_connect (tasklist->settings,
					  "changed::middle-click-close",
					  G_CALLBACK (middle_click_close_changed),
					  tasklist);
}

static void update_size_hints(TasklistData *tasklist)
{
	int len;
	const int* size_hints;

	size_hints = tasklist_get_size_hint_list (tasklist, &len);

	g_assert(len % 2 == 0);

#if !defined(WNCKLET_INPROCESS) && TRUE
	/* HACK: When loading the WnckTasklist initially, it reports size hints as though there were
	 * no elements in the Tasklist. This causes a rendering issue when built out-of-process in
	 * HiDPI displays. We keep a flag to skip size hinting until WnckTasklist has something to
	 * show. */
	if (!tasklist->needs_hints)
	{
		int i;
		for (i = 0; i < len; i++)
		{
			if (size_hints[i])
			{
				tasklist->needs_hints = TRUE;
				break;
			}
		}
	}

	if (tasklist->needs_hints)
#endif
		nexaris_panel_applet_set_size_hints(Nexaris_PANEL_APPLET(tasklist->applet), size_hints, len, 0);
}

/* GTK4 has no "size-allocate" signal; poll the applet allocation each
 * frame and update size hints only when it changes. */
static gboolean applet_size_allocate_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data)
{
	TasklistData *tasklist = user_data;
	int width = gtk_widget_get_width (widget);
	int height = gtk_widget_get_height (widget);

	if (width != tasklist->last_alloc_width ||
	    height != tasklist->last_alloc_height)
	{
		tasklist->last_alloc_width = width;
		tasklist->last_alloc_height = height;
		update_size_hints(tasklist);
	}

	return G_SOURCE_CONTINUE;
}

gboolean window_list_applet_fill(NexarisPanelApplet* applet)
{
	TasklistData* tasklist;
	GSimpleActionGroup *actions;
	GtkCssProvider     *provider;
	GMenu             *menu;
	GSimpleAction     *action;

	tasklist = g_new0(TasklistData, 1);

	tasklist->applet = GTK_WIDGET(applet);

	provider = gtk_css_provider_new ();
	gtk_css_provider_load_from_string (provider,
										".nexaris-panel-menu-bar button,\n"
										" #tasklist-button {\n"
										" padding: 0px;\n"
										" margin: 0px;\n }\n"
										" #tasklist-button.urgent {\n"
										" font-weight: bold;\n }");
	gtk_style_context_add_provider_for_display (gtk_widget_get_display (tasklist->applet),
						     GTK_STYLE_PROVIDER (provider),
						     GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref (provider);

	nexaris_panel_applet_set_flags(Nexaris_PANEL_APPLET(tasklist->applet), Nexaris_PANEL_APPLET_EXPAND_MAJOR | Nexaris_PANEL_APPLET_EXPAND_MINOR | Nexaris_PANEL_APPLET_HAS_HANDLE);

	setup_gsettings(tasklist);

	tasklist->include_all_workspaces = g_settings_get_boolean (tasklist->settings, "display-all-workspaces");

	tasklist->show_window_thumbnails = g_settings_get_boolean (tasklist->preview_settings, "show-window-thumbnails");

	tasklist->thumbnail_size = g_settings_get_int (tasklist->preview_settings, "thumbnail-window-size");

	tasklist->grouping = g_settings_get_enum (tasklist->settings, "group-windows");

	tasklist->move_unminimized_windows = g_settings_get_boolean (tasklist->settings, "move-unminimized-windows");

	tasklist->scroll_enable = g_settings_get_boolean (tasklist->settings, "scroll-enabled");

	tasklist->middle_click_close = g_settings_get_boolean (tasklist->settings, "middle-click-close");

	tasklist->size = nexaris_panel_applet_get_size(applet);

#if !defined(WNCKLET_INPROCESS) && TRUE
	tasklist->needs_hints = FALSE;
#endif

	switch (nexaris_panel_applet_get_orient(applet))
	{
		case Nexaris_PANEL_APPLET_ORIENT_LEFT:
		case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
			tasklist->orientation = GTK_ORIENTATION_VERTICAL;
			break;
		case Nexaris_PANEL_APPLET_ORIENT_UP:
		case Nexaris_PANEL_APPLET_ORIENT_DOWN:
		default:
			tasklist->orientation = GTK_ORIENTATION_HORIZONTAL;
			break;
	}

#ifdef HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
	{
		tasklist->wnck_handle = wnck_handle_new(WNCK_CLIENT_TYPE_PAGER);
		tasklist->tasklist = wnck_tasklist_new_with_handle(tasklist->wnck_handle);

		g_signal_connect (tasklist->tasklist, "task-enter-notify",
		                  G_CALLBACK (applet_enter_notify_event),
		                  tasklist);
		g_signal_connect (tasklist->tasklist, "task-leave-notify",
		                  G_CALLBACK (applet_leave_notify_event),
		                  tasklist);
	}
	else
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ()))
	{
		tasklist->tasklist = wayland_tasklist_new();
	}
	else
#endif /* WNCKLET_HAVE_WAYLAND */

	{
		tasklist->tasklist = gtk_label_new ("[Tasklist not supported on this platform]");
	}

	tasklist_apply_orientation(tasklist);

	g_signal_connect (tasklist->tasklist, "destroy",
	                  G_CALLBACK (destroy_tasklist),
	                  tasklist);
	g_object_weak_ref (G_OBJECT (tasklist->tasklist),
	                    (GWeakNotify) destroy_tasklist, tasklist);
	tasklist->last_alloc_width = -1;
	tasklist->last_alloc_height = -1;
	gtk_widget_add_tick_callback (tasklist->applet,
	                              applet_size_allocate_tick,
	                              tasklist, NULL);

	gtk_widget_set_parent (tasklist->tasklist, tasklist->applet);

	g_signal_connect (tasklist->applet, "change-orient",
	                  G_CALLBACK (applet_change_orient),
	                  tasklist);
	g_signal_connect (tasklist->applet, "change-size",
	                  G_CALLBACK (applet_change_pixel_size),
	                  tasklist);
	g_signal_connect (tasklist->applet, "change-background",
	                  G_CALLBACK(applet_change_background),
	                  tasklist);

	actions = g_simple_action_group_new ();

	/* disable the item of system monitor, if not exists.
	 * example, nexaris-system-monitor, o gnome-system-monitor */
	{
		char* programpath;
		gsize i;
		gboolean monitor_found = FALSE;

		for (i = 0; i < G_N_ELEMENTS(system_monitors); i += 1)
		{
			programpath = g_find_program_in_path(system_monitors[i]);
			if (programpath != NULL)
			{
				g_free(programpath);
				monitor_found = TRUE;
				break;
			}
		}

		if (monitor_found)
		{
			action = g_simple_action_new ("system-monitor", NULL);
			g_signal_connect (action, "activate",
			                  G_CALLBACK (call_system_monitor), tasklist);
			g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
			g_object_unref (action);
		}
	}

	if (!nexaris_panel_applet_get_locked_down(Nexaris_PANEL_APPLET(tasklist->applet)))
	{
		action = g_simple_action_new ("preferences", NULL);
		g_signal_connect (action, "activate",
		                  G_CALLBACK (display_properties_dialog), tasklist);
		g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
		g_object_unref (action);
	}

	action = g_simple_action_new ("help", NULL);
	g_signal_connect (action, "activate",
	                  G_CALLBACK (display_help_dialog), tasklist);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	action = g_simple_action_new ("about", NULL);
	g_signal_connect (action, "activate",
	                  G_CALLBACK (display_about_dialog), tasklist);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	gtk_widget_insert_action_group (GTK_WIDGET (tasklist->applet), "tasklist", G_ACTION_GROUP (actions));

	menu = g_menu_new ();
	if (g_action_group_has_action (G_ACTION_GROUP (actions), "system-monitor"))
		g_menu_append (menu, _("_System Monitor"), "tasklist.system-monitor");
	if (!nexaris_panel_applet_get_locked_down(Nexaris_PANEL_APPLET(tasklist->applet)))
		g_menu_append (menu, _("_Preferences"), "tasklist.preferences");
	g_menu_append (menu, _("_Help"), "tasklist.help");
	g_menu_append (menu, _("_About"), "tasklist.about");

	nexaris_panel_applet_setup_menu (Nexaris_PANEL_APPLET (tasklist->applet), G_MENU_MODEL (menu));
	g_object_unref (menu);
	g_object_unref (actions);

	tasklist_update(tasklist);
	gtk_widget_set_visible (tasklist->tasklist, TRUE);
	gtk_widget_set_visible (tasklist->applet, TRUE);

	return TRUE;
}

static void call_system_monitor(GSimpleAction* action, GVariant* param, TasklistData* tasklist)
{
	gsize i;

	for (i = 0; i < G_N_ELEMENTS(system_monitors); i += 1)
	{
		char *programpath = g_find_program_in_path(system_monitors[i]);

		if (programpath != NULL)
		{
			g_free(programpath);

			nexaris_gdk_spawn_command_line_on_screen(gtk_widget_get_display(tasklist->applet),
				      system_monitors[i],
				      NULL);
			return;
		}
	}
}

static void display_help_dialog(GSimpleAction* action, GVariant* param, TasklistData* tasklist)
{
	wncklet_display_help(tasklist->applet, "nexaris-user-guide", "windowlist", WINDOW_LIST_ICON);
}

static void display_about_dialog(GSimpleAction* action, GVariant* param, TasklistData* tasklist)
{
	static const gchar* authors[] = {
		"Perberos <perberos@gmail.com>",
		"Steve Zesch <stevezesch2@gmail.com>",
		"Stefano Karapetsas <stefano@karapetsas.com>",
		"Alexander Larsson <alla@lysator.liu.se>",
		NULL
	};

	const char* documenters [] = {
		"Sun GNOME Documentation Team <gdocteam@sun.com>",
		NULL
	};

	GtkWidget *about = g_object_new (GTK_TYPE_ABOUT_DIALOG,
		"program-name", _("Window List"),
		"title", _("About Window List"),
		"authors", authors,
		"comments", _("The Window List shows a list of all windows in a set of buttons and lets you browse them."),
		"copyright", _("Copyright \xc2\xa9 2002 Red Hat, Inc.\n"
		               "Copyright \xc2\xa9 2011 Perberos\n"
		               "Copyright \xc2\xa9 2012-2021 Nexaris developers"),
		"documenters", documenters,
		"icon-name", WINDOW_LIST_ICON,
		"logo-icon-name", WINDOW_LIST_ICON,
		"translator-credits", _("translator-credits"),
		"version", VERSION,
		"website", PACKAGE_URL,
		NULL);

	g_signal_connect_swapped (about, "response",
	                          G_CALLBACK (gtk_window_destroy), about);
	gtk_window_present (GTK_WINDOW (about));
}

static void group_windows_toggled(GtkToggleButton* button, TasklistData* tasklist)
{
	if (gtk_toggle_button_get_active(button))
	{
		gchar *value;
		value = g_object_get_data (G_OBJECT (button), "group_value");
		g_settings_set_string (tasklist->settings, "group-windows", value);
	}
}

static void thumbnail_size_spin_changed(GtkSpinButton* button, TasklistData* tasklist)
{
	g_settings_set_int(tasklist->preview_settings, "thumbnail-window-size", gtk_spin_button_get_value_as_int(button));
}

static void move_minimized_toggled(GtkToggleButton* button, TasklistData* tasklist)
{
	g_settings_set_boolean(tasklist->settings, "move-unminimized-windows", gtk_toggle_button_get_active(button));
}

static void display_all_workspaces_toggled(GtkToggleButton* button, TasklistData* tasklist)
{
	g_settings_set_boolean(tasklist->settings, "display-all-workspaces", gtk_toggle_button_get_active(button));
}

#define WID(s) GTK_WIDGET(gtk_builder_get_object(builder, s))

static void setup_sensitivity(TasklistData* tasklist, GtkBuilder* builder, const char* wid1, const char* wid2, const char* wid3, const char* key)
{
	GtkWidget* w;

	if (g_settings_is_writable(tasklist->settings, key))
	{
		return;
	}

	w = WID(wid1);
	g_assert(w != NULL);
	gtk_widget_set_sensitive(w, FALSE);

	if (wid2 != NULL)
	{
		w = WID(wid2);
		g_assert(w != NULL);
		gtk_widget_set_sensitive(w, FALSE);
	}

	if (wid3 != NULL)
	{
		w = WID(wid3);
		g_assert(w != NULL);
		gtk_widget_set_sensitive(w, FALSE);
	}
}

#ifdef WNCKLET_HAVE_WAYLAND
static void setup_dialog_wayland(TasklistData* tasklist)
{
	/* the info label is not present in the current ui file; only show it
	 * when the builder actually created it (avoids a crash). */
	if (tasklist->wayland_info_label != NULL)
		gtk_widget_set_visible (tasklist->wayland_info_label, TRUE);

	gtk_widget_set_sensitive(tasklist->window_list_content_box, FALSE);
	gtk_widget_set_sensitive(tasklist->minimized_windows_box, FALSE);

	gtk_widget_set_sensitive(tasklist->window_thumbnail_box, FALSE);
}
#endif /* WNCKLET_HAVE_WAYLAND */

static void setup_dialog(GtkBuilder* builder, TasklistData* tasklist)
{
	GtkWidget* button;

	tasklist->wayland_info_label = WID("wayland_info_label");
	tasklist->show_current_radio = WID("show_current_radio");
	tasklist->show_all_radio = WID("show_all_radio");

	setup_sensitivity(tasklist, builder, "show_current_radio", "show_all_radio", NULL, "display-all-workspaces" /* key */);

	tasklist->never_group_radio = WID("never_group_radio");
	tasklist->auto_group_radio = WID("auto_group_radio");
	tasklist->always_group_radio = WID("always_group_radio");

	setup_sensitivity(tasklist, builder, "never_group_radio", "auto_group_radio", "always_group_radio", "group-windows" /* key */);

	tasklist->window_thumbnail_box = WID("window_thumbnail_box");
	tasklist->show_thumbnails_check = WID("show_thumbnails_check");
	tasklist->thumbnail_size_label = WID("thumbnail_size_label");
	tasklist->thumbnail_size_spin = WID("thumbnail_size_spin");

	g_settings_bind(tasklist->preview_settings, "show-window-thumbnails", tasklist->show_thumbnails_check, "active", G_SETTINGS_BIND_DEFAULT);
	if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(tasklist->show_thumbnails_check))) {
		gtk_widget_set_sensitive (tasklist->thumbnail_size_label, TRUE);
		gtk_widget_set_sensitive (tasklist->thumbnail_size_spin, TRUE);
	} else {
		gtk_widget_set_sensitive (tasklist->thumbnail_size_label, FALSE);
		gtk_widget_set_sensitive (tasklist->thumbnail_size_spin, FALSE);
	}
	g_object_bind_property(tasklist->show_thumbnails_check, "active", tasklist->thumbnail_size_label, "sensitive", G_BINDING_DEFAULT);
	g_object_bind_property(tasklist->show_thumbnails_check, "active", tasklist->thumbnail_size_spin, "sensitive", G_BINDING_DEFAULT);

	tasklist->move_minimized_radio = WID("move_minimized_radio");
	tasklist->change_workspace_radio = WID("change_workspace_radio");
	tasklist->mouse_scroll_check = WID("mouse_scroll_check");
	tasklist->middle_click_close_check = WID("middle_click_close_check");
	tasklist->minimized_windows_box = WID("minimized_windows_box");
	tasklist->window_grouping_box = WID("window_grouping_box");
	tasklist->window_list_content_box = WID("window_list_content_box");

	setup_sensitivity(tasklist, builder, "move_minimized_radio", "change_workspace_radio", NULL, "move-unminimized-windows" /* key */);

	/* Window grouping: */
	button = get_grouping_button(tasklist, tasklist->grouping);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), TRUE);
	g_object_set_data(G_OBJECT(tasklist->never_group_radio), "group_value", "never");
	g_object_set_data(G_OBJECT(tasklist->auto_group_radio), "group_value", "auto");
	g_object_set_data(G_OBJECT(tasklist->always_group_radio), "group_value", "always");

	g_signal_connect (tasklist->never_group_radio, "toggled",
	                  (GCallback) group_windows_toggled,
	                  tasklist);
	g_signal_connect (tasklist->auto_group_radio, "toggled",
	                  (GCallback) group_windows_toggled,
	                  tasklist);
	g_signal_connect (tasklist->always_group_radio, "toggled",
	                  (GCallback) group_windows_toggled,
	                  tasklist);

	/* Mouse Scroll: */
	g_settings_bind (tasklist->settings,
                    "scroll-enabled",
                     tasklist->mouse_scroll_check,
                    "active",
                     G_SETTINGS_BIND_DEFAULT);

	/* Middle mouse click to close window: */
	g_settings_bind (tasklist->settings,
                    "middle-click-close",
                     tasklist->middle_click_close_check,
                    "active",
                     G_SETTINGS_BIND_DEFAULT);

	/* change thumbnail size: */
	tasklist_update_thumbnail_size_spin(tasklist);
	g_signal_connect (tasklist->thumbnail_size_spin, "value-changed",
	                  (GCallback) thumbnail_size_spin_changed,
	                  tasklist);

	/* move window when unminimizing: */
	tasklist_update_unminimization_radio(tasklist);
	g_signal_connect (tasklist->move_minimized_radio, "toggled",
	                  (GCallback) move_minimized_toggled,
	                  tasklist);

	/* Tasklist content: */
	tasklist_properties_update_content_radio (tasklist);
	g_signal_connect (tasklist->show_all_radio, "toggled",
	                  (GCallback) display_all_workspaces_toggled,
	                  tasklist);

	g_signal_connect_swapped (WID ("done_button"), "clicked",
	                          (GCallback) gtk_window_destroy,
	                          GTK_WINDOW (tasklist->properties_dialog));
	g_signal_connect_swapped (WID ("help_button"), "clicked",
	                          (GCallback) display_properties_help,
	                          tasklist);

#ifdef WNCKLET_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY(gdk_display_get_default())) {
		setup_dialog_wayland(tasklist);
	}
#endif /* WNCKLET_HAVE_WAYLAND */
}

static void display_properties_dialog(GSimpleAction* action, GVariant* param, TasklistData* tasklist)
{
	if (tasklist->properties_dialog == NULL)
	{
		GtkBuilder* builder;

		builder = gtk_builder_new();
		gtk_builder_set_translation_domain(builder, GETTEXT_PACKAGE);
		gtk_builder_add_from_resource (builder, WNCKLET_RESOURCE_PATH "window-list.ui", NULL);

		tasklist->properties_dialog = WID("tasklist_properties_dialog");

		g_object_add_weak_pointer(G_OBJECT(tasklist->properties_dialog), (void**) &tasklist->properties_dialog);

		setup_dialog(builder, tasklist);

		g_object_unref(builder);
	}

	gtk_window_set_icon_name(GTK_WINDOW(tasklist->properties_dialog), WINDOW_LIST_ICON);

	gtk_window_set_resizable(GTK_WINDOW(tasklist->properties_dialog), FALSE);
	gtk_window_set_display(GTK_WINDOW(tasklist->properties_dialog), gtk_widget_get_display(tasklist->applet));
	gtk_window_present(GTK_WINDOW(tasklist->properties_dialog));
}

static void destroy_tasklist(GtkWidget* widget, TasklistData* tasklist)
{
	g_signal_handlers_disconnect_by_data (G_OBJECT (tasklist->applet), tasklist);

	g_signal_handlers_disconnect_by_data (G_OBJECT (tasklist->tasklist), tasklist);
	g_signal_handlers_disconnect_by_data (tasklist->preview_settings, tasklist);
	g_object_unref(tasklist->preview_settings);

	g_signal_handlers_disconnect_by_data (tasklist->settings, tasklist);

	g_object_unref(tasklist->settings);

	if (tasklist->properties_dialog)
		gtk_window_destroy(GTK_WINDOW(tasklist->properties_dialog));

	if (tasklist->preview)
		gtk_window_destroy(GTK_WINDOW(tasklist->preview));

#ifdef HAVE_X11
	g_clear_object(&tasklist->wnck_handle);
#endif

	g_free(tasklist);
}
