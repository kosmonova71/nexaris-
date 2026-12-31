/* Wayland backend for the Window Selector applet */

/*
 * Copyright (C) 2026 Nexaris Desktop Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 */

#include <config.h>

#ifndef WNCKLET_HAVE_WAYLAND
#error file should only be compiled when wayland support is enabled
#endif

#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_WAYLAND
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#endif
#include <nexaris-panel-compat.h>
#include <nexaris-panel-applet.h>
#include <gdk/wayland/gdkwayland.h>
#include <glib/gi18n.h>
#include <libxfce4windowing/libxfce4windowing.h>

#include "wayland-window-menu.h"

#ifndef NEXARIS_PANEL_APPLET
#define NEXARIS_PANEL_APPLET(obj) \
    (G_TYPE_CHECK_INSTANCE_CAST ((obj), nexaris_panel_applet_get_type (), NexarisPanelApplet))
#define NEXARIS_IS_PANEL_APPLET(obj) \
    (G_TYPE_CHECK_INSTANCE_TYPE ((obj), nexaris_panel_applet_get_type ()))
#endif

#ifdef GDK_WINDOWING_WAYLAND
#define PANEL_POPUP_LAYER_WINDOW_KEY "panel-popup-layer-window"
#define WAYLAND_WINDOW_MENU_LAYER_TIMER "wayland-window-menu-layer-timer"

static gboolean
wayland_window_menu_restore_layer_timeout (gpointer user_data)
{
	GtkWidget *popover = GTK_WIDGET (user_data);
	GtkWindow *window = g_object_get_data (G_OBJECT (popover), PANEL_POPUP_LAYER_WINDOW_KEY);
	if (window)
		gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_TOP);
	g_object_set_data (G_OBJECT (popover), WAYLAND_WINDOW_MENU_LAYER_TIMER, NULL);
	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_WINDOW_KEY, NULL);
	return G_SOURCE_REMOVE;
}

static void
wayland_window_menu_restore_layer (GtkWidget *popover, gpointer user_data)
{
	GtkWindow *window = (GtkWindow *) user_data;
	if (window)
		gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_TOP);

	guint *timer_id = g_object_get_data (G_OBJECT (popover), WAYLAND_WINDOW_MENU_LAYER_TIMER);
	if (timer_id) {
		g_source_remove (*timer_id);
		g_free (timer_id);
	}
	g_object_set_data (G_OBJECT (popover), WAYLAND_WINDOW_MENU_LAYER_TIMER, NULL);
	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_WINDOW_KEY, NULL);
}

static void
wayland_window_menu_promote_layer (GtkWidget *popover, GtkWidget *button)
{
	GtkRoot *root = gtk_widget_get_root (button);
	GtkWindow *window = (GtkWindow *) root;
	if (!window)
		return;

	gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_OVERLAY);

	guint *timer_id = g_object_get_data (G_OBJECT (popover), WAYLAND_WINDOW_MENU_LAYER_TIMER);
	if (timer_id) {
		g_source_remove (*timer_id);
		g_free (timer_id);
	}

	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_WINDOW_KEY, window);
	g_signal_connect (popover, "closed", G_CALLBACK (wayland_window_menu_restore_layer), window);

	timer_id = g_new0 (guint, 1);
	*timer_id = g_timeout_add_seconds (30, wayland_window_menu_restore_layer_timeout, popover);
	g_object_set_data (G_OBJECT (popover), WAYLAND_WINDOW_MENU_LAYER_TIMER, timer_id);
}
#endif /* GDK_WINDOWING_WAYLAND */

#define SELECTOR_MAX_WIDTH 50

/* a window in the drag-and-drop payload is identified in-process by the
 * XfwWindow pointer, matching the tasklist backend (see wayland-backend.c) */

static const char *window_drag_mime = "application/x-wnck-window-id";

static void
box_append (GtkBox *box, GtkWidget *child)
{
	gtk_box_append (box, child);
}

static void
button_set_child (GtkButton *button, GtkWidget *child)
{
	gtk_button_set_child (button, child);
}

typedef struct {
	GtkWidget *button;	/* menu button showing the active window icon */
	GtkWidget *popover;
	GtkWidget *list;	/* GtkBox holding the window rows */
	GtkWidget *image;
	GtkWidget *no_windows_item;
	GHashTable *window_hash;
	XfwScreen *screen;
	XfwWorkspaceManager *workspace_manager;
} WaylandWindowMenu;

static void rebuild_menu (WaylandWindowMenu *data);
static gboolean scroll_switch_window (WaylandWindowMenu *data,
                                      GdkScrollDirection direction,
                                      guint32 time);

/* ---- Helpers ---- */

static XfwWorkspace *
get_active_workspace (WaylandWindowMenu *data)
{
	GList *workspaces, *l;

	if (!data->workspace_manager)
		return NULL;

	workspaces = xfw_workspace_manager_list_workspaces (data->workspace_manager);
	for (l = workspaces; l != NULL; l = l->next)
	{
		XfwWorkspace *ws = l->data;
		XfwWorkspaceState state = xfw_workspace_get_state (ws);
		if (state & XFW_WORKSPACE_STATE_ACTIVE)
			return ws;
	}

	return NULL;
}

static void
update_root_icon (WaylandWindowMenu *data)
{
	XfwWindow *window;
	GIcon *icon = NULL;

	window = xfw_screen_get_active_window (data->screen);
	if (window)
	{
		XfwApplication *app = xfw_window_get_application (window);
		if (app)
			icon = xfw_application_get_gicon (app);
		if (icon == NULL)
			icon = xfw_window_get_gicon (window);
	}

	if (icon != NULL)
	{
		gtk_image_set_from_gicon (GTK_IMAGE (data->image), icon);
		gtk_image_set_pixel_size (GTK_IMAGE (data->image), 24);
	}
	else
	{
		gtk_image_set_from_icon_name (GTK_IMAGE (data->image),
		                            "nexaris-panel-window-menu");
		gtk_image_set_pixel_size (GTK_IMAGE (data->image), 24);
	}
}

/* ---- Per-window signal handlers ---- */

static void
on_window_item_clicked (GtkButton *button, XfwWindow *window)
{
	xfw_window_activate (window, NULL, 0, NULL);
}

static void
on_drag_begin (GtkDragSource    *source,
               gpointer start_point,
               XfwWindow        *window)
{
	GdkDrag *drag;
	GdkPixbuf *icon;
	GdkTexture *texture;

	drag = gtk_drag_source_get_drag (source);
	if (drag == NULL)
		return;

	icon = xfw_window_get_icon (window, 16, 1);
	if (icon != NULL)
	{
		texture = panel_gdk_texture_new_for_pixbuf (icon);
		gtk_drag_source_set_icon (source, GDK_PAINTABLE (texture),
		                          gdk_pixbuf_get_width (icon) / 2,
		                          gdk_pixbuf_get_height (icon) / 2);
		g_object_unref (texture);
	}
}

static void
set_icon_dimmed (GtkWidget *image, gboolean dimmed)
{
	if (dimmed)
		gtk_widget_add_css_class (image, "wnck-selector-dimmed");
	else
		gtk_widget_remove_css_class (image, "wnck-selector-dimmed");
}

static void
on_window_name_changed (XfwWindow *window, GtkWidget *item)
{
	GtkWidget *label = g_object_get_data (G_OBJECT (item), "label-widget");
	const char *name;

	if (label == NULL)
		return;

	name = xfw_window_get_name (window);
	if (name == NULL)
		name = "";
	gtk_label_set_label (GTK_LABEL (label), name);
}

static void
on_window_icon_changed (XfwWindow *window, GtkWidget *item)
{
	GtkWidget *image = g_object_get_data (G_OBJECT (item), "icon-widget");
	GIcon *icon = NULL;
	XfwApplication *app;

	if (image == NULL)
		return;

	app = xfw_window_get_application (window);
	if (app != NULL)
		icon = xfw_application_get_gicon (app);
	if (icon == NULL)
		icon = xfw_window_get_gicon (window);

	if (icon != NULL)
	{
		gtk_image_set_from_gicon (GTK_IMAGE (image), icon);
		gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
	}
	else
	{
		gtk_image_set_from_icon_name (GTK_IMAGE (image), "unknown");
		gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
	}
}

static void
on_window_state_changed (XfwWindow *window, XfwWindowState changed_mask,
                         XfwWindowState new_state, GtkWidget *item)
{
	if (changed_mask & XFW_WINDOW_STATE_SKIP_TASKLIST)
	{
		if (xfw_window_is_skip_tasklist (window))
			gtk_widget_set_visible (item, FALSE);
		else
			gtk_widget_set_visible (item, TRUE);
	}

	if (changed_mask & XFW_WINDOW_STATE_URGENT)
	{
		GtkWidget *label = g_object_get_data (G_OBJECT (item),
		                                     "label-widget");
		if (label == NULL)
			return;

		if (xfw_window_is_urgent (window))
		{
			PangoAttrList *attrs = pango_attr_list_new ();
			pango_attr_list_insert (attrs,
			                        pango_attr_weight_new (PANGO_WEIGHT_BOLD));
			gtk_label_set_attributes (GTK_LABEL (label), attrs);
			pango_attr_list_unref (attrs);
		}
		else
		{
			gtk_label_set_attributes (GTK_LABEL (label), NULL);
		}
	}

	if (changed_mask & XFW_WINDOW_STATE_MINIMIZED)
	{
		GtkWidget *image = g_object_get_data (G_OBJECT (item),
		                                      "icon-widget");
		if (image != NULL)
			set_icon_dimmed (image,
			                 (new_state & XFW_WINDOW_STATE_MINIMIZED) != 0);
	}
}

/* ---- Window row creation ---- */

static GtkWidget *
create_window_item (WaylandWindowMenu *data, XfwWindow *window)
{
	GtkWidget *item, *box, *image, *label;
	const char *name;
	GIcon *icon = NULL;
	XfwApplication *app;
	XfwWindowState state;
	PangoAttrList *attrs;

	name = xfw_window_get_name (window);
	if (name == NULL)
		name = "";

	/* Keep the window alive while it is tracked by the menu */
	g_object_ref (window);

	item = gtk_button_new ();
	gtk_widget_set_name (item, "wnck-selector-item");
	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);

	/* icon */
	image = gtk_image_new ();
	app = xfw_window_get_application (window);
	if (app != NULL)
		icon = xfw_application_get_gicon (app);
	if (icon == NULL)
		icon = xfw_window_get_gicon (window);

	if (icon != NULL)
	{
		gtk_image_set_from_gicon (GTK_IMAGE (image), icon);
		gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
	}
	else
	{
		gtk_image_set_from_icon_name (GTK_IMAGE (image), "unknown");
		gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
	}

	/* label */
	label = gtk_label_new (name);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars (GTK_LABEL (label), SELECTOR_MAX_WIDTH);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);

	/* bold for urgent windows */
	state = xfw_window_get_state (window);
	if (state & XFW_WINDOW_STATE_URGENT)
	{
		attrs = pango_attr_list_new ();
		pango_attr_list_insert (attrs,
		                        pango_attr_weight_new (PANGO_WEIGHT_BOLD));
		gtk_label_set_attributes (GTK_LABEL (label), attrs);
		pango_attr_list_unref (attrs);
	}

	/* dimmed for minimized windows */
	if (state & XFW_WINDOW_STATE_MINIMIZED)
		set_icon_dimmed (image, TRUE);

	box_append (GTK_BOX (box), image);
	box_append (GTK_BOX (box), label);
	button_set_child (GTK_BUTTON (item), box);

	g_object_set_data (G_OBJECT (item), "icon-widget", image);
	g_object_set_data (G_OBJECT (item), "label-widget", label);

	g_signal_connect (item, "clicked",
	                  G_CALLBACK (on_window_item_clicked), window);

	g_signal_connect (window, "name-changed",
	                  G_CALLBACK (on_window_name_changed), item);
	g_signal_connect (window, "icon-changed",
	                  G_CALLBACK (on_window_icon_changed), item);
	g_signal_connect (window, "state-changed",
	                  G_CALLBACK (on_window_state_changed), item);

	/* drag the item to move the window (matches WnckSelector) */
	{
		GtkDragSource *source = gtk_drag_source_new ();
		GdkContentProvider *provider;
		GBytes *bytes;
		gpointer wid = window;

		bytes = g_bytes_new (&wid, sizeof (wid));
		provider = gdk_content_provider_new_for_bytes (window_drag_mime,
		                                             bytes);
		g_bytes_unref (bytes);
		gtk_drag_source_set_actions (source, GDK_ACTION_MOVE);
		gtk_drag_source_set_content (source, provider);
		g_object_unref (provider);
		g_signal_connect (source, "drag-begin",
		                  G_CALLBACK (on_drag_begin), window);
		gtk_widget_add_controller (item,
		                           GTK_EVENT_CONTROLLER (source));
	}

	g_hash_table_insert (data->window_hash, window, item);

	return item;
}

static void
append_window_item (WaylandWindowMenu *data, XfwWindow *window)
{
	GtkWidget *item = create_window_item (data, window);
	box_append (GTK_BOX (data->list), item);
}

static void
add_workspace_label (WaylandWindowMenu *data, XfwWorkspace *ws)
{
	GtkWidget *box, *label;
	const char *ws_name;
	char *markup;

	ws_name = xfw_workspace_get_name (ws);
	if (ws_name == NULL || ws_name[0] == '\0')
		ws_name = xfw_workspace_get_id (ws);

	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	label = gtk_label_new ("");

	markup = g_markup_printf_escaped ("<span size=\"small\" style=\"italic\">%s</span>",
	                                  ws_name);
	gtk_label_set_markup (GTK_LABEL (label), markup);
	gtk_label_set_xalign (GTK_LABEL (label), 1.0);
	g_free (markup);

	box_append (GTK_BOX (box), label);
	box_append (GTK_BOX (data->list), box);
}

/* ---- Disconnect / rebuild ---- */

static void
clear_list_children (GtkWidget *list)
{
	GtkWidget *child = gtk_widget_get_first_child (list);

	while (child != NULL)
	{
		GtkWidget *next = gtk_widget_get_next_sibling (child);
		gtk_widget_unparent (child);
		child = next;
	}
}

static void
disconnect_window_signals (WaylandWindowMenu *data)
{
	GHashTableIter iter;
	gpointer key, value;

	g_hash_table_iter_init (&iter, data->window_hash);
	while (g_hash_table_iter_next (&iter, &key, &value))
		g_signal_handlers_disconnect_by_data (key, value);

	g_hash_table_remove_all (data->window_hash);
}

static void
rebuild_menu (WaylandWindowMenu *data)
{
	GList *wins, *workspaces, *l;
	XfwWorkspace *active_ws;
	gboolean added_separator;

	/* 1. Disconnect per-window signals from previous menu items */
	disconnect_window_signals (data);

	/* 2. Remove all existing children from the list */
	clear_list_children (data->list);

	data->no_windows_item = NULL;

	wins = xfw_screen_get_windows_stacked (data->screen);
	active_ws = get_active_workspace (data);

	if (data->workspace_manager == NULL)
	{
		/* No workspace support: flat list of all windows */
		for (l = wins; l != NULL; l = l->next)
		{
			XfwWindow *w = l->data;
			if (xfw_window_is_skip_tasklist (w))
				continue;
			append_window_item (data, w);
		}
	}
	else
	{
		/* Add pinned + current workspace windows first */
		for (l = wins; l != NULL; l = l->next)
		{
			XfwWindow *w = l->data;
			XfwWorkspace *ws;

			if (xfw_window_is_skip_tasklist (w))
				continue;

			ws = xfw_window_get_workspace (w);
			/* Windows whose workspace is not known yet report NULL; keep
			 * them in the current-workspace group so they aren't dropped */
			if (xfw_window_is_pinned (w) ||
			    ws == NULL ||
			    ws == active_ws)
			{
				append_window_item (data, w);
			}
		}

		/* Add other workspace sections */
		added_separator = FALSE;

		workspaces = xfw_workspace_manager_list_workspaces (
			data->workspace_manager);

		for (GList *wl = workspaces; wl != NULL; wl = wl->next)
		{
			XfwWorkspace *ws = wl->data;
			XfwWorkspaceState ws_state;
			gboolean has_windows;
			GList *wwl;

			if (ws == active_ws)
				continue;

			ws_state = xfw_workspace_get_state (ws);
			if (ws_state & XFW_WORKSPACE_STATE_HIDDEN)
				continue;

			/* Check if this workspace has any windows */
			has_windows = FALSE;
			for (wwl = wins; wwl != NULL; wwl = wwl->next)
			{
				XfwWindow *w = wwl->data;
				if (xfw_window_is_skip_tasklist (w))
					continue;
				if (xfw_window_get_workspace (w) == ws)
				{
					has_windows = TRUE;
					break;
				}
			}

			if (!has_windows)
				continue;

			if (!added_separator)
			{
				GtkWidget *sep = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
				box_append (GTK_BOX (data->list), sep);
				added_separator = TRUE;
			}

			add_workspace_label (data, ws);

			for (wwl = wins; wwl != NULL; wwl = wwl->next)
			{
				XfwWindow *w = wwl->data;
				if (xfw_window_is_skip_tasklist (w))
					continue;
				if (xfw_window_get_workspace (w) == ws)
					append_window_item (data, w);
			}
		}
	}

	/* "No Windows Open" item */
	{
		GtkWidget *item;

		item = gtk_button_new_with_label (_ ("No Windows Open"));
		gtk_widget_set_sensitive (item, FALSE);
		box_append (GTK_BOX (data->list), item);
		data->no_windows_item = item;

		if (g_hash_table_size (data->window_hash) > 0)
			gtk_widget_set_visible (item, FALSE);
		else
			gtk_widget_set_visible (item, TRUE);
	}
}

/* ---- Screen signal handlers (live updates while menu is visible) ---- */

static void
on_window_opened (XfwScreen *screen, XfwWindow *window,
                  WaylandWindowMenu *data)
{
	/* refresh the button icon for the initially-enumerated windows too */
	update_root_icon (data);

	if (!gtk_widget_get_mapped (data->popover))
		return;

	if (g_hash_table_contains (data->window_hash, window))
		return;

	if (xfw_window_is_skip_tasklist (window))
		return;

	append_window_item (data, window);

	if (data->no_windows_item != NULL)
		gtk_widget_set_visible (data->no_windows_item, FALSE);
}

static void
on_window_closed (XfwScreen *screen, XfwWindow *window,
                  WaylandWindowMenu *data)
{
	GtkWidget *item;

	if (!gtk_widget_get_mapped (data->popover))
		return;

	item = g_hash_table_lookup (data->window_hash, window);
	if (item == NULL)
		return;

	g_signal_handlers_disconnect_by_data (window, item);
	g_hash_table_remove (data->window_hash, window);
	gtk_widget_unparent (item);

	if (g_hash_table_size (data->window_hash) == 0 &&
	    data->no_windows_item != NULL)
	{
		gtk_widget_set_visible (data->no_windows_item, TRUE);
	}
}

static void
on_active_window_changed (XfwScreen *screen, XfwWindow *previous_window,
                          WaylandWindowMenu *data)
{
	update_root_icon (data);
}

/* ---- Workspace manager signal handlers ---- */

static void
on_workspace_created (XfwWorkspaceManager *manager, XfwWorkspace *workspace,
                      WaylandWindowMenu *data)
{
	/* Defer to next rebuild; the menu groups by workspace. */
}

static void
on_workspace_destroyed (XfwWorkspaceManager *manager, XfwWorkspace *workspace,
                        WaylandWindowMenu *data)
{
	/* Defer to next rebuild. */
}

/* ---- Scroll: switch windows while the popup is open ---- */

static gboolean
on_scroll (GtkEventControllerScroll *controller,
           gdouble                    dx,
           gdouble                    dy,
           WaylandWindowMenu         *data)
{
	gint direction = dy < 0 ? GDK_SCROLL_UP : GDK_SCROLL_DOWN;
	guint time = gtk_event_controller_get_current_event_time (
		GTK_EVENT_CONTROLLER (controller));

	return scroll_switch_window (data, direction, time);
}

static gboolean
scroll_switch_window (WaylandWindowMenu *data, GdkScrollDirection direction,
                      guint32 time)
{
	XfwWorkspace *active_ws;
	GList *windows, *l;
	XfwWindow *prev;
	gboolean found_active;

	active_ws = get_active_workspace (data);
	windows = xfw_screen_get_windows_stacked (data->screen);

	prev = NULL;
	found_active = FALSE;

	for (l = windows; l != NULL; l = l->next)
	{
		XfwWindow *w = l->data;

		if (xfw_window_is_skip_tasklist (w))
			continue;

		if (active_ws != NULL && !xfw_window_is_pinned (w) &&
		    !xfw_window_is_on_workspace (w, active_ws))
		{
			continue;
		}

		if (xfw_window_is_active (w))
		{
			if (direction == GDK_SCROLL_UP && prev != NULL)
			{
				xfw_window_activate (prev, NULL, time, NULL);
				return TRUE;
			}
			if (direction == GDK_SCROLL_DOWN)
				found_active = TRUE;
			continue;
		}

		if (found_active)
		{
			xfw_window_activate (w, NULL, time, NULL);
			return TRUE;
		}

		prev = w;
	}

	/* Wrapping: if scrolling up at the beginning, activate last window */
	if (direction == GDK_SCROLL_UP && prev != NULL)
	{
		xfw_window_activate (prev, NULL, time, NULL);
		return TRUE;
	}

	return TRUE;
}

/* ---- Popover show handler ---- */

static void
on_popover_map (GtkWidget *popover, WaylandWindowMenu *data)
{
	rebuild_menu (data);
}

static void
on_button_clicked (GtkButton *button, WaylandWindowMenu *data)
{
#ifdef GDK_WINDOWING_WAYLAND
	wayland_window_menu_promote_layer ((GtkWidget *) data->popover, (GtkWidget *) button);
#endif
	gtk_popover_popup (GTK_POPOVER (data->popover));
}

/* ---- Cleanup ---- */

static void
wayland_window_menu_free (WaylandWindowMenu *data)
{
	if (data->window_hash != NULL)
	{
		disconnect_window_signals (data);
		g_hash_table_destroy (data->window_hash);
		data->window_hash = NULL;
	}

	if (data->workspace_manager != NULL)
	{
		/* borrowed from the screen: only disconnect, do not unref */
		g_signal_handlers_disconnect_by_data (data->workspace_manager,
		                                      data);
		data->workspace_manager = NULL;
	}

	if (data->screen != NULL)
	{
		g_signal_handlers_disconnect_by_data (data->screen, data);
		g_object_unref (data->screen);
		data->screen = NULL;
	}

	g_free (data);
}

/* ---- Public API ---- */

GtkWidget *
wayland_window_menu_new (void)
{
	WaylandWindowMenu *data;
	XfwScreen *screen;
	GdkDisplay *display;
	GtkCssProvider *provider;
	GtkWidget *scrolled;

	display = gdk_display_get_default ();
	if (display == NULL || !GDK_IS_WAYLAND_DISPLAY (display))
		return gtk_label_new (_ ("[Window menu not supported on this platform]"));

	xfw_set_client_type (XFW_CLIENT_TYPE_PAGER);

	screen = xfw_screen_get_default ();
	if (screen == NULL)
		return gtk_label_new (_ ("[Shell does not support "
		                         "WLR Foreign Toplevel Control]"));

	data = g_new0 (WaylandWindowMenu, 1);
	/* xfw_screen_get_default() returns a referenced screen */
	data->screen = screen;
	data->window_hash = g_hash_table_new_full (g_direct_hash,
	                                           g_direct_equal,
	                                           g_object_unref,
	                                           NULL);

	/* borrowed from the screen, which we keep alive */
	data->workspace_manager = xfw_screen_get_workspace_manager (screen);

	/* The selector is a button showing the active window's icon; clicking
	 * it pops up the window list (matches the WnckSelector menubar UX).
	 * The returned widget is a box holding the button and (GTK3 only)
	 * the popover, which must be a child of a container there. */
	data->button = gtk_button_new ();
	gtk_widget_set_name (data->button, "wnck-selector-button");
	gtk_widget_set_tooltip_text (data->button, _ ("Window Selector"));

	data->image = gtk_image_new ();
	button_set_child (GTK_BUTTON (data->button), data->image);

	data->popover = gtk_popover_new ();
	gtk_popover_set_has_arrow (GTK_POPOVER (data->popover), FALSE);
	gtk_widget_set_name (data->popover, "wnck-selector-popup");

	scrolled = gtk_scrolled_window_new ();
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
	                                GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_size_request (scrolled, 250, 300);

	data->list = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled), data->list);
	gtk_popover_set_child (GTK_POPOVER (data->popover), scrolled);

	/* dimmed-window icon style is needed inside the popup, which is a
	 * separate surface, so use a display-wide provider */
	provider = gtk_css_provider_new ();
	gtk_css_provider_load_from_string (provider,
	                                   ".wnck-selector-dimmed {\n"
	                                   "  opacity: 0.5;\n"
	                                   "}");
	gtk_style_context_add_provider_for_display (
		gtk_widget_get_display (data->button),
		GTK_STYLE_PROVIDER (provider),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref (provider);

	g_object_set_data_full (G_OBJECT (data->button),
	                        "wayland_window_menu_data",
	                        data,
	                        (GDestroyNotify) wayland_window_menu_free);

	g_signal_connect (data->popover, "map",
	                  G_CALLBACK (on_popover_map), data);
	g_signal_connect (data->button, "clicked",
	                  G_CALLBACK (on_button_clicked), data);

	/* Screen signals for live updates while popup is visible */
	g_signal_connect (data->screen, "window-opened",
	                  G_CALLBACK (on_window_opened), data);
	g_signal_connect (data->screen, "window-closed",
	                  G_CALLBACK (on_window_closed), data);
	g_signal_connect (data->screen, "active-window-changed",
	                  G_CALLBACK (on_active_window_changed), data);

	/* Workspace manager signals */
	if (data->workspace_manager != NULL)
	{
		g_signal_connect (data->workspace_manager,
		                  "workspace-created",
		                  G_CALLBACK (on_workspace_created), data);
		g_signal_connect (data->workspace_manager,
		                  "workspace-destroyed",
		                  G_CALLBACK (on_workspace_destroyed), data);
	}

	/* Scroll-to-switch-windows while the popup is open */
	{
		GtkEventController *scroll = gtk_event_controller_scroll_new (
			GTK_EVENT_CONTROLLER_SCROLL_VERTICAL |
			GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL);
		g_signal_connect (scroll, "scroll",
		                  G_CALLBACK (on_scroll), data);
		gtk_widget_add_controller (data->popover,
		                           GTK_EVENT_CONTROLLER (scroll));
	}

	/* Set initial root icon to active window */
	update_root_icon (data);

	{
		GtkWidget *container = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
		GtkWidget *widget = data->button;
		GtkWidget *parent = widget;
		NexarisPanelAppletOrient orient = Nexaris_PANEL_APPLET_ORIENT_UP;

		/* Honor panel orientation so the window menu pops away from the
		 * panel edge instead of being hidden under it. */
		while (parent != NULL && !NEXARIS_IS_PANEL_APPLET (parent))
			parent = gtk_widget_get_parent (parent);

		if (parent != NULL)
			orient = nexaris_panel_applet_get_orient (NEXARIS_PANEL_APPLET (parent));

		switch (orient) {
		case Nexaris_PANEL_APPLET_ORIENT_UP:
			gtk_popover_set_position (GTK_POPOVER (data->popover), GTK_POS_TOP);
			break;
		case Nexaris_PANEL_APPLET_ORIENT_DOWN:
			gtk_popover_set_position (GTK_POPOVER (data->popover), GTK_POS_BOTTOM);
			break;
		case Nexaris_PANEL_APPLET_ORIENT_LEFT:
			gtk_popover_set_position (GTK_POPOVER (data->popover), GTK_POS_LEFT);
			break;
		case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
		default:
			gtk_popover_set_position (GTK_POPOVER (data->popover), GTK_POS_RIGHT);
			break;
		}

		box_append (GTK_BOX (container), data->button);
		gtk_widget_set_parent (data->popover, data->button);
		gtk_widget_set_visible (container, TRUE);
		return container;
	}
}
