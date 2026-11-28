/* window-menu.c: Window Selector applet
 *
 * Copyright (C) 2003 Sun Microsystems, Inc.
 * Copyright (C) 2001 Free Software Foundation, Inc.
 * Copyright (C) 2000 Helix Code, Inc.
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
 * Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Authors:
 *      Mark McLoughlin <mark@skynet.ie>
 *      George Lebl <jirka@5z.com>
 *      Jacob Berkman <jacob@helixcode.com>
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <string.h>
#include <mate-panel-applet.h>

#include <glib/gi18n.h>
#include <gdk/gdkkeysyms.h>

#ifdef HAVE_X11
#include <gdk/x11/gdkx.h>
#define WNCK_I_KNOW_THIS_IS_UNSTABLE
#include <libwnck/libwnck.h>
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
#ifdef HAVE_GTK4
#include <gdk/wayland/gdkwayland.h>
#else
#include <gdk/gdkwayland.h>
#endif
#include "wayland-window-menu.h"
#endif /* WNCKLET_HAVE_WAYLAND */

#ifndef HAVE_X11
#define GDK_IS_X11_DISPLAY(object)        !(G_TYPE_CHECK_INSTANCE_TYPE ((object), GDK_TYPE_WAYLAND_DISPLAY))
#endif

#include "wncklet.h"
#include "window-menu.h"

#define WINDOW_MENU_ICON "mate-panel-window-menu"

typedef struct {
	GtkWidget* applet;
	GtkWidget* selector;
#ifdef HAVE_X11
	WnckHandle* wnck_handle;
#endif
	int size;
	MatePanelAppletOrient orient;
} WindowMenu;

static void window_menu_help(GSimpleAction* action, GVariant* param, WindowMenu* window_menu)
{
	wncklet_display_help(window_menu->applet, "mate-user-guide", "panel-windowselector", WINDOW_MENU_ICON);
}

static void window_menu_about(GSimpleAction* action, GVariant* param, WindowMenu* window_menu)
{
	static const char* authors[] = {
		"Perberos <perberos@gmail.com>",
		"Steve Zesch <stevezesch2@gmail.com>",
		"Stefano Karapetsas <stefano@karapetsas.com>",
		"Mark McLoughlin <mark@skynet.ie>",
		"George Lebl <jirka@5z.com>",
		"Jacob Berkman <jacob@helixcode.com>",
		NULL
	};

	const char* documenters[] = {
		"Sun GNOME Documentation Team <gdocteam@sun.com>",
		NULL
	};

	GtkWidget *about = g_object_new (GTK_TYPE_ABOUT_DIALOG,
		"program-name", _("Window Selector"),
		"title", _("About Window Selector"),
		"authors", authors,
		"comments", _("The Window Selector shows a list of all windows in a menu and lets you browse them."),
		"copyright", _("Copyright \xc2\xa9 2000 Helix Code, Inc.\n"
		               "Copyright \xc2\xa9 2001 Free Software Foundation, Inc.\n"
		               "Copyright \xc2\xa9 2003 Sun Microsystems, Inc.\n"
		               "Copyright \xc2\xa9 2011 Perberos\n"
		               "Copyright \xc2\xa9 2012-2021 MATE developers"),
		"documenters", documenters,
		"icon-name", WINDOW_MENU_ICON,
		"logo-icon-name", WINDOW_MENU_ICON,
		"translator-credits", _("translator-credits"),
		"version", VERSION,
		"website", PACKAGE_URL,
		NULL);

	g_signal_connect_swapped (about, "response",
	                          G_CALLBACK (gtk_window_destroy), about);
	gtk_window_present (GTK_WINDOW (about));
}



static void window_menu_destroy(GtkWidget* widget, WindowMenu* window_menu)
{
#ifdef HAVE_X11
	g_clear_object(&window_menu->wnck_handle);
#endif
	g_free(window_menu);
}

gboolean window_menu_applet_fill(MatePanelApplet* applet)
{
	WindowMenu* window_menu;
	GSimpleActionGroup *actions;
	GSimpleAction *action;
	GMenu *menu;

	window_menu = g_new0(WindowMenu, 1);

	window_menu->applet = GTK_WIDGET(applet);
	gtk_widget_set_name (window_menu->applet, "window-menu-applet-button");
	gtk_widget_set_tooltip_text(window_menu->applet, _("Window Selector"));

	mate_panel_applet_set_flags(applet, MATE_PANEL_APPLET_EXPAND_MINOR);
	window_menu->size = mate_panel_applet_get_size(applet);
	window_menu->orient = mate_panel_applet_get_orient(applet);

	g_signal_connect(window_menu->applet, "destroy", G_CALLBACK(window_menu_destroy), window_menu);

	actions = g_simple_action_group_new ();

	action = g_simple_action_new ("help", NULL);
	g_signal_connect (action, "activate",
	                  G_CALLBACK (window_menu_help), window_menu);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	action = g_simple_action_new ("about", NULL);
	g_signal_connect (action, "activate",
	                  G_CALLBACK (window_menu_about), window_menu);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	gtk_widget_insert_action_group (GTK_WIDGET (window_menu->applet), "windowmenu", G_ACTION_GROUP (actions));

	menu = g_menu_new ();
	g_menu_append (menu, _("_Help"), "windowmenu.help");
	g_menu_append (menu, _("_About"), "windowmenu.about");
	mate_panel_applet_setup_menu (MATE_PANEL_APPLET (window_menu->applet), G_MENU_MODEL (menu));
	g_object_unref (menu);
	g_object_unref (actions);

#ifdef HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
	{
		window_menu->wnck_handle = wnck_handle_new(WNCK_CLIENT_TYPE_PAGER);
		window_menu->selector = wnck_selector_new_with_handle(window_menu->wnck_handle);
	}
	else
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ()))
	{
		window_menu->selector = wayland_window_menu_new ();
	}
	else
#endif /* WNCKLET_HAVE_WAYLAND */

	{
		window_menu->selector = gtk_label_new ("[Window menu not supported on this platform]");
	}

	gtk_widget_set_parent (window_menu->selector, window_menu->applet);

	gtk_widget_set_visible (window_menu->applet, TRUE);
	gtk_widget_set_visible (window_menu->selector, TRUE);

	return TRUE;
}
