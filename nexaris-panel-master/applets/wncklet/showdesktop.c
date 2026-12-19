/* -*- mode: C; c-file-style: "linux" -*- */
/* "Show desktop" panel applet */

/*
 * Copyright (C) 2002 Red Hat, Inc.
 * Developed by Havoc Pennington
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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n.h>

#include <gtk/gtk.h>

#ifdef HAVE_X11
#include <gdk/x11/gdkx.h>
#define WNCK_I_KNOW_THIS_IS_UNSTABLE
#include <libwnck/libwnck.h>
#endif

#ifndef HAVE_X11
#ifdef HAVE_GTK4
#include <gdk/wayland/gdkwayland.h>
#else
#include <gdk/gdkwayland.h>
#endif
#endif

#include "nexaris-panel-compat.h"
#include "nexaris-panel-dialog.h"
#include "wncklet.h"
#include "showdesktop.h"

#include <string.h>

#ifdef WNCKLET_HAVE_WAYLAND
#ifdef HAVE_GTK4
#include <gdk/wayland/gdkwayland.h>
#else
#include <gdk/gdkwayland.h>
#endif
#include <libxfce4windowing/libxfce4windowing.h>
#endif
#define TIMEOUT_ACTIVATE_SECONDS 1
#define SHOW_DESKTOP_ICON "user-desktop"

typedef struct {
	/* widgets */
	GtkWidget* applet;
	GtkWidget* button;
	GtkWidget* image;

	GtkOrientation orient;
	int size;

#ifdef HAVE_X11
	WnckHandle* wnck_handle;
	WnckScreen* wnck_screen;
#endif
#ifdef WNCKLET_HAVE_WAYLAND
	XfwScreen* xfw_screen;
#endif

	guint showing_desktop: 1;

	GtkIconTheme* icon_theme;
} ShowDesktopData;

static void display_help_dialog(GSimpleAction* action, GVariant* param, ShowDesktopData* sdd);
static void display_about_dialog(GSimpleAction* action, GVariant* param, ShowDesktopData* sdd);
static void applet_change_size(NexarisPanelApplet* applet, guint size, ShowDesktopData* sdd);

static void update_icon(ShowDesktopData* sdd);
static void update_button_state(ShowDesktopData* sdd);
static void update_button_display(ShowDesktopData* sdd);

static void theme_changed_callback(GtkIconTheme* icon_theme, ShowDesktopData* sdd);

static void button_toggled_callback(GtkWidget* button, ShowDesktopData* sdd);
static void show_desktop_state_changed (ShowDesktopData* sdd);
#ifdef HAVE_X11
static void show_desktop_changed_callback(WnckScreen* screen, ShowDesktopData* sdd);
#endif
#ifdef WNCKLET_HAVE_WAYLAND
static void wayland_show_desktop_changed(XfwScreen* screen, GParamSpec* pspec, ShowDesktopData* sdd);
#endif

/* this is when the panel orientation changes */

static void applet_change_orient(NexarisPanelApplet* applet, NexarisPanelAppletOrient orient, ShowDesktopData* sdd)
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

	if (new_orient == sdd->orient)
		return;

	sdd->orient = new_orient;

	update_icon (sdd);
}

/* this is when the panel size changes */
static void applet_change_size(NexarisPanelApplet* applet, guint size, ShowDesktopData* sdd)
{
	if (sdd->size == (int) size)
		return;

	sdd->size = size;

	update_icon(sdd);
}

static void update_icon(ShowDesktopData* sdd)
{
	GtkStyleContext *context;
	GtkBorder        padding;
	int icon_size, icon_scale;
	int thickness = 0;

	if (!sdd->icon_theme)
		return;

	context = panel_widget_get_style_context (sdd->button);
	panel_style_context_get_padding (context, &padding);

	switch (sdd->orient) {
	case GTK_ORIENTATION_HORIZONTAL:
		thickness = padding.top + padding.bottom;
		break;
	case GTK_ORIENTATION_VERTICAL:
		thickness = padding.left + padding.right;
		break;
	}

	icon_scale = gtk_widget_get_scale_factor (sdd->button);
	icon_size = sdd->size * icon_scale - thickness;

	if (icon_size < 22)
		icon_size = 16;
	else if (icon_size < 24)
		icon_size = 22;
	else if (icon_size < 32)
		icon_size = 24;
	else if (icon_size < 48)
		icon_size = 32;
	else if (icon_size < 64)
		icon_size = 48;
	else if (icon_size < 128)
		icon_size = 64;

	{
		GtkIconPaintable *paintable;

		paintable = gtk_icon_theme_lookup_icon (sdd->icon_theme,
		                                      SHOW_DESKTOP_ICON, NULL, -1,
		                                      icon_scale, GTK_TEXT_DIR_NONE,
		                                      GTK_ICON_LOOKUP_FORCE_SYMBOLIC);
		if (paintable == NULL)
		{
			g_printerr(_("Failed to load %s\n"), SHOW_DESKTOP_ICON);
			gtk_image_set_from_icon_name (GTK_IMAGE (sdd->image), "image-missing");
			gtk_image_set_pixel_size (GTK_IMAGE (sdd->image), 16);
			return;
		}

		gtk_image_set_from_paintable (GTK_IMAGE (sdd->image),
		                            GDK_PAINTABLE (paintable));
		gtk_image_set_pixel_size (GTK_IMAGE (sdd->image), icon_size / icon_scale);
		g_object_unref (paintable);
	}


}



/* This updates things that should be consistent with the button's appearance,
 * and update_button_state updates the button appearance itself
 */
static void update_button_display(ShowDesktopData* sdd)
{
	const char* tip;

	if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(sdd->button)))
	{
		tip = _("Click here to restore hidden windows.");
	}
	else
	{
		tip = _("Click here to hide all windows and show the desktop.");
	}

	gtk_widget_set_tooltip_text(sdd->button, tip);
}

static void update_button_state(ShowDesktopData* sdd)
{
	if (sdd->showing_desktop)
	{
		g_signal_handlers_block_by_func(G_OBJECT(sdd->button), G_CALLBACK(button_toggled_callback), sdd);
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(sdd->button), TRUE);
		g_signal_handlers_unblock_by_func(G_OBJECT(sdd->button), G_CALLBACK(button_toggled_callback), sdd);
	}
	else
	{
		g_signal_handlers_block_by_func(G_OBJECT(sdd->button), G_CALLBACK(button_toggled_callback), sdd);
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(sdd->button), FALSE);
		g_signal_handlers_unblock_by_func(G_OBJECT(sdd->button), G_CALLBACK(button_toggled_callback), sdd);
	}

	update_button_display (sdd);
}

static void applet_destroyed(GtkWidget* applet, ShowDesktopData* sdd)
{
	#ifdef HAVE_X11
	if (sdd->wnck_screen != NULL)
	{
		g_signal_handlers_disconnect_by_func(sdd->wnck_screen, show_desktop_changed_callback, sdd);
		sdd->wnck_screen = NULL;
	}
#endif

#ifdef WNCKLET_HAVE_WAYLAND
	if (sdd->xfw_screen != NULL)
	{
		g_signal_handlers_disconnect_by_func(sdd->xfw_screen, wayland_show_desktop_changed, sdd);
		g_object_unref (sdd->xfw_screen);
		sdd->xfw_screen = NULL;
	}
#endif

	if (sdd->icon_theme != NULL)
	{
		g_signal_handlers_disconnect_by_func(sdd->icon_theme, theme_changed_callback, sdd);
		sdd->icon_theme = NULL;
	}

#ifdef HAVE_X11
	g_clear_object(&sdd->wnck_handle);
#endif

	g_free (sdd);
}

static void show_desktop_applet_realized(NexarisPanelApplet* applet, gpointer data)
{
	ShowDesktopData* sdd;

	sdd = (ShowDesktopData*) data;

	if (sdd->icon_theme != NULL)
		g_signal_handlers_disconnect_by_func(sdd->icon_theme, theme_changed_callback, sdd);

#ifdef HAVE_X11
	if (sdd->wnck_screen != NULL)
		g_signal_handlers_disconnect_by_func(sdd->wnck_screen, show_desktop_changed_callback, sdd);

	sdd->wnck_screen = NULL;
#endif

#ifdef HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
	{
		sdd->wnck_screen = wncklet_get_screen (sdd->wnck_handle, sdd->applet);
		if (sdd->wnck_screen != NULL)
			wncklet_connect_while_alive (sdd->wnck_screen,
			                             "showing_desktop_changed",
			                             G_CALLBACK (show_desktop_changed_callback),
			                             sdd,
			                             sdd->applet);
		else
			g_warning ("Could not get WnckScreen!");
	}
#endif /* HAVE_X11 */
#ifdef WNCKLET_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ()))
	{
		/* realize can fire more than once; drop the previous
		 * connection before taking a new screen reference. */
		if (sdd->xfw_screen != NULL)
		{
			g_signal_handlers_disconnect_by_func (sdd->xfw_screen,
			                                      wayland_show_desktop_changed,
			                                      sdd);
			g_object_unref (sdd->xfw_screen);
			sdd->xfw_screen = NULL;
		}
		XfwScreen* xfw_screen = xfw_screen_get_default ();
		if (xfw_screen != NULL)
		{
			g_signal_connect (G_OBJECT (xfw_screen), "notify::show-desktop",
			                  G_CALLBACK (wayland_show_desktop_changed),
			                  sdd);
			sdd->xfw_screen = xfw_screen;
		}
		else
			g_warning ("Could not get XfwScreen!");
	}
#endif
	show_desktop_state_changed (sdd);

	sdd->icon_theme = gtk_icon_theme_get_for_display (gtk_widget_get_display (sdd->applet));
	wncklet_connect_while_alive(sdd->icon_theme, "changed", G_CALLBACK(theme_changed_callback), sdd, sdd->applet);

	update_icon (sdd);
}

static void theme_changed_callback(GtkIconTheme* icon_theme, ShowDesktopData* sdd)
{
	update_icon (sdd);
}

gboolean show_desktop_applet_fill(NexarisPanelApplet* applet)
{
	ShowDesktopData* sdd;
	GSimpleActionGroup *actions;
	GSimpleAction *action;
	GMenu *menu;
	GtkCssProvider *provider;

	nexaris_panel_applet_set_flags(applet, Nexaris_PANEL_APPLET_EXPAND_MINOR);

	sdd = g_new0(ShowDesktopData, 1);

	sdd->applet = GTK_WIDGET(applet);

	sdd->image = gtk_image_new();

	switch (nexaris_panel_applet_get_orient(applet))
	{
		case Nexaris_PANEL_APPLET_ORIENT_LEFT:
		case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
			sdd->orient = GTK_ORIENTATION_VERTICAL;
			break;
		case Nexaris_PANEL_APPLET_ORIENT_UP:
		case Nexaris_PANEL_APPLET_ORIENT_DOWN:
		default:
			sdd->orient = GTK_ORIENTATION_HORIZONTAL;
			break;
	}

	sdd->size = nexaris_panel_applet_get_size(Nexaris_PANEL_APPLET(sdd->applet));

#ifdef HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
	{
		sdd->wnck_handle = wnck_handle_new(WNCK_CLIENT_TYPE_PAGER);
	}
#endif

	g_signal_connect (sdd->applet, "realize",
	                  G_CALLBACK (show_desktop_applet_realized),
	                  sdd);

	sdd->button = gtk_toggle_button_new ();

	gtk_widget_set_name (sdd->button, "showdesktop-button");
    provider = gtk_css_provider_new ();
	gtk_css_provider_load_from_string (provider,
					 "#showdesktop-button {\n"
                     "border-width: 0px; \n" /*a border here causes GTK warnings */
					 " padding: 0px;\n"
					 " margin: 0px; }");

	gtk_style_context_add_provider_for_display (gtk_widget_get_display (sdd->button),
					GTK_STYLE_PROVIDER (provider),
					GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
					g_object_unref (provider);

	gtk_accessible_update_property (GTK_ACCESSIBLE (sdd->button),
	                                GTK_ACCESSIBLE_PROPERTY_LABEL,
	                                _("Show Desktop Button"), -1);

	g_signal_connect (sdd->button, "toggled",
	                  G_CALLBACK (button_toggled_callback),
	                  sdd);

	gtk_button_set_child (GTK_BUTTON (sdd->button), sdd->image);
	gtk_widget_set_parent (sdd->button, sdd->applet);

	g_signal_connect (sdd->applet, "change-size",
	                  G_CALLBACK (applet_change_size),
	                  sdd);

	/* FIXME: Update this comment. */
	/* we have to bind change_orient before we do applet_widget_add
	   since we need to get an initial change_orient signal to set our
	   initial oriantation, and we get that during the _add call */
	g_signal_connect (sdd->applet, "change-orient",
	                  G_CALLBACK (applet_change_orient),
	                  sdd);

	actions = g_simple_action_group_new ();

	action = g_simple_action_new ("help", NULL);
	g_signal_connect (action, "activate",
	                  G_CALLBACK (display_help_dialog), sdd);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	action = g_simple_action_new ("about", NULL);
	g_signal_connect (action, "activate",
	                  G_CALLBACK (display_about_dialog), sdd);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	gtk_widget_insert_action_group (GTK_WIDGET (sdd->applet), "showdesktop", G_ACTION_GROUP (actions));

	menu = g_menu_new ();
	g_menu_append (menu, _("_Help"), "showdesktop.help");
	g_menu_append (menu, _("_About"), "showdesktop.about");
	nexaris_panel_applet_setup_menu (Nexaris_PANEL_APPLET (sdd->applet), G_MENU_MODEL (menu));
	g_object_unref (menu);
	g_object_unref (actions);

	g_signal_connect (sdd->applet, "destroy",
	                  G_CALLBACK (applet_destroyed),
	                  sdd);

	gtk_widget_set_visible (sdd->button, TRUE);
	gtk_widget_set_visible (sdd->image, TRUE);

	return TRUE;
}

static void display_help_dialog(GSimpleAction* action, GVariant* param, ShowDesktopData* sdd)
{
	wncklet_display_help(sdd->applet, "nexaris-user-guide", "gospanel-564", SHOW_DESKTOP_ICON);
}

static void display_about_dialog(GSimpleAction* action, GVariant* param, ShowDesktopData* sdd)
{
	static const gchar* authors[] = {
		"Perberos <perberos@gmail.com>",
		"Steve Zesch <stevezesch2@gmail.com>",
		"Stefano Karapetsas <stefano@karapetsas.com>",
		"Havoc Pennington <hp@redhat.com>",
		NULL
	};
	static const char* documenters[] = {
		"Sun GNOME Documentation Team <gdocteam@sun.com>",
		NULL
	};

	GtkWidget *about = g_object_new (GTK_TYPE_ABOUT_DIALOG,
		"program-name", _("Show Desktop Button"),
		"title", _("About Show Desktop Button"),
		"authors", authors,
		"comments", _("This button lets you hide all windows and show the desktop."),
		"copyright", _("Copyright \xc2\xa9 2002 Red Hat, Inc.\n"
		               "Copyright \xc2\xa9 2011 Perberos\n"
                               "Copyright \xc2\xa9 2012-2021 Nexaris developers"),
		"documenters", documenters,
		"icon-name", SHOW_DESKTOP_ICON,
		"logo-icon-name", SHOW_DESKTOP_ICON,
		"translator-credits", _("translator-credits"),
		"version", VERSION,
		"website", PACKAGE_URL,
		NULL);

	g_signal_connect_swapped (about, "response",
	                          G_CALLBACK (gtk_window_destroy), about);
	gtk_window_present (GTK_WINDOW (about));
}

static void button_toggled_callback(GtkWidget* button, ShowDesktopData* sdd)
{
	gboolean can_show_desktop;

#ifdef HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
	{
		can_show_desktop = panel_x11_screen_supports_net_wm_hint(panel_x11_display_get_screen(gtk_widget_get_display(button)),
								       "_NET_SHOWING_DESKTOP");
	}
	else
#endif /* HAVE_X11 */
#ifdef WNCKLET_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ()))
	{
		can_show_desktop = sdd->xfw_screen != NULL;
		if (can_show_desktop)
			xfw_screen_set_show_desktop_async (sdd->xfw_screen,
			                             gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (button)),
			                             NULL, NULL, NULL);
	}
	else
#endif /* WNCKLET_HAVE_WAYLAND */
	{ /* not using X11 or wayland */
		can_show_desktop = FALSE;
	}

	if (!can_show_desktop)
	{
		static GtkWidget* dialog = NULL;

		if (dialog)
		{
			gtk_window_present(GTK_WINDOW(dialog));
			return;
		}

		dialog = nexaris_panel_message_dialog_new(NULL,
						GTK_MESSAGE_ERROR,
						_("Your window manager does not support the show desktop button, or you are not running a window manager."));
		nexaris_panel_dialog_add_button (Nexaris_PANEL_DIALOG (dialog), _("_Close"), NULL,
					      GTK_RESPONSE_CLOSE);

		g_object_add_weak_pointer(G_OBJECT(dialog), (gpointer) &dialog);

		g_signal_connect (dialog, "response",
		                  G_CALLBACK(gtk_window_destroy),
		                  NULL);

		gtk_window_set_resizable(GTK_WINDOW(dialog), FALSE);
		gtk_window_set_display(GTK_WINDOW(dialog), gtk_widget_get_display(button));
		gtk_window_present(GTK_WINDOW(dialog));

		return;
	}

#ifdef HAVE_X11
	if (sdd->wnck_screen != NULL)
		wnck_screen_toggle_showing_desktop(sdd->wnck_screen, gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)));
#endif /* HAVE_X11 */


	update_button_display (sdd);
}

static void
show_desktop_state_changed (ShowDesktopData* sdd)
{
	sdd->showing_desktop = FALSE;

#ifdef HAVE_X11
	if (sdd->wnck_screen != NULL)
		sdd->showing_desktop = (wnck_screen_get_showing_desktop(sdd->wnck_screen) != FALSE);
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (sdd->xfw_screen != NULL)
		sdd->showing_desktop = xfw_screen_get_show_desktop (sdd->xfw_screen);
#endif /* WNCKLET_HAVE_WAYLAND */

	update_button_state (sdd);
}

#ifdef HAVE_X11
static void show_desktop_changed_callback(WnckScreen* screen, ShowDesktopData* sdd)
{
	show_desktop_state_changed (sdd);
}
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
static void wayland_show_desktop_changed(XfwScreen* screen, GParamSpec* pspec, ShowDesktopData* sdd)
{
	show_desktop_state_changed (sdd);
}
#endif /* WNCKLET_HAVE_WAYLAND */
