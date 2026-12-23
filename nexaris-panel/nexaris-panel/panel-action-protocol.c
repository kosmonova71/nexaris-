/*
 * panel-action-protocol.c: _Nexaris_PANEL_ACTION protocol impl.
 *
 * Copyright (C) 2003 Sun Microsystems, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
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
 *
 * Authors:
 *	Mark McLoughlin <mark@skynet.ie>
 */

#include <config.h>

#include "panel-action-protocol.h"
#include "nexaris-panel-compat.h"

#include <gdk/gdk.h>
#include <gio/gio.h>

#include "menu.h"
#include "applet.h"
#include "panel-globals.h"
#include "panel-shell.h"
#include "panel-toplevel.h"
#include "panel-util.h"
#include "panel-force-quit.h"
#include "panel-run-dialog.h"
#include "panel-menu-button.h"
#include "panel-menu-bar.h"

/* The X11 _Nexaris_PANEL_ACTION/_GNOME_PANEL_ACTION ClientMessage protocol
 * cannot work under GTK4 (gdk_window_add_filter()/GdkXEvent are gone),
 * so the panel actions are exported over D-Bus on the org.nexaris.Panel
 * name instead.  Clients can invoke them with e.g.:
 *
 *   gdbus call --session --dest org.nexaris.Panel \
 *     --object-path /org/nexaris/Panel/Actions \
 *     --method org.nexaris.Panel.Actions1.RunDialog
 */

static void
panel_action_protocol_main_menu (GdkDisplay *display,
				 guint32     activate_time)
{
	PanelWidget *panel_widget;
	GtkWidget   *menu;
	AppletInfo  *info;
	GdkGravity   widget_anchor = GDK_GRAVITY_SOUTH_WEST;
	GdkGravity   menu_anchor    = GDK_GRAVITY_NORTH_WEST;

	info = nexaris_panel_applet_get_by_type (PANEL_OBJECT_MENU_BAR, display);
	if (info) {
		panel_menu_bar_popup_menu (PANEL_MENU_BAR (info->widget),
					   activate_time);
		return;
	}

	info = nexaris_panel_applet_get_by_type (PANEL_OBJECT_MENU, display);
	if (info &&
	    !panel_menu_button_get_use_menu_path (
		PANEL_MENU_BUTTON (info->widget))) {
		panel_menu_button_popup_menu (PANEL_MENU_BUTTON (info->widget),
					      1, activate_time);
		return;
	}

	panel_widget = panels->data;
	if (panel_widget == NULL)
		return;

	/* No menu applet: fall back to a standalone main-menu popover
	 * anchored to the panel, like the GTK3 gtk_menu_popup fallback. */
	switch (panel_toplevel_get_orientation (panel_widget->toplevel)) {
	case PANEL_ORIENTATION_TOP:
		widget_anchor = GDK_GRAVITY_SOUTH_WEST;
		menu_anchor   = GDK_GRAVITY_NORTH_WEST;
		break;
	case PANEL_ORIENTATION_BOTTOM:
		widget_anchor = GDK_GRAVITY_NORTH_WEST;
		menu_anchor   = GDK_GRAVITY_SOUTH_WEST;
		break;
	case PANEL_ORIENTATION_LEFT:
		widget_anchor = GDK_GRAVITY_EAST;
		menu_anchor   = GDK_GRAVITY_NORTH_EAST;
		break;
	case PANEL_ORIENTATION_RIGHT:
		widget_anchor = GDK_GRAVITY_WEST;
		menu_anchor   = GDK_GRAVITY_NORTH_WEST;
		break;
	default:
		break;
	}

	menu = create_main_menu (panel_widget);

	panel_toplevel_push_autohide_disabler (panel_widget->toplevel);

	panel_menu_popup_at_widget (menu, GTK_WIDGET (panel_widget),
				    widget_anchor, menu_anchor, NULL);
}

static void
panel_action_protocol_run_dialog (GdkDisplay *display,
				  guint32     activate_time)
{
	panel_run_dialog_present (display, activate_time);
}

static void
panel_action_protocol_kill_dialog (GdkDisplay *display,
				   guint32     activate_time)
{
	panel_force_quit (display, activate_time);
}

static void
panel_action_protocol_method_call (GDBusConnection       *connection,
				   const gchar          *sender,
				   const gchar          *object_path,
				   const gchar          *interface_name,
				   const gchar          *method_name,
				   GVariant             *parameters,
				   GDBusMethodInvocation *invocation,
				   gpointer               user_data)
{
	GdkDisplay *display = gdk_display_get_default ();

	if (g_strcmp0 (method_name, "MainMenu") == 0)
		panel_action_protocol_main_menu (display, 0);
	else if (g_strcmp0 (method_name, "RunDialog") == 0)
		panel_action_protocol_run_dialog (display, 0);
	else if (g_strcmp0 (method_name, "KillDialog") == 0)
		panel_action_protocol_kill_dialog (display, 0);
	else
	{
		g_dbus_method_invocation_return_error (
			invocation, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
			"Unknown method %s", method_name);
		return;
	}

	g_dbus_method_invocation_return_value (invocation, NULL);
}

void
panel_action_protocol_init (void)
{
	GDBusConnection   *connection;
	GDBusNodeInfo     *introspection;
	GDBusInterfaceInfo *interface_info;
	static const GDBusInterfaceVTable vtable = {
		.method_call = panel_action_protocol_method_call,
	};
	static const gchar introspection_xml[] =
		"<node>"
		"  <interface name='org.nexaris.Panel.Actions1'>"
		"    <method name='MainMenu'/>"
		"    <method name='RunDialog'/>"
		"    <method name='KillDialog'/>"
		"  </interface>"
		"</node>";

	connection = panel_shell_get_dbus_connection ();
	if (connection == NULL) {
		g_warning ("Panel D-Bus connection unavailable; "
			   "panel actions will not be remotely invocable");
		return;
	}

	introspection = g_dbus_node_info_new_for_xml (introspection_xml, NULL);
	if (introspection == NULL) {
		g_warning ("Failed to parse panel actions introspection XML");
		return;
	}

	interface_info = g_dbus_node_info_lookup_interface (
		introspection, "org.nexaris.Panel.Actions1");
	if (interface_info == NULL) {
		g_warning ("Failed to parse panel actions introspection XML");
		g_dbus_node_info_unref (introspection);
		return;
	}

	if (g_dbus_connection_register_object (connection,
						"/org/nexaris/Panel/Actions",
						interface_info,
						&vtable,
						NULL, NULL, NULL) == 0)
		g_warning ("Failed to register org.nexaris.Panel.Actions1");

	g_dbus_interface_info_unref (interface_info);
	g_dbus_node_info_unref (introspection);
}
