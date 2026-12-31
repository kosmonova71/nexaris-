/*
 * nexaris-panel-applet.c: panel applet writing library.
 *
 * Copyright (c) 2010 Carlos Garcia Campos <carlosgc@gnome.org>
 * Copyright (C) 2001 Sun Microsystems, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Authors:
 *     Mark McLoughlin <mark@skynet.ie>
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <unistd.h>
#include <stdlib.h>
#include <string.h>

#include <glib/gi18n-lib.h>
#include <cairo.h>
#include <gdk/gdk.h>
#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_WAYLAND
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#endif

#ifdef HAVE_X11
#include <cairo-xlib.h>
#include <gdk/x11/gdkx.h>
#include <X11/Xatom.h>
#endif
#ifndef HAVE_X11
#include <gdk/wayland/gdkwayland.h>
#endif

#include "nexaris-panel-applet.h"
#include "nexaris-panel-compat.h"
#include "panel-applet-private.h"
#include "nexaris-panel-applet-factory.h"
#include "nexaris-panel-applet-marshal.h"
#include "nexaris-panel-applet-enums.h"

typedef struct {
	GtkWidget         *plug;
	GDBusConnection   *connection;

	gboolean           out_of_process;

	char              *id;
	GClosure          *closure;
	char              *object_path;
	guint              object_id;
	char              *prefs_path;

	GMenuModel        *menu_model;
	GActionGroup      *panel_action_group;

	NexarisPanelAppletFlags   flags;
	NexarisPanelAppletOrient  orient;
	guint              size;
	char              *background;

	int                previous_width;
	int                previous_height;

	int               *size_hints;
	int                size_hints_len;

	gboolean           moving_focus_out;

	gboolean           locked;
	gboolean           locked_down;
} NexarisPanelAppletPrivate;

enum {
	CHANGE_ORIENT,
	CHANGE_SIZE,
	CHANGE_BACKGROUND,
	MOVE_FOCUS_OUT_OF_APPLET,
	ACTIVATE,
	LAST_SIGNAL
};

static guint nexaris_panel_applet_signals[LAST_SIGNAL] = { 0 };

enum {
	PROP_0,
	PROP_OUT_OF_PROCESS,
	PROP_ID,
	PROP_CLOSURE,
	PROP_CONNECTION,
	PROP_PREFS_PATH,
	PROP_ORIENT,
	PROP_SIZE,
	PROP_BACKGROUND,
	PROP_FLAGS,
	PROP_SIZE_HINTS,
	PROP_LOCKED,
	PROP_LOCKED_DOWN
};

static void       nexaris_panel_applet_handle_background   (NexarisPanelApplet       *applet);
static GMenuModel *nexaris_panel_applet_build_menu_model   (NexarisPanelApplet       *applet);
static void       nexaris_panel_applet_menu_cmd_remove     (NexarisPanelApplet   *applet);
static void       nexaris_panel_applet_menu_cmd_move       (NexarisPanelApplet   *applet);
static void       nexaris_panel_applet_menu_cmd_lock       (GSimpleAction    *action,
						    GVariant        *parameter,
						    gpointer          user_data);
static void       nexaris_panel_applet_register_object     (NexarisPanelApplet       *applet);
void	_nexaris_panel_applet_apply_css	(GtkWidget* widget, NexarisPanelAppletBackgroundType type);


G_DEFINE_TYPE_WITH_PRIVATE (NexarisPanelApplet, nexaris_panel_applet, GTK_TYPE_BOX)

#define Nexaris_PANEL_APPLET_INTERFACE   "org.nexaris.panel.applet.Applet"
#define Nexaris_PANEL_APPLET_OBJECT_PATH "/org/nexaris/panel/applet/%s/%d"

char *
nexaris_panel_applet_get_preferences_path (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;

	g_return_val_if_fail (Nexaris_PANEL_IS_APPLET (applet), NULL);

	priv = nexaris_panel_applet_get_instance_private (applet);
	if (!priv->prefs_path)
		return NULL;

	return g_strdup (priv->prefs_path);
}

static void
nexaris_panel_applet_set_preferences_path (NexarisPanelApplet *applet,
				  const char  *prefs_path)
{
	NexarisPanelAppletPrivate *priv;

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (priv->prefs_path == prefs_path)
		return;

	if (g_strcmp0 (priv->prefs_path, prefs_path) == 0)
		return;

	if (prefs_path)
		priv->prefs_path = g_strdup (prefs_path);

	g_object_notify (G_OBJECT (applet), "prefs-path");
}

NexarisPanelAppletFlags
nexaris_panel_applet_get_flags (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;

	g_return_val_if_fail (Nexaris_PANEL_IS_APPLET (applet), Nexaris_PANEL_APPLET_FLAGS_NONE);

	priv = nexaris_panel_applet_get_instance_private (applet);

	return priv->flags;
}

void
nexaris_panel_applet_set_flags (NexarisPanelApplet      *applet,
			NexarisPanelAppletFlags  flags)
{
	NexarisPanelAppletPrivate *priv;

	g_return_if_fail (Nexaris_PANEL_IS_APPLET (applet));

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (priv->flags == flags)
		return;

	priv->flags = flags;

	g_object_notify (G_OBJECT (applet), "flags");

	if (priv->connection) {
		GVariantBuilder  builder;
		GVariantBuilder  invalidated_builder;
		GError          *error = NULL;

		g_variant_builder_init (&builder, G_VARIANT_TYPE_ARRAY);
		g_variant_builder_init (&invalidated_builder, G_VARIANT_TYPE ("as"));

		g_variant_builder_add (&builder, "{sv}", "Flags",
				       g_variant_new_uint32 (priv->flags));

		g_dbus_connection_emit_signal (priv->connection,
		                               NULL,
		                               priv->object_path,
		                               "org.freedesktop.DBus.Properties",
		                               "PropertiesChanged",
		                               g_variant_new ("(sa{sv}as)",
		                                              Nexaris_PANEL_APPLET_INTERFACE,
		                                              &builder,
		                                              &invalidated_builder),
		                               &error);
		if (error) {
			g_printerr ("Failed to send signal PropertiesChanged::Flags: %s\n",
				    error->message);
			g_error_free (error);
		}
		g_variant_builder_clear (&builder);
		g_variant_builder_clear (&invalidated_builder);
	}
}

static void
nexaris_panel_applet_size_hints_ensure (NexarisPanelApplet *applet,
				int          new_size)
{
	NexarisPanelAppletPrivate *priv;

	priv = nexaris_panel_applet_get_instance_private (applet);
	if (priv->size_hints && priv->size_hints_len < new_size) {
		g_free (priv->size_hints);
		priv->size_hints = g_new (gint, new_size);
	} else if (!priv->size_hints) {
		priv->size_hints = g_new (gint, new_size);
	}
	priv->size_hints_len = new_size;
}

static gboolean
nexaris_panel_applet_size_hints_changed (NexarisPanelApplet *applet,
				 const int   *size_hints,
				 int          n_elements,
				 int          base_size)
{
	NexarisPanelAppletPrivate *priv;
	gint i;

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (!priv->size_hints)
		return TRUE;

	if (priv->size_hints_len != n_elements)
		return TRUE;

	for (i = 0; i < n_elements; i++) {
		if (size_hints[i] + base_size != priv->size_hints[i])
			return TRUE;
	}

	return FALSE;
}

/**
 * nexaris_panel_applet_set_size_hints:
 * @applet: applet
 * @size_hints: (array length=n_elements): List of integers
 * @n_elements: Length of @size_hints
 * @base_size: base_size
 */
void
nexaris_panel_applet_set_size_hints (NexarisPanelApplet *applet,
			     const int   *size_hints,
			     int          n_elements,
			     int          base_size)
{
	NexarisPanelAppletPrivate *priv;
	gint i;

	/* Make sure property has really changed to avoid bus traffic */
	if (!nexaris_panel_applet_size_hints_changed (applet, size_hints, n_elements, base_size))
		return;

	priv = nexaris_panel_applet_get_instance_private (applet);

	nexaris_panel_applet_size_hints_ensure (applet, n_elements);
	for (i = 0; i < n_elements; i++)
		priv->size_hints[i] = size_hints[i] + base_size;

	g_object_notify (G_OBJECT (applet), "size-hints");

	if (priv->connection) {
		GVariantBuilder  builder;
		GVariantBuilder  invalidated_builder;
		GVariant       **children;
		GError          *error = NULL;

		g_variant_builder_init (&builder, G_VARIANT_TYPE_ARRAY);
		g_variant_builder_init (&invalidated_builder, G_VARIANT_TYPE ("as"));

		children = g_new (GVariant *, priv->size_hints_len);
		for (i = 0; i < n_elements; i++)
			children[i] = g_variant_new_int32 (priv->size_hints[i]);
		g_variant_builder_add (&builder, "{sv}", "SizeHints",
		                       g_variant_new_array (G_VARIANT_TYPE_INT32,
		                       children, priv->size_hints_len));
		g_free (children);

		g_dbus_connection_emit_signal (priv->connection,
		                               NULL,
		                               priv->object_path,
		                               "org.freedesktop.DBus.Properties",
		                               "PropertiesChanged",
		                               g_variant_new ("(sa{sv}as)",
		                                              Nexaris_PANEL_APPLET_INTERFACE,
		                                              &builder,
		                                              &invalidated_builder),
		                               &error);
		if (error) {
			g_printerr ("Failed to send signal PropertiesChanged::SizeHints: %s\n",
				    error->message);
			g_error_free (error);
		}
		g_variant_builder_clear (&builder);
		g_variant_builder_clear (&invalidated_builder);
	}
}

guint
nexaris_panel_applet_get_size (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;

	g_return_val_if_fail (Nexaris_PANEL_IS_APPLET (applet), 0);

	priv = nexaris_panel_applet_get_instance_private (applet);

	return priv->size;
}

/* Applets cannot set their size, so API is not public. */
static void
nexaris_panel_applet_set_size (NexarisPanelApplet *applet,
		       guint        size)
{
	NexarisPanelAppletPrivate *priv;

	g_return_if_fail (Nexaris_PANEL_IS_APPLET (applet));

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (priv->size == size)
		return;

	priv->size = size;
	g_signal_emit (G_OBJECT (applet),
		       nexaris_panel_applet_signals [CHANGE_SIZE],
		       0, size);

	g_object_notify (G_OBJECT (applet), "size");
}

NexarisPanelAppletOrient
nexaris_panel_applet_get_orient (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;

	g_return_val_if_fail (Nexaris_PANEL_IS_APPLET (applet), 0);

	priv = nexaris_panel_applet_get_instance_private (applet);

	return priv->orient;
}

/* Applets cannot set their orientation, so API is not public. */
static void
nexaris_panel_applet_set_orient (NexarisPanelApplet      *applet,
			 NexarisPanelAppletOrient orient)
{
	NexarisPanelAppletPrivate *priv;

	g_return_if_fail (Nexaris_PANEL_IS_APPLET (applet));

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (priv->orient == orient)
		return;

	priv->orient = orient;
	g_signal_emit (G_OBJECT (applet),
		       nexaris_panel_applet_signals [CHANGE_ORIENT],
		       0, orient);

	g_object_notify (G_OBJECT (applet), "orient");
}

static void
nexaris_panel_applet_set_locked (NexarisPanelApplet *applet,
			 gboolean     locked)
{
	NexarisPanelAppletPrivate *priv;
	GAction *lock_action;

	g_return_if_fail (Nexaris_PANEL_IS_APPLET (applet));

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (priv->locked == locked)
		return;

	priv->locked = locked;

	lock_action = g_action_map_lookup_action (G_ACTION_MAP (priv->panel_action_group), "Lock");
	if (lock_action) {
		g_signal_handlers_block_by_func (lock_action,
						 nexaris_panel_applet_menu_cmd_lock,
						 applet);
		g_simple_action_set_state (G_SIMPLE_ACTION (lock_action),
					   g_variant_new_boolean (locked));
		g_signal_handlers_unblock_by_func (lock_action,
						   nexaris_panel_applet_menu_cmd_lock,
						   applet);
	}

	g_object_notify (G_OBJECT (applet), "locked");

	if (priv->connection) {
		GError *error = NULL;

		g_dbus_connection_emit_signal (priv->connection,
		                               NULL,
		                               priv->object_path,
		                               Nexaris_PANEL_APPLET_INTERFACE,
		                               locked ? "Lock" : "Unlock",
		                               NULL, &error);
		if (error) {
			g_printerr ("Failed to send signal %s: %s\n",
				    locked ? "Lock" : "Unlock",
				    error->message);
			g_error_free (error);
		}
	}
}

gboolean
nexaris_panel_applet_get_locked_down (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;

	g_return_val_if_fail (Nexaris_PANEL_IS_APPLET (applet), FALSE);

	priv = nexaris_panel_applet_get_instance_private (applet);

	return priv->locked_down;
}

/* Applets cannot set the lockdown state, so API is not public. */
static void
nexaris_panel_applet_set_locked_down (NexarisPanelApplet *applet,
			      gboolean     locked_down)
{
	NexarisPanelAppletPrivate *priv;

	g_return_if_fail (Nexaris_PANEL_IS_APPLET (applet));

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (priv->locked_down == locked_down)
		return;

	priv->locked_down = locked_down;

	g_object_notify (G_OBJECT (applet), "locked-down");
}

#ifdef HAVE_X11

static Atom _net_wm_window_type = None;
static Atom _net_wm_window_type_dock = None;
static Atom _net_active_window = None;

static void
nexaris_panel_applet_init_atoms (Display *xdisplay)
{
	if (_net_wm_window_type == None)
		_net_wm_window_type = XInternAtom (xdisplay,
						   "_NET_WM_WINDOW_TYPE",
						   False);

	if (_net_wm_window_type_dock == None)
		_net_wm_window_type_dock = XInternAtom (xdisplay,
							"_NET_WM_WINDOW_TYPE_DOCK",
							False);

	if (_net_active_window == None)
		_net_active_window = XInternAtom (xdisplay,
						  "_NET_ACTIVE_WINDOW",
						  False);
}

static Window
nexaris_panel_applet_find_toplevel_dock_window (NexarisPanelApplet *applet,
					Display	    *xdisplay)
{
	Window	    xwin;
	Window	    root, parent, *child;
	int	    num_children;

	GtkNative *native;
	GdkSurface *surface;

	native = gtk_widget_get_native (GTK_WIDGET (applet));
	if (!native)
		return None;

	surface = gtk_native_get_surface (native);
	if (!GDK_IS_X11_SURFACE (surface))
		return None;

	xwin = panel_x11_surface_get_xid (surface);

	child = NULL;
	parent = root = None;
	do {
		Atom	type_return;
		Atom	window_type;
		int	format_return;
		gulong	number_return, bytes_after_return;
		guchar *data_return;

		XGetWindowProperty (xdisplay,
				    xwin,
				    _net_wm_window_type,
				    0, 1, False,
				    XA_ATOM,
				    &type_return, &format_return,
				    &number_return,
				    &bytes_after_return,
				    &data_return);

		if (type_return == XA_ATOM) {
			window_type = *(Atom *) data_return;

			XFree (data_return);
			data_return = NULL;

			if (window_type == _net_wm_window_type_dock)
				return xwin;
		}

		if (!XQueryTree (xdisplay,
			   xwin,
			   &root, &parent, &child,
			   (guint *) &num_children)) {
			   return None;
		}

		if (child && num_children > 0)
			XFree (child);

		xwin = parent;

	} while (xwin != None && xwin != root);

	return None;
}

#endif /* HAVE_X11 */

/* This function
 *   1) Gets the window id of the panel that contains the applet
 *	using XQueryTree and XGetWindowProperty to find an ancestor
 *	window with the _NET_WM_WINDOW_TYPE_DOCK window type.
 *   2) Sends a _NET_ACTIVE_WINDOW message to get that panel focused
 */
void
nexaris_panel_applet_request_focus (NexarisPanelApplet	 *applet,
			    guint32	  timestamp)
{
#ifdef HAVE_X11
	GdkDisplay *display;
	Display	   *xdisplay;
	Window	    xroot;
	Window	    dock_xwindow;
	XEvent	    xev;

	if (!GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
		return;

	g_return_if_fail (Nexaris_PANEL_IS_APPLET (applet));

	display = gdk_display_get_default ();
	xdisplay = panel_x11_display_get_xdisplay (display);
	xroot	 = XDefaultRootWindow (xdisplay);

	nexaris_panel_applet_init_atoms (xdisplay);

	dock_xwindow = nexaris_panel_applet_find_toplevel_dock_window (applet, xdisplay);
	if (dock_xwindow == None)
		return;

	xev.xclient.type	 = ClientMessage;
	xev.xclient.serial	 = 0;
	xev.xclient.send_event	 = True;
	xev.xclient.window	 = dock_xwindow;
	xev.xclient.message_type = _net_active_window;
	xev.xclient.format	 = 32;
	xev.xclient.data.l[0]	 = 1; /* requestor type; we're an app, I guess */
	xev.xclient.data.l[1]	 = timestamp;
	xev.xclient.data.l[2]	 = None; /* "currently active window", supposedly */
	xev.xclient.data.l[3]	 = 0;
	xev.xclient.data.l[4]	 = 0;

	XSendEvent (xdisplay,
		    xroot, False,
		    SubstructureRedirectMask | SubstructureNotifyMask,
		    &xev);
#endif
}


static void
nexaris_panel_applet_menu_cmd_remove (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;
	GError *error = NULL;

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (!priv->connection)
		return;

	g_dbus_connection_emit_signal (priv->connection,
	                               NULL,
	                               priv->object_path,
	                               Nexaris_PANEL_APPLET_INTERFACE,
	                               "RemoveFromPanel",
	                               NULL, &error);
	if (error) {
		g_printerr ("Failed to send signal RemoveFromPanel: %s\n",
			    error->message);
		g_error_free (error);
	}
}

static void
nexaris_panel_applet_menu_cmd_move (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;
	GError                 *error = NULL;

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (!priv->connection)
		return;

	g_dbus_connection_emit_signal (priv->connection,
				       NULL,
				       priv->object_path,
				       Nexaris_PANEL_APPLET_INTERFACE,
				       "Move",
				       NULL, &error);
	if (error) {
		g_printerr ("Failed to send signal RemoveFromPanel: %s\n",
			    error->message);
		g_error_free (error);
	}
}

static void
nexaris_panel_applet_menu_cmd_lock (GSimpleAction *action,
				 GVariant     *parameter,
				 gpointer       user_data)
{
	NexarisPanelApplet *applet = Nexaris_PANEL_APPLET (user_data);
	gboolean locked;

	{
		GVariant *state = g_action_get_state (G_ACTION (action));
		locked = g_variant_get_boolean (state);
		g_variant_unref (state);
	}
	nexaris_panel_applet_set_locked (applet, locked);
}

static void
nexaris_panel_applet_menu_activate (GSimpleAction *action,
				 GVariant     *parameter,
				 gpointer       user_data)
{
	const gchar *name;
	NexarisPanelApplet *applet = Nexaris_PANEL_APPLET (user_data);

	name = g_action_get_name (G_ACTION (action));

	if (g_strcmp0 (name, "Remove") == 0)
		nexaris_panel_applet_menu_cmd_remove (applet);
	else if (g_strcmp0 (name, "Move") == 0)
		nexaris_panel_applet_menu_cmd_move (applet);
}

/*
 * Build the combined popup menu model: the applet-provided items
 * followed by the standard panel items (Remove/Move/Lock).
 * Separators are inserted automatically between non-empty sections.
 */
static GMenuModel *
nexaris_panel_applet_build_menu_model (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;
	GMenu *menu;
	GMenu *panel_items;

	priv = nexaris_panel_applet_get_instance_private (applet);
	menu = g_menu_new ();

	if (priv->menu_model)
		g_menu_append_section (menu, NULL, priv->menu_model);

	if (!priv->locked_down) {
		panel_items = g_menu_new ();
		g_menu_append (panel_items, N_("_Remove From Panel"), "panel.Remove");
		g_menu_append (panel_items, N_("_Move"), "panel.Move");
		g_menu_append_section (menu, NULL, G_MENU_MODEL (panel_items));
		g_object_unref (panel_items);

		panel_items = g_menu_new ();
		g_menu_append (panel_items, N_("Loc_k To Panel"), "panel.Lock");
		g_menu_append_section (menu, NULL, G_MENU_MODEL (panel_items));
		g_object_unref (panel_items);
	}

	return G_MENU_MODEL (menu);
}

void
nexaris_panel_applet_setup_menu (NexarisPanelApplet    *applet,
			 GMenuModel     *menu_model)
{
	NexarisPanelAppletPrivate *priv;

	g_return_if_fail (Nexaris_PANEL_IS_APPLET (applet));

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (priv->menu_model == menu_model)
		return;

	g_set_object (&priv->menu_model, menu_model);
}

static GMenuModel *
nexaris_panel_applet_menu_model_from_builder (GtkBuilder *builder)
{
	GMenuModel *model = NULL;
	GSList *objects;
	GSList *l;

	objects = gtk_builder_get_objects (builder);
	for (l = objects; l; l = l->next) {
		if (G_IS_MENU_MODEL (l->data)) {
			model = g_object_ref (l->data);
			break;
		}
	}
	g_slist_free (objects);

	return model;
}

void
nexaris_panel_applet_setup_menu_from_file (NexarisPanelApplet    *applet,
				   const gchar    *filename)
{
	NexarisPanelAppletPrivate *priv;
	GtkBuilder *builder;
	GMenuModel *model;
	GError *error = NULL;

	priv = nexaris_panel_applet_get_instance_private (applet);
	if (priv->menu_model)
		return;

	builder = gtk_builder_new ();
	if (!gtk_builder_add_from_file (builder, filename, &error)) {
		g_warning ("%s", error->message);
		g_error_free (error);
		g_object_unref (builder);
		return;
	}

	model = nexaris_panel_applet_menu_model_from_builder (builder);
	if (model)
		nexaris_panel_applet_setup_menu (applet, model);

	g_object_unref (model);
	g_object_unref (builder);
}

/**
 * nexaris_panel_applet_setup_menu_from_resource:
 * @applet: a #NexarisPanelApplet.
 * @resource_path: a resource path
 *
 * Sets up the context menu of @applet. @resource_path is a resource path
 * to a GtkBuilder .ui file containing a #GMenuModel (a <menu> element)
 * that describes the menu items to display.
 *
 * Since: 1.20.1
 **/
void
nexaris_panel_applet_setup_menu_from_resource (NexarisPanelApplet    *applet,
				       const gchar    *resource_path)
{
	NexarisPanelAppletPrivate *priv;
	GtkBuilder *builder;
	GBytes *bytes;
	GMenuModel *model;
	GError *error = NULL;

	priv = nexaris_panel_applet_get_instance_private (applet);
	if (priv->menu_model)
		return;

	bytes = g_resources_lookup_data (resource_path,
					 G_RESOURCE_LOOKUP_FLAGS_NONE,
					 &error);
	if (!bytes) {
		g_warning ("%s", error->message);
		g_error_free (error);
		return;
	}

	builder = gtk_builder_new ();
	if (gtk_builder_add_from_string (builder,
					 g_bytes_get_data (bytes, NULL),
					 -1, &error)) {
		model = nexaris_panel_applet_menu_model_from_builder (builder);
		if (model)
			nexaris_panel_applet_setup_menu (applet, model);
		g_object_unref (model);
	} else {
		g_warning ("%s", error->message);
		g_error_free (error);
	}

	g_object_unref (builder);
	g_bytes_unref (bytes);
}


static void
nexaris_panel_applet_finalize (GObject *object)
{
	NexarisPanelApplet        *applet;
	NexarisPanelAppletPrivate *priv;

	applet = Nexaris_PANEL_APPLET (object);
	priv   = nexaris_panel_applet_get_instance_private (applet);

	if (priv->connection) {
		if (priv->object_id)
			g_dbus_connection_unregister_object (priv->connection,
							     priv->object_id);
		priv->object_id = 0;
		g_clear_object (&priv->connection);
	}

	g_clear_pointer (&priv->object_path, g_free);

	nexaris_panel_applet_set_preferences_path (applet, NULL);

	g_clear_object (&priv->panel_action_group);
	g_clear_object (&priv->menu_model);

	g_clear_pointer (&priv->size_hints, g_free);
	g_clear_pointer (&priv->prefs_path, g_free);
	g_clear_pointer (&priv->background, g_free);
	g_clear_pointer (&priv->id, g_free);

	/* closure is owned by the factory */
	priv->closure = NULL;

	G_OBJECT_CLASS (nexaris_panel_applet_parent_class)->finalize (object);
}

static gboolean
container_has_focusable_child (GtkWidget *widget)
{
	GtkWidget *child;

	for (child = gtk_widget_get_first_child (widget);
	     child != NULL;
	     child = gtk_widget_get_next_sibling (child)) {
		if (gtk_widget_get_can_focus (child) ||
		    container_has_focusable_child (child))
			return TRUE;
	}

	return FALSE;
}

#ifdef GDK_WINDOWING_WAYLAND
#define PANEL_APPLET_POPUP_LAYER_WINDOW_KEY "panel-applet-popup-layer-window"
#define PANEL_APPLET_POPUP_LAYER_TIMER "panel-applet-popup-layer-timer"

static gboolean
panel_applet_restore_layer_timeout (gpointer user_data)
{
	GtkWidget *popover = GTK_WIDGET (user_data);
	GtkWindow *window = g_object_get_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_WINDOW_KEY);
	if (window)
		gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_TOP);
	g_object_set_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_TIMER, NULL);
	g_object_set_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_WINDOW_KEY, NULL);
	return G_SOURCE_REMOVE;
}

static void
panel_applet_restore_layer (GtkWidget *popover, gpointer user_data)
{
	GtkWindow *window = (GtkWindow *) user_data;
	if (window)
		gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_TOP);

	guint *timer_id = g_object_get_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_TIMER);
	if (timer_id) {
		g_source_remove (*timer_id);
		g_free (timer_id);
	}
	g_object_set_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_TIMER, NULL);
	g_object_set_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_WINDOW_KEY, NULL);
}

static void
panel_applet_promote_layer (GtkWidget *popover, GtkWidget *button)
{
	GtkRoot *root = gtk_widget_get_root (button);
	GtkWindow *window = (GtkWindow *) root;
	if (!window)
		return;

	gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_OVERLAY);

	guint *timer_id = g_object_get_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_TIMER);
	if (timer_id) {
		g_source_remove (*timer_id);
		g_free (timer_id);
	}

	g_object_set_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_WINDOW_KEY, window);
	g_signal_connect (popover, "closed", G_CALLBACK (panel_applet_restore_layer), window);

	timer_id = g_new0 (guint, 1);
	*timer_id = g_timeout_add_seconds (30, panel_applet_restore_layer_timeout, popover);
	g_object_set_data (G_OBJECT (popover), PANEL_APPLET_POPUP_LAYER_TIMER, timer_id);
}
#endif /* GDK_WINDOWING_WAYLAND */

static void
nexaris_panel_applet_menu_popup (NexarisPanelApplet *applet,
                              GdkEvent    *event)
{
	NexarisPanelAppletPrivate *priv;
	GMenuModel *model;
	GtkWidget *popover;

	priv = nexaris_panel_applet_get_instance_private (applet);

	model = nexaris_panel_applet_build_menu_model (applet);
	popover = gtk_popover_menu_new_from_model (model);
	g_object_unref (model);

	gtk_widget_set_parent (popover, GTK_WIDGET (applet));

	/* make the panel actions reachable from the popover */
	gtk_widget_insert_action_group (popover, "panel", priv->panel_action_group);

	{
		GdkRectangle rect = {
			0, 0,
			gtk_widget_get_width (GTK_WIDGET (applet)),
			gtk_widget_get_height (GTK_WIDGET (applet))
		};
		gtk_popover_set_pointing_to (GTK_POPOVER (popover), &rect);
	}

	gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_BOTTOM);

	switch (priv->orient) {
	case Nexaris_PANEL_APPLET_ORIENT_UP:
		gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_TOP);
		break;
	case Nexaris_PANEL_APPLET_ORIENT_DOWN:
		gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_BOTTOM);
		break;
	case Nexaris_PANEL_APPLET_ORIENT_LEFT:
		gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_LEFT);
		break;
	case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
		gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_RIGHT);
		break;
	}

#ifdef GDK_WINDOWING_WAYLAND
	panel_applet_promote_layer (popover, GTK_WIDGET (applet));
#endif

	gtk_popover_popup (GTK_POPOVER (popover));
}


/* Taken from libnexaris-componentui/nexarismcomponent/nexarismcomponent-plug.c */

static void
nexaris_panel_applet_gesture_pressed (GtkGestureClick *gesture,
				   gint            n_press,
				   gdouble         x,
				   gdouble         y,
				   gpointer        user_data)
{
	NexarisPanelApplet *applet = Nexaris_PANEL_APPLET (user_data);
	GtkWidget *widget = GTK_WIDGET (applet);
	guint button;

	if (!container_has_focusable_child (widget)) {
		if (!gtk_widget_has_focus (widget)) {
			gtk_widget_set_can_focus (widget, TRUE);
			gtk_widget_grab_focus (widget);
		}
	}

	button = gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture));

	if (button == 3) {
		nexaris_panel_applet_menu_popup (applet, NULL);
		gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);
	}
}

static gboolean
nexaris_panel_applet_key_pressed (GtkEventControllerKey *controller,
			       guint                 keyval,
			       guint                 keycode,
			       GdkModifierType       state,
			       gpointer              user_data)
{
	NexarisPanelApplet *applet = Nexaris_PANEL_APPLET (user_data);

	/* Open the applet context menu only on Menu key
	 * Do not open it on Return or some applets won't work
	 */
	if (keyval == GDK_KEY_Menu) {
		nexaris_panel_applet_menu_popup (applet, NULL);
		return TRUE;
	}

	return FALSE;
}


static GtkSizeRequestMode
nexaris_panel_applet_get_request_mode (GtkWidget *widget)
{
	/* Do not use GTK_SIZE_REQUEST_HEIGHT_FOR_WIDTH
	 * or GTK_SIZE_REQUEST_WIDTH_FOR_HEIGHT
	 * to avoid problems with in-process applets
	 * when the panel is not expanded
	 * See https://github.com/nexaris-desktop/nexaris-panel/issues/797
	 * and https://github.com/nexaris-desktop/nexaris-panel/issues/799
	 * Out of process applets already use GTK_SIZE_REQUEST_CONSTANT_SIZE
	 */
	return GTK_SIZE_REQUEST_CONSTANT_SIZE;
}

static void
nexaris_panel_applet_size_allocate (GtkWidget *widget,
				 int        width,
				 int        height,
				 int        baseline)
{
	NexarisPanelAppletPrivate *priv;
	NexarisPanelApplet   *applet;

	GTK_WIDGET_CLASS (nexaris_panel_applet_parent_class)->size_allocate (widget,
									 width,
									 height,
									 baseline);

	applet = Nexaris_PANEL_APPLET (widget);
	priv   = nexaris_panel_applet_get_instance_private (applet);

	if ((priv->previous_height != height) ||
	    (priv->previous_width  != width)) {
		priv->previous_height = height;
		priv->previous_width  = width;
		nexaris_panel_applet_handle_background (applet);
	}
}


static gboolean
nexaris_panel_applet_focus (GtkWidget        *widget,
		    GtkDirectionType  dir)
{
	NexarisPanelAppletPrivate *priv;
	gboolean ret;
	GtkWidget *previous_focus_child;

	g_return_val_if_fail (Nexaris_PANEL_IS_APPLET (widget), FALSE);

	priv = nexaris_panel_applet_get_instance_private (Nexaris_PANEL_APPLET (widget));
	if (priv->moving_focus_out) {
		/*
		 * Applet will retain focus if there is nothing else on the
		 * panel to get focus
		 */
		priv->moving_focus_out = FALSE;
		return FALSE;
	}

	previous_focus_child = gtk_widget_get_focus_child (widget);
	if (!previous_focus_child && !gtk_widget_has_focus (widget)) {
		if (gtk_widget_get_has_tooltip (widget)) {
			gtk_widget_set_can_focus (widget, TRUE);
			gtk_widget_grab_focus (widget);
			gtk_widget_set_can_focus (widget, FALSE);
			return TRUE;
		}
	}
	ret = GTK_WIDGET_CLASS (nexaris_panel_applet_parent_class)->focus (widget, dir);

	if (!ret && !previous_focus_child) {
		if (!gtk_widget_has_focus (widget))  {
			/*
			 * Applet does not have a widget which can focus so set
			 * the focus on the applet unless it already had focus
			 * because it had a tooltip.
			 */
			gtk_widget_set_can_focus (widget, TRUE);
			gtk_widget_grab_focus (widget);
			gtk_widget_set_can_focus (widget, FALSE);
			ret = TRUE;
		}
	}

	return ret;
}

static gboolean
nexaris_panel_applet_parse_color (const gchar *color_str,
			       GdkRGBA     *color)
{
	g_assert (color_str && color);

	return gdk_rgba_parse (color, color_str);
}

#ifdef HAVE_X11
static gboolean
nexaris_panel_applet_parse_pixmap_str (const char *str,
			       Window          *xid,
			       int             *x,
			       int             *y)
{
	char **elements;
	char  *tmp;

	g_return_val_if_fail (str != NULL, FALSE);
	g_return_val_if_fail (xid != NULL, FALSE);
	g_return_val_if_fail (x != NULL, FALSE);
	g_return_val_if_fail (y != NULL, FALSE);

	elements = g_strsplit (str, ",", -1);

	if (!elements)
		return FALSE;

	if (!elements [0] || !*elements [0] ||
	    !elements [1] || !*elements [1] ||
	    !elements [2] || !*elements [2])
		goto ERROR_AND_FREE;

	*xid = strtol (elements [0], &tmp, 10);
	if (tmp == elements [0])
		goto ERROR_AND_FREE;

	*x   = strtol (elements [1], &tmp, 10);
	if (tmp == elements [1])
		goto ERROR_AND_FREE;

	*y   = strtol (elements [2], &tmp, 10);
	if (tmp == elements [2])
		goto ERROR_AND_FREE;

	g_strfreev (elements);
	return TRUE;

ERROR_AND_FREE:
	g_strfreev (elements);
	return FALSE;
}

static cairo_surface_t *
nexaris_panel_applet_create_foreign_surface_for_display (GdkDisplay *display,
                                                      Window      xid)
{
	Status result = 0;
	Window window;
	gint x, y;
	guint width, height, border, depth;
	Display *xdisplay;

	xdisplay = panel_x11_display_get_xdisplay (display);

	panel_x11_display_error_trap_push (display);
	result = XGetGeometry (xdisplay, xid, &window,
	                       &x, &y, &width, &height, &border, &depth);
	panel_x11_display_error_trap_pop_ignored (display);

	if (result == 0)
		return NULL;

	return cairo_xlib_surface_create (xdisplay,
	                                  xid, DefaultVisual (xdisplay, DefaultScreen (xdisplay)),
	                                  width, height);
}

static cairo_pattern_t *
nexaris_panel_applet_get_pattern_from_pixmap (NexarisPanelApplet *applet,
				 Window           xid,
				 int              x,
				 int              y)
{
	cairo_surface_t *background;
	cairo_surface_t *surface;
	GdkSurface       *widget_surface;
	GtkNative        *native;
	int              width;
	int              height;
	GdkDisplay      *display;
	cairo_t         *cr;
	cairo_pattern_t *pattern;

	g_return_val_if_fail (Nexaris_PANEL_IS_APPLET (applet), NULL);

	native = gtk_widget_get_native (GTK_WIDGET (applet));
	if (!native)
		return NULL;

	widget_surface = gtk_native_get_surface (native);
	if (!widget_surface)
		return NULL;

	display = gdk_surface_get_display (widget_surface);

	background = nexaris_panel_applet_create_foreign_surface_for_display (display,
									   xid);

	/* background can be NULL if the user changes the background very fast.
	 * We'll get the next update, so it's not a big deal. */
	if (!background || cairo_surface_status (background) != CAIRO_STATUS_SUCCESS) {
		if (background)
			cairo_surface_destroy (background);
		return NULL;
	}

	width = gdk_surface_get_width (widget_surface);
	height = gdk_surface_get_height (widget_surface);
	surface = panel_gdk_surface_create_similar_surface (widget_surface,
	                            CAIRO_CONTENT_COLOR_ALPHA,
	                            width,
	                            height);
	panel_x11_display_error_trap_push (display);
	cr = cairo_create (surface);
	cairo_set_source_surface (cr, background, -x, -y);
	cairo_rectangle (cr, 0, 0, width, height);
	cairo_fill (cr);
	panel_x11_display_error_trap_pop_ignored (display);

	cairo_surface_destroy (background);
	pattern = NULL;

	if (cairo_status (cr) == CAIRO_STATUS_SUCCESS) {
		pattern = cairo_pattern_create_for_surface (surface);
	}

	cairo_destroy (cr);
	cairo_surface_destroy (surface);

	return pattern;
}
#endif /* HAVE_X11 */

static NexarisPanelAppletBackgroundType
nexaris_panel_applet_handle_background_string (NexarisPanelApplet  *applet,
					    GdkRGBA          *color,
					    cairo_pattern_t **pattern)
{
	NexarisPanelAppletPrivate         *priv;
	NexarisPanelAppletBackgroundType   retval;
	char                          **elements;

	priv = nexaris_panel_applet_get_instance_private (applet);
	retval = PANEL_NO_BACKGROUND;

	if (!gtk_widget_get_realized (GTK_WIDGET (applet)) || !priv->background)
		return retval;

	elements = g_strsplit (priv->background, ":", -1);

	if (elements [0] && !strcmp (elements [0], "none" )) {
		retval = PANEL_NO_BACKGROUND;

	} else if (elements [0] && !strcmp (elements [0], "color")) {
		g_return_val_if_fail (color != NULL, PANEL_NO_BACKGROUND);

		if (!elements [1] || !nexaris_panel_applet_parse_color (elements [1], color)) {

			g_warning ("Incomplete '%s' background type received", elements [0]);
			g_strfreev (elements);
			return PANEL_NO_BACKGROUND;
		}

		retval = PANEL_COLOR_BACKGROUND;

	} else if (elements [0] && !strcmp (elements [0], "pixmap")) {
#ifdef HAVE_X11
		if (GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
			Window pixmap_id;
			int             x, y;

			g_return_val_if_fail (pattern != NULL, PANEL_NO_BACKGROUND);

			if (!nexaris_panel_applet_parse_pixmap_str (elements [1], &pixmap_id, &x, &y)) {
				g_warning ("Incomplete '%s' background type received: %s",
					elements [0], elements [1]);

				g_strfreev (elements);
				return PANEL_NO_BACKGROUND;
			}

			*pattern = nexaris_panel_applet_get_pattern_from_pixmap (applet, pixmap_id, x, y);
			if (!*pattern) {
				g_warning ("Failed to get pattern %s", elements [1]);
				g_strfreev (elements);
				return PANEL_NO_BACKGROUND;
			}

			retval = PANEL_PIXMAP_BACKGROUND;
		} else
#endif
		{ /* not using X11 */
			g_warning("Received pixmap background type, which is only supported on X11");
		}
	} else
		g_warning ("Unknown background type received");

	g_strfreev (elements);

	return retval;
}

NexarisPanelAppletBackgroundType
nexaris_panel_applet_get_background (NexarisPanelApplet  *applet,
				  GdkRGBA          *color,
				  cairo_pattern_t **pattern)
{
	g_return_val_if_fail (Nexaris_PANEL_IS_APPLET (applet), PANEL_NO_BACKGROUND);

	/* initial sanity */
	if (pattern != NULL)
		*pattern = NULL;

	if (color != NULL)
		memset (color, 0, sizeof (GdkRGBA));

	return nexaris_panel_applet_handle_background_string (applet, color, pattern);
}

static void
nexaris_panel_applet_set_background_string (NexarisPanelApplet *applet,
				    const gchar *background)
{
	NexarisPanelAppletPrivate *priv;

	priv = nexaris_panel_applet_get_instance_private (applet);

	if (priv->background == background)
		return;

	if (g_strcmp0 (priv->background, background) == 0)
		return;

	g_free (priv->background);
	priv->background = background ? g_strdup (background) : NULL;
	nexaris_panel_applet_handle_background (applet);

	g_object_notify (G_OBJECT (applet), "background");
}

static void
nexaris_panel_applet_handle_background (NexarisPanelApplet *applet)
{
	NexarisPanelAppletBackgroundType  type;

	GdkRGBA                    color;
	cairo_pattern_t           *pattern;

	type = nexaris_panel_applet_get_background (applet, &color, &pattern);

	if (!gdk_display_is_composited (gdk_display_get_default ())) {
		color.alpha = 1.;
	}

	switch (type) {
	case PANEL_NO_BACKGROUND:
		g_signal_emit (G_OBJECT (applet),
			       nexaris_panel_applet_signals [CHANGE_BACKGROUND],
			       0, PANEL_NO_BACKGROUND, NULL, NULL);
		break;
	case PANEL_COLOR_BACKGROUND:
		g_signal_emit (G_OBJECT (applet),
			       nexaris_panel_applet_signals [CHANGE_BACKGROUND],
			       0, PANEL_COLOR_BACKGROUND, &color, NULL);
		break;
	case PANEL_PIXMAP_BACKGROUND:
		g_signal_emit (G_OBJECT (applet),
			       nexaris_panel_applet_signals [CHANGE_BACKGROUND],

			       0, PANEL_PIXMAP_BACKGROUND, NULL, pattern);

		cairo_pattern_destroy (pattern);

		break;
	default:
		g_assert_not_reached ();
		break;
	}
}

static void
nexaris_panel_applet_realize (GtkWidget *widget)
{
	NexarisPanelApplet        *applet;
	NexarisPanelAppletPrivate *priv;

	GTK_WIDGET_CLASS (nexaris_panel_applet_parent_class)->realize (widget);

	applet = Nexaris_PANEL_APPLET (widget);
	priv = nexaris_panel_applet_get_instance_private (applet);
	if (priv->background)
		nexaris_panel_applet_handle_background (applet);
}

static void
nexaris_panel_applet_move_focus_out_of_applet (NexarisPanelApplet      *applet,
				       GtkDirectionType  dir)
{
	NexarisPanelAppletPrivate *priv;
	GtkWidget              *toplevel;

	priv = nexaris_panel_applet_get_instance_private (applet);
	priv->moving_focus_out = TRUE;
	toplevel = gtk_widget_get_ancestor (GTK_WIDGET (applet), GTK_TYPE_WINDOW);
	g_return_if_fail (toplevel);

	gtk_widget_child_focus (toplevel, dir);
	priv->moving_focus_out = FALSE;
}

static void
nexaris_panel_applet_change_background(NexarisPanelApplet *applet,
				    NexarisPanelAppletBackgroundType type,
				    GdkRGBA* color,
				    cairo_pattern_t *pattern)
{
	/* GTK4 has no GdkWindow background API. Out-of-process applets
	 * (the only case this affects) are not supported; the panel
	 * draws in-process applet backgrounds via CSS.
	 */
	_nexaris_panel_applet_apply_css (GTK_WIDGET (applet), type);
	return;
}

static void
nexaris_panel_applet_get_property (GObject    *object,
                                guint       prop_id,
                                GValue     *value,
                                GParamSpec *pspec)
{
	NexarisPanelApplet        *applet;
	NexarisPanelAppletPrivate *priv;

	applet = Nexaris_PANEL_APPLET (object);
	priv = nexaris_panel_applet_get_instance_private (applet);

	switch (prop_id) {
		case PROP_OUT_OF_PROCESS:
			g_value_set_boolean (value, priv->out_of_process);
			break;
		case PROP_ID:
			g_value_set_string (value, priv->id);
			break;
		case PROP_CLOSURE:
			g_value_set_pointer (value, priv->closure);
			break;
		case PROP_CONNECTION:
			g_value_set_object (value, priv->connection);
			break;
		case PROP_PREFS_PATH:
			g_value_set_string (value, priv->prefs_path);
			break;
		case PROP_ORIENT:
			g_value_set_uint (value, priv->orient);
			break;
		case PROP_SIZE:
			g_value_set_uint (value, priv->size);
			break;
		case PROP_BACKGROUND:
			g_value_set_string (value, priv->background);
			break;
		case PROP_FLAGS:
			g_value_set_uint (value, priv->flags);
			break;
		case PROP_SIZE_HINTS: {
			GVariant **children;
			GVariant  *variant;
			gint       i;

			children = g_new (GVariant *, priv->size_hints_len);
			for (i = 0; i < priv->size_hints_len; i++)
				children[i] = g_variant_new_int32 (priv->size_hints[i]);
			variant = g_variant_new_array (G_VARIANT_TYPE_INT32,
			                               children, priv->size_hints_len);
			g_free (children);
			g_value_set_pointer (value, variant);
			break;
		}
		case PROP_LOCKED:
			g_value_set_boolean (value, priv->locked);
			break;
		case PROP_LOCKED_DOWN:
			g_value_set_boolean (value, priv->locked_down);
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
	}
}

static void
nexaris_panel_applet_set_property (GObject      *object,
			   guint         prop_id,
			   const GValue *value,
			   GParamSpec   *pspec)
{
	NexarisPanelApplet        *applet;
	NexarisPanelAppletPrivate *priv;

	applet = Nexaris_PANEL_APPLET (object);
	priv   = nexaris_panel_applet_get_instance_private (applet);

	switch (prop_id) {
	case PROP_OUT_OF_PROCESS:
		priv->out_of_process = g_value_get_boolean (value);
		break;
	case PROP_ID:
		priv->id = g_value_dup_string (value);
		break;
	case PROP_CLOSURE:
		priv->closure = g_value_get_pointer (value);
		g_closure_set_marshal (priv->closure,
				       nexaris_panel_applet_marshal_BOOLEAN__STRING);
		break;
	case PROP_CONNECTION:
		priv->connection = g_value_dup_object (value);
		break;
	case PROP_PREFS_PATH:
		nexaris_panel_applet_set_preferences_path (applet, g_value_get_string (value));
		break;
	case PROP_ORIENT:
		nexaris_panel_applet_set_orient (applet, g_value_get_uint (value));
		break;
	case PROP_SIZE:
		nexaris_panel_applet_set_size (applet, g_value_get_uint (value));
		break;
	case PROP_BACKGROUND:
		nexaris_panel_applet_set_background_string (applet, g_value_get_string (value));
		break;
	case PROP_FLAGS:
		nexaris_panel_applet_set_flags (applet, g_value_get_uint (value));
		break;
	case PROP_SIZE_HINTS: {
		const int *size_hints;
		gsize      n_elements;

		size_hints = g_variant_get_fixed_array (g_value_get_pointer (value),
							&n_elements, sizeof (gint32));
		nexaris_panel_applet_set_size_hints (applet, size_hints, n_elements, 0);
	}
		break;
	case PROP_LOCKED:
		nexaris_panel_applet_set_locked (applet, g_value_get_boolean (value));
		break;
	case PROP_LOCKED_DOWN:
		nexaris_panel_applet_set_locked_down (applet, g_value_get_boolean (value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
	}
}


static void
nexaris_panel_applet_setup (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;
	GValue   value = {0, };
	GArray  *params;
	guint     i;
	gboolean ret;

	priv = nexaris_panel_applet_get_instance_private (applet);

	g_assert ((priv->id != NULL) && (priv->closure != NULL));

	params = g_array_sized_new (FALSE, TRUE, sizeof (GValue), 2);
	value.g_type = 0;
	g_value_init (&value, G_TYPE_OBJECT);
	g_value_set_object (&value, G_OBJECT (applet));
	g_array_append_val (params, value);

	value.g_type = 0;
	g_value_init (&value, G_TYPE_STRING);
	g_value_set_string (&value, priv->id);
	g_array_append_val (params, value);

	value.g_type = 0;
	g_value_init (&value, G_TYPE_BOOLEAN);

	g_closure_invoke (priv->closure,
	                  &value, params->len,
	                  (GValue *) params->data,
	                  NULL);

	for (i = 0; i < params->len; i++)
		g_value_unset (&g_array_index (params, GValue, i));
	g_array_free (params, TRUE);

	ret = g_value_get_boolean (&value);
	g_value_unset (&value);

	if (!ret) { /* FIXME */
		g_warning ("need to free the control here");

		return;
	}
}

void _nexaris_panel_applet_apply_css(GtkWidget* widget, NexarisPanelAppletBackgroundType type)
{
	switch (type) {
	case PANEL_NO_BACKGROUND:
		gtk_widget_remove_css_class (widget, "nexaris-custom-panel-background");
		break;
	case PANEL_COLOR_BACKGROUND:
	case PANEL_PIXMAP_BACKGROUND:
		gtk_widget_add_css_class (widget, "nexaris-custom-panel-background");
		break;
	default:
		g_assert_not_reached ();
		break;
	}
}


static void
nexaris_panel_applet_init (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;

	priv = nexaris_panel_applet_get_instance_private (applet);

	priv->flags  = Nexaris_PANEL_APPLET_FLAGS_NONE;
	priv->orient = Nexaris_PANEL_APPLET_ORIENT_UP;
	priv->size   = 24;

	{
		GSimpleAction *action;
		GtkGesture    *gesture;
		GtkEventController *key_controller;

		priv->panel_action_group = G_ACTION_GROUP (g_simple_action_group_new ());

		action = g_simple_action_new ("Remove", NULL);
		g_signal_connect (action, "activate",
				  G_CALLBACK (nexaris_panel_applet_menu_activate), applet);
		g_action_map_add_action (G_ACTION_MAP (priv->panel_action_group),
					 G_ACTION (action));
		g_object_unref (action);

		action = g_simple_action_new ("Move", NULL);
		g_signal_connect (action, "activate",
				  G_CALLBACK (nexaris_panel_applet_menu_activate), applet);
		g_action_map_add_action (G_ACTION_MAP (priv->panel_action_group),
					 G_ACTION (action));
		g_object_unref (action);

		action = g_simple_action_new_stateful ("Lock", NULL,
						       g_variant_new_boolean (FALSE));
		g_signal_connect (action, "activate",
				  G_CALLBACK (nexaris_panel_applet_menu_cmd_lock), applet);
		g_action_map_add_action (G_ACTION_MAP (priv->panel_action_group),
					 G_ACTION (action));
		g_object_unref (action);

		gesture = gtk_gesture_click_new ();
		g_signal_connect (gesture, "pressed",
				  G_CALLBACK (nexaris_panel_applet_gesture_pressed), applet);
		gtk_widget_add_controller (GTK_WIDGET (applet),
					   GTK_EVENT_CONTROLLER (gesture));

		key_controller = gtk_event_controller_key_new ();
		g_signal_connect (key_controller, "key-pressed",
				  G_CALLBACK (nexaris_panel_applet_key_pressed), applet);
		gtk_widget_add_controller (GTK_WIDGET (applet), key_controller);
	}
}

static GObject *
nexaris_panel_applet_constructor (GType                  type,
                          guint                  n_construct_properties,
                          GObjectConstructParam *construct_properties)
{
	GObject     *object;
	NexarisPanelApplet *applet;
	NexarisPanelAppletPrivate *priv;

	object = G_OBJECT_CLASS (nexaris_panel_applet_parent_class)->constructor (type,
	                                                                  n_construct_properties,
	                                                                  construct_properties);
	applet = Nexaris_PANEL_APPLET (object);
	priv   = nexaris_panel_applet_get_instance_private (applet);

	if (priv->out_of_process)
		g_warning ("Requested construction of an out-of-process applet, "
			   "which is not supported with GTK4");

	return object;
}

static void
nexaris_panel_applet_constructed (GObject* object)
{
	NexarisPanelApplet* applet = Nexaris_PANEL_APPLET(object);

	/* Rename the class to have compatibility with all GTK2 themes
	 * https://github.com/perberos/Nexaris-Desktop-Environment/issues/27
	 */
	gtk_widget_set_name(GTK_WIDGET(applet), "PanelApplet");

	nexaris_panel_applet_register_object (applet);
}

static void
nexaris_panel_applet_class_init (NexarisPanelAppletClass *klass)
{
	GObjectClass   *gobject_class = (GObjectClass *) klass;
	GtkWidgetClass *widget_class = (GtkWidgetClass *) klass;

	gobject_class->get_property = nexaris_panel_applet_get_property;
	gobject_class->set_property = nexaris_panel_applet_set_property;
	gobject_class->constructor = nexaris_panel_applet_constructor;
	gobject_class->constructed = nexaris_panel_applet_constructed;
	klass->move_focus_out_of_applet = nexaris_panel_applet_move_focus_out_of_applet;
	klass->change_background = nexaris_panel_applet_change_background;
	widget_class->get_request_mode = nexaris_panel_applet_get_request_mode;
	widget_class->size_allocate = nexaris_panel_applet_size_allocate;
	widget_class->focus = nexaris_panel_applet_focus;
	widget_class->realize = nexaris_panel_applet_realize;

	gobject_class->finalize = nexaris_panel_applet_finalize;

	g_object_class_install_property (gobject_class,
	                  PROP_OUT_OF_PROCESS,
	                  g_param_spec_boolean ("out-of-process",
	                               "out-of-process",
	                               "out-of-process",
	                                TRUE,
	                                G_PARAM_CONSTRUCT_ONLY |
	                                G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_ID,
					 g_param_spec_string ("id",
							      "Id",
							      "The Applet identifier",
							      NULL,
							      G_PARAM_CONSTRUCT_ONLY |
							      G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_CLOSURE,
					 g_param_spec_pointer ("closure",
							       "GClosure",
							       "The Applet closure",
							       G_PARAM_CONSTRUCT_ONLY |
							       G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_CONNECTION,
					 g_param_spec_object ("connection",
							      "Connection",
							      "The DBus Connection",
							      G_TYPE_DBUS_CONNECTION,
							      G_PARAM_CONSTRUCT_ONLY |
							      G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_PREFS_PATH,
					 g_param_spec_string ("prefs-path",
							      "PrefsPath",
							      "GSettings Preferences Path",
							      NULL,
							      G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_ORIENT,
					 g_param_spec_uint ("orient",
							    "Orient",
							    "Panel Applet Orientation",
							    Nexaris_PANEL_APPLET_ORIENT_FIRST,
							    Nexaris_PANEL_APPLET_ORIENT_LAST,
							    Nexaris_PANEL_APPLET_ORIENT_UP,
							    G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_SIZE,
					 g_param_spec_uint ("size",
							    "Size",
							    "Panel Applet Size",
							    0, G_MAXUINT, 0,
							    G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_BACKGROUND,
					 g_param_spec_string ("background",
							      "Background",
							      "Panel Applet Background",
							      NULL,
							      G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_FLAGS,
					 g_param_spec_uint ("flags",
							    "Flags",
							    "Panel Applet flags",
							    Nexaris_PANEL_APPLET_FLAGS_NONE,
							    Nexaris_PANEL_APPLET_FLAGS_ALL,
							    Nexaris_PANEL_APPLET_FLAGS_NONE,
							    G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_SIZE_HINTS,
					 /* FIXME: value_array? */
					 g_param_spec_pointer ("size-hints",
							       "SizeHints",
							       "Panel Applet Size Hints",
							       G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_LOCKED,
					 g_param_spec_boolean ("locked",
							       "Locked",
							       "Whether Panel Applet is locked",
							       FALSE,
							       G_PARAM_READWRITE));
	g_object_class_install_property (gobject_class,
					 PROP_LOCKED_DOWN,
					 g_param_spec_boolean ("locked-down",
							       "LockedDown",
							       "Whether Panel Applet is locked down",
							       FALSE,
							       G_PARAM_READWRITE));

	nexaris_panel_applet_signals [CHANGE_ORIENT] =
                g_signal_new ("change-orient",
                              G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST,
                              G_STRUCT_OFFSET (NexarisPanelAppletClass, change_orient),
                              NULL,
			      NULL,
                              nexaris_panel_applet_marshal_VOID__UINT,
                              G_TYPE_NONE,
			      1,
			      G_TYPE_UINT);

	nexaris_panel_applet_signals [CHANGE_SIZE] =
                g_signal_new ("change-size",
                              G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST,
                              G_STRUCT_OFFSET (NexarisPanelAppletClass, change_size),
                              NULL,
			      NULL,
                              nexaris_panel_applet_marshal_VOID__INT,
                              G_TYPE_NONE,
			      1,
			      G_TYPE_INT);

	nexaris_panel_applet_signals [CHANGE_BACKGROUND] =
                g_signal_new ("change-background",
                              G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST,
                              G_STRUCT_OFFSET (NexarisPanelAppletClass, change_background),
                              NULL,
			      NULL,
                              nexaris_panel_applet_marshal_VOID__ENUM_BOXED_OBJECT,
                              G_TYPE_NONE,
			      3,
			      PANEL_TYPE_NEXARIS_PANEL_APPLET_BACKGROUND_TYPE,
			      GDK_TYPE_RGBA,
			      CAIRO_GOBJECT_TYPE_PATTERN);

	nexaris_panel_applet_signals [MOVE_FOCUS_OUT_OF_APPLET] =
                g_signal_new ("move_focus_out_of_applet",
                              G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
                              G_STRUCT_OFFSET (NexarisPanelAppletClass, move_focus_out_of_applet),
                              NULL,
			      NULL,
                              nexaris_panel_applet_marshal_VOID__ENUM,
                              G_TYPE_NONE,
			      1,
			      GTK_TYPE_DIRECTION_TYPE);

	nexaris_panel_applet_signals [ACTIVATE] =
		g_signal_new ("activate",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      G_STRUCT_OFFSET (NexarisPanelAppletClass, activate),
			      g_signal_accumulator_true_handled,
			      NULL,
			      NULL,
			      G_TYPE_BOOLEAN,
			      2,
			      G_TYPE_STRING,
			      G_TYPE_UINT);


	gtk_widget_class_set_css_name (widget_class, "PanelApplet");
}

GtkWidget* nexaris_panel_applet_new(void)
{
	NexarisPanelApplet* applet = g_object_new(PANEL_TYPE_APPLET, NULL);

	return GTK_WIDGET(applet);
}


static void
method_call_cb (GDBusConnection       *connection,
                const gchar           *sender,
                const gchar           *object_path,
                const gchar           *interface_name,
                const gchar           *method_name,
                GVariant              *parameters,
                GDBusMethodInvocation *invocation,
                gpointer               user_data)
{
	NexarisPanelApplet *applet = Nexaris_PANEL_APPLET (user_data);

	if (g_strcmp0 (method_name, "PopupMenu") == 0) {
		guint button;
		guint time;

		g_variant_get (parameters, "(uu)", &button, &time);

		nexaris_panel_applet_menu_popup (applet, NULL);

		g_dbus_method_invocation_return_value (invocation, NULL);
	} else if (g_strcmp0 (method_name, "Activate") == 0) {
		const gchar *action;
		guint32 timestamp;
		gboolean success = FALSE;

		g_variant_get (parameters, "(&su)", &action, &timestamp);

		g_signal_emit_by_name (applet, "activate", action, timestamp, &success);
		g_dbus_method_invocation_return_value (invocation, g_variant_new ("(b)", success));
	}
}

static GVariant *
get_property_cb (GDBusConnection *connection,
		 const gchar     *sender,
		 const gchar     *object_path,
		 const gchar     *interface_name,
		 const gchar     *property_name,
		 GError         **error,
		 gpointer         user_data)
{
	NexarisPanelAppletPrivate *priv;
	GVariant *retval = NULL;

	priv = nexaris_panel_applet_get_instance_private (Nexaris_PANEL_APPLET (user_data));

	if (g_strcmp0 (property_name, "PrefsPath") == 0) {
		retval = g_variant_new_string (priv->prefs_path ? priv->prefs_path : "");
	} else if (g_strcmp0 (property_name, "Orient") == 0) {
		retval = g_variant_new_uint32 (priv->orient);
	} else if (g_strcmp0 (property_name, "Size") == 0) {
		retval = g_variant_new_uint32 (priv->size);
	} else if (g_strcmp0 (property_name, "Background") == 0) {
		retval = g_variant_new_string (priv->background ? priv->background : "");
	} else if (g_strcmp0 (property_name, "Flags") == 0) {
		retval = g_variant_new_uint32 (priv->flags);
	} else if (g_strcmp0 (property_name, "SizeHints") == 0) {
		GVariant **children;
		gint       i;

		children = g_new (GVariant *, priv->size_hints_len);
		for (i = 0; i < priv->size_hints_len; i++)
			children[i] = g_variant_new_int32 (priv->size_hints[i]);
		retval = g_variant_new_array (G_VARIANT_TYPE_INT32,
		                              children, priv->size_hints_len);
		g_free (children);
	} else if (g_strcmp0 (property_name, "Locked") == 0) {
		retval = g_variant_new_boolean (priv->locked);
	} else if (g_strcmp0 (property_name, "LockedDown") == 0) {
		retval = g_variant_new_boolean (priv->locked_down);
	}

	return retval;
}

static gboolean
set_property_cb (GDBusConnection *connection,
		 const gchar     *sender,
		 const gchar     *object_path,
		 const gchar     *interface_name,
		 const gchar     *property_name,
		 GVariant        *value,
		 GError         **error,
		 gpointer         user_data)
{
	NexarisPanelApplet *applet = Nexaris_PANEL_APPLET (user_data);

	if (g_strcmp0 (property_name, "PrefsPath") == 0) {
		nexaris_panel_applet_set_preferences_path (applet, g_variant_get_string (value, NULL));
	} else if (g_strcmp0 (property_name, "Orient") == 0) {
		nexaris_panel_applet_set_orient (applet, g_variant_get_uint32 (value));
	} else if (g_strcmp0 (property_name, "Size") == 0) {
		nexaris_panel_applet_set_size (applet, g_variant_get_uint32 (value));
	} else if (g_strcmp0 (property_name, "Background") == 0) {
		nexaris_panel_applet_set_background_string (applet, g_variant_get_string (value, NULL));
	} else if (g_strcmp0 (property_name, "Flags") == 0) {
		nexaris_panel_applet_set_flags (applet, g_variant_get_uint32 (value));
	} else if (g_strcmp0 (property_name, "SizeHints") == 0) {
		const int *size_hints;
		gsize      n_elements;

		size_hints = g_variant_get_fixed_array (value, &n_elements, sizeof (gint32));
		nexaris_panel_applet_set_size_hints (applet, size_hints, n_elements, 0);
	} else if (g_strcmp0 (property_name, "Locked") == 0) {
		nexaris_panel_applet_set_locked (applet, g_variant_get_boolean (value));
	} else if (g_strcmp0 (property_name, "LockedDown") == 0) {
		nexaris_panel_applet_set_locked_down (applet, g_variant_get_boolean (value));
	}

	return TRUE;
}

static const gchar introspection_xml[] =
	"<node>"
	  "<interface name='org.nexaris.panel.applet.Applet'>"
	    "<method name='PopupMenu'>"
	      "<arg name='button' type='u' direction='in'/>"
	      "<arg name='time' type='u' direction='in'/>"
	    "</method>"
	    "<method name='Activate'>"
	      "<arg name='action' type='s' direction='in'/>"
	      "<arg name='timestamp' type='u' direction='in'/>"
	      "<arg name='success' type='b' direction='out'/>"
	    "</method>"
	    "<property name='PrefsPath' type='s' access='readwrite'/>"
	    "<property name='Orient' type='u' access='readwrite' />"
	    "<property name='Size' type='u' access='readwrite'/>"
	    "<property name='Background' type='s' access='readwrite'/>"
	    "<property name='Flags' type='u' access='readwrite'/>"
	    "<property name='SizeHints' type='ai' access='readwrite'/>"
	    "<property name='Locked' type='b' access='readwrite'/>"
	    "<property name='LockedDown' type='b' access='readwrite'/>"
	    "<signal name='Move' />"
	    "<signal name='RemoveFromPanel' />"
	    "<signal name='Lock' />"
	    "<signal name='Unlock' />"
	  "</interface>"
	"</node>";

static const GDBusInterfaceVTable interface_vtable = {
	method_call_cb,
	get_property_cb,
	set_property_cb,
	{ 0 }
};

static GDBusNodeInfo *introspection_data = NULL;

static void
nexaris_panel_applet_register_object (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;
	GError     *error = NULL;
	static gint id = 0;

	if (!introspection_data)
		introspection_data = g_dbus_node_info_new_for_xml (introspection_xml, NULL);

	priv = nexaris_panel_applet_get_instance_private (applet);
	priv->object_path = g_strdup_printf (Nexaris_PANEL_APPLET_OBJECT_PATH, priv->id, id++);
	priv->object_id =
		g_dbus_connection_register_object (priv->connection,
		                                   priv->object_path,
		                                   introspection_data->interfaces[0],
		                                   &interface_vtable,
		                                   applet, NULL,
		                                   &error);
	if (!priv->object_id) {
		g_printerr ("Failed to register object %s: %s\n", priv->object_path, error->message);
		g_error_free (error);
	}
}


#ifdef HAVE_X11
static int (*_x_error_func) (Display *, XErrorEvent *);

static int
_x_error_handler (Display *display, XErrorEvent *error)
{
	if (!error->error_code)
		return 0;

	/* If we got a BadDrawable or a BadWindow, we ignore it for now.
	 * FIXME: We need to somehow distinguish real errors from
	 * X-server-induced errors. Keeping a list of windows for which we
	 * will ignore BadDrawables would be a good idea. */
	if (error->error_code == BadDrawable ||
	    error->error_code == BadWindow)
		return 0;

	return _x_error_func (display, error);
}

/*
 * To do graphical embedding in the X window system, Nexaris Panel
 * uses the classic foreign-window-reparenting trick. The
 * GtkPlug/GtkSocket widgets are used for this purpose. However,
 * serious robustness problems arise if the GtkSocket end of the
 * connection unexpectedly dies. The X server sends out DestroyNotify
 * events for the descendants of the GtkPlug (i.e., your embedded
 * component's windows) in effectively random order. Furthermore, if
 * you happened to be drawing on any of those windows when the
 * GtkSocket was destroyed (a common state of affairs), an X error
 * will kill your application.
 *
 * To solve this latter problem, Nexaris Panel sets up its own X error
 * handler which ignores certain X errors that might have been
 * caused by such a scenario. Other X errors get passed to gdk_x_error
 * normally.
 */
static void
_nexaris_panel_applet_setup_x_error_handler (void)
{
	static gboolean error_handler_setup = FALSE;

	if (error_handler_setup)
		return;

	error_handler_setup = TRUE;

	_x_error_func = XSetErrorHandler (_x_error_handler);
}
#endif

static int
_nexaris_panel_applet_factory_main_internal (const gchar               *factory_id,
				     gboolean                   out_process,
				     GType                      applet_type,
				     NexarisPanelAppletFactoryCallback callback,
					 gpointer                   user_data)
{
	NexarisPanelAppletFactory* factory;
	GClosure* closure;

	g_return_val_if_fail(factory_id != NULL, 1);
	g_return_val_if_fail(callback != NULL, 1);
	g_assert(g_type_is_a(applet_type, PANEL_TYPE_APPLET));

#ifdef HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
		/*Use this both in and out of process as the tray applet always uses GtkSocket
		*to handle GtkStatusIcons whether the tray itself is built in or out of process
		*/
		_nexaris_panel_applet_setup_x_error_handler();
	} else
#endif
	{ /* not using X11 */
		if (out_process) {
			g_warning("Requested out-of-process applet, which is only supported on X11");
			return 1;
		}
	}

	if (out_process) {
		g_warning ("Requested out-of-process applet, which is not supported with GTK4");
		return 1;
	}

	closure = g_cclosure_new(G_CALLBACK(callback), user_data, NULL);
	factory = nexaris_panel_applet_factory_new(factory_id, out_process,  applet_type, closure);
	g_closure_unref(closure);

	if (nexaris_panel_applet_factory_register_service(factory))
	{
		if (out_process)
		{
		}

		return 0;
	}

	g_object_unref (factory);

	return 1;
}

/**
 * nexaris_panel_applet_factory_main:
 * @out_process: boolean, dummy to support applets sending it
 * @factory_id: Factory ID.
 * @applet_type: GType of the applet this factory creates.
 * @callback: (scope call): Callback to be called when a new applet is to be created.
 * @data: (closure): Callback data.
 *
 * Returns: 0 on success, 1 if there is an error.
 */
int
nexaris_panel_applet_factory_main (const gchar               *factory_id,
               gboolean                   out_process, /*Dummy to support applets w issues with this */
			   GType                      applet_type,
			   NexarisPanelAppletFactoryCallback callback,
			   gpointer                   user_data)
{
	return _nexaris_panel_applet_factory_main_internal (factory_id, TRUE, applet_type,
						    callback, user_data);
}

/**
 * nexaris_panel_applet_factory_setup_in_process: (skip)
 * @factory_id: Factory ID.
 * @applet_type: GType of the applet this factory creates.
 * @callback: (scope call): Callback to be called when a new applet is to be created.
 * @data: (closure): Callback data.
 *
 * Returns: 0 on success, 1 if there is an error.
 */
int
nexaris_panel_applet_factory_setup_in_process (const gchar               *factory_id,
				       GType                      applet_type,
				       NexarisPanelAppletFactoryCallback callback,
				       gpointer                   user_data)
{
	return _nexaris_panel_applet_factory_main_internal (factory_id, FALSE, applet_type,
						    callback, user_data);
}

/**
 * nexaris_panel_applet_set_background_widget:
 * @applet: a #PanelApplet.
 * @widget: a #GtkWidget.
 *
 * Configure #PanelApplet to automatically draw the background of the applet on
 * @widget. It is generally enough to call this function with @applet as
 * @widget.
 *
 * Deprecated: 3.20: Do not use this API. Since 3.20 this function does nothing.
 **/

void
nexaris_panel_applet_set_background_widget (NexarisPanelApplet *applet,
				    GtkWidget   *widget)
{
}

guint32
nexaris_panel_applet_get_xid (NexarisPanelApplet *applet)
{
	/* Out-of-process applets are not supported with GTK4 */
	return 0;
}

const gchar *
nexaris_panel_applet_get_object_path (NexarisPanelApplet *applet)
{
	NexarisPanelAppletPrivate *priv;

	priv = nexaris_panel_applet_get_instance_private (applet);

	return priv->object_path;
}

G_MODULE_EXPORT GtkWidget *
nexaris_panel_applet_get_applet_widget (const gchar *factory_id,
                                guint        uid)
{
	GtkWidget *widget;

	widget = nexaris_panel_applet_factory_get_applet_widget (factory_id, uid);
	if (!widget) {
		return NULL;
	}

	nexaris_panel_applet_setup (Nexaris_PANEL_APPLET (widget));

	return widget;
}
