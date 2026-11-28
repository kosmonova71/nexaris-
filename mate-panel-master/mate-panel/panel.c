/* Mate panel: Initialization routines
 * (C) 1997,1998,1999,2000 the Free Software Foundation
 * (C) 2000 Eazel, Inc.
 * Copyright (C) 2012-2021 MATE Developers
 *
 * Authors: Federico Mena
 *          Miguel de Icaza
 *          George Lebl
 */

#include <config.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include <glib/gi18n.h>
#include <gio/gio.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#ifdef HAVE_X11
#include <gdk/x11/gdkx.h> /* for GTK_IS_SOCKET */
#endif

#include <libpanel-util/panel-glib.h>
#include <libpanel-util/panel-gtk.h>

#include "panel.h"

#include "applet.h"
#include "drawer.h"
#include "button-widget.h"
#include "launcher.h"
#include "panel-context-menu.h"
#include "panel-util.h"
#include "panel-config-global.h"
#include "panel-profile.h"
#include "panel-applet-frame.h"
#include "panel-action-button.h"
#include "panel-menu-bar.h"
#include "panel-separator.h"
#include "panel-toplevel.h"
#include "panel-menu-button.h"
#include "panel-globals.h"
#include "panel-lockdown.h"
#include "panel-icon-names.h"

/*we call this recursively*/
static void orient_change_foreach(GtkWidget *w, gpointer data);
static void foreach_child (GtkWidget *widget, GFunc func, gpointer data);

void
orientation_change (AppletInfo  *info,
		    PanelWidget *panel)
{
	PanelOrientation orientation;

	orientation = panel_widget_get_applet_orientation (panel);

	switch (info->type) {
	case PANEL_OBJECT_APPLET:
		mate_panel_applet_frame_change_orientation (
				MATE_PANEL_APPLET_FRAME (info->widget), orientation);
		break;
	case PANEL_OBJECT_MENU:
	case PANEL_OBJECT_LAUNCHER:
	case PANEL_OBJECT_ACTION:
		button_widget_set_orientation (BUTTON_WIDGET (info->widget), orientation);
		break;
	case PANEL_OBJECT_MENU_BAR:
		panel_menu_bar_set_orientation (PANEL_MENU_BAR (info->widget), orientation);
		break;
	case PANEL_OBJECT_DRAWER: {
		Drawer      *drawer = info->data;
		PanelWidget *panel_widget;

		panel_widget = panel_toplevel_get_panel_widget (drawer->toplevel);

		button_widget_set_orientation (BUTTON_WIDGET (info->widget), orientation);

		gtk_widget_queue_resize (GTK_WIDGET (drawer->toplevel));
		foreach_child (GTK_WIDGET (panel_widget),
			       (GFunc) orient_change_foreach,
			       panel_widget);
		}
		break;
	case PANEL_OBJECT_SEPARATOR:
		panel_separator_set_orientation (PANEL_SEPARATOR (info->widget),
						 orientation);
		break;
	default:
		break;
	}
}

static void
foreach_child (GtkWidget *widget, GFunc func, gpointer data)
{
	GtkWidget *child;

	for (child = gtk_widget_get_first_child (widget);
	     child != NULL;
	     child = gtk_widget_get_next_sibling (child))
		func (child, data);
}

static void
orient_change_foreach(GtkWidget *w, gpointer data)
{
	AppletInfo *info = g_object_get_data (G_OBJECT (w), "applet_info");
	PanelWidget *panel = data;

	orientation_change(info,panel);
}

static void
panel_orient_change (GtkWidget *widget, gpointer data)
{
	foreach_child(widget, (GFunc) orient_change_foreach, widget);
}

/*we call this recursively*/
static void size_change_foreach(GtkWidget *w, gpointer data);

void
size_change (AppletInfo  *info,
	     PanelWidget *panel)
{
	if (info->type == PANEL_OBJECT_APPLET)
		mate_panel_applet_frame_change_size (
			MATE_PANEL_APPLET_FRAME (info->widget), panel->sz);
}

static void
size_change_foreach(GtkWidget *w, gpointer data)
{
	AppletInfo *info = g_object_get_data (G_OBJECT (w), "applet_info");
	PanelWidget *panel = data;

	size_change(info,panel);
}

static void
panel_size_change (GtkWidget *widget, gpointer data)
{
	foreach_child(widget, (GFunc) size_change_foreach, widget);
}

void
back_change (AppletInfo  *info,
	     PanelWidget *panel)
{
	switch (info->type) {
	case PANEL_OBJECT_APPLET:
		mate_panel_applet_frame_change_background (
		MATE_PANEL_APPLET_FRAME (info->widget), panel->toplevel->background.type);
		break;
	case PANEL_OBJECT_MENU_BAR:
		panel_menu_bar_change_background (PANEL_MENU_BAR (info->widget));
		break;
	case PANEL_OBJECT_SEPARATOR:
		panel_separator_change_background (PANEL_SEPARATOR (info->widget));
		break;
	default:
		break;
	}
}

static void
back_change_foreach (GtkWidget   *widget,
		     PanelWidget *panel)
{
	AppletInfo *info;

	info = g_object_get_data (G_OBJECT (widget), "applet_info");

	back_change (info, panel);
}

static void
panel_back_change (GtkWidget *widget, gpointer data)
{
	foreach_child (widget, (GFunc) back_change_foreach, widget);

#ifdef FIXME_FOR_NEW_CONFIG
	/*update the configuration box if it is displayed*/
	update_config_back(PANEL_WIDGET(widget));
#endif /* FIXME_FOR_NEW_CONFIG */
}

static void
mate_panel_applet_added(GtkWidget *widget, GtkWidget *applet, gpointer data)
{
	AppletInfo    *info;

	info = g_object_get_data (G_OBJECT (applet), "applet_info");

	orientation_change(info,PANEL_WIDGET(widget));
	size_change(info,PANEL_WIDGET(widget));
	back_change(info,PANEL_WIDGET(widget));
}

static void
mate_panel_applet_removed(GtkWidget *widget, GtkWidget *applet, gpointer data)
{
	PanelToplevel *toplevel;
	AppletInfo    *info;

	toplevel = PANEL_WIDGET (widget)->toplevel;
	info = g_object_get_data (G_OBJECT (applet), "applet_info");

	if (info->type == PANEL_OBJECT_DRAWER) {
		Drawer *drawer = info->data;

		if (drawer->toplevel)
			panel_toplevel_queue_auto_hide (toplevel);
	}
}

static void
panel_recreate_context_menu (PanelData *pd)
{
	if (pd->menu)
		g_object_unref (pd->menu);
	pd->menu = NULL;
}

static void
panel_destroy (PanelToplevel *toplevel,
	       PanelData     *pd)
{
	panel_lockdown_notify_remove (G_CALLBACK (panel_recreate_context_menu),
				      pd);

	if (pd->menu)
		g_object_unref (pd->menu);
	pd->menu = NULL;

	pd->panel = NULL;

	if (pd->deactivate_idle != 0)
		g_source_remove (pd->deactivate_idle);
	pd->deactivate_idle = 0;

	g_object_set_data (G_OBJECT (toplevel), "PanelData", NULL);

	panel_list = g_slist_remove (panel_list, pd);
	g_free (pd);
}

static void
mate_panel_applet_move(PanelWidget *panel, GtkWidget *widget, gpointer data)
{
	AppletInfo *info;

	info = g_object_get_data (G_OBJECT (widget), "applet_info");

	g_return_if_fail (info);

	mate_panel_applet_save_position (info, info->id, FALSE);
}

static gboolean
can_set_background_image (PanelToplevel *toplevel,
                          const gchar   *uri,
                          gchar        **filename)
{
	gchar *image;

	if (! panel_profile_background_key_is_writable (toplevel, "type") ||
	    ! panel_profile_background_key_is_writable (toplevel, "image"))
		return FALSE;

	image = g_filename_from_uri (uri, NULL, NULL);
	if (! image)
		return FALSE;

	if (filename)
		*filename = image;
	else
		g_free (image);

	return TRUE;
}

static gboolean
set_background_image_from_uri (PanelToplevel *toplevel,
			       const char    *uri)
{
	char *image;

	if (! can_set_background_image (toplevel, uri, &image))
		return FALSE;

	panel_profile_set_background_image (toplevel, image);
	panel_profile_set_background_type (toplevel, PANEL_BACK_IMAGE);

	g_free (image);

	return FALSE;
}

static gboolean
set_background_color (PanelToplevel *toplevel,
		      guint16       *dropped,
		      gint          length)
{
	GdkRGBA color;

	if (!dropped)
		return FALSE;

	if ( ! panel_profile_background_key_is_writable (toplevel, "color") ||
	     ! panel_profile_background_key_is_writable (toplevel, "type"))
		return FALSE;

	const gdouble scale = 1.0 / 65535.0;
	color.red   = dropped[0] * scale;
	color.green = dropped[1] * scale;
	color.blue  = dropped[2] * scale;
	color.alpha = (length > 3) ? dropped[3] * scale : 1.0;

	panel_profile_set_background_color (toplevel, &color);
	panel_profile_set_background_type (toplevel, PANEL_BACK_COLOR);

	return TRUE;
}

static gboolean
drop_url (PanelWidget *panel,
	  int          position,
	  const char  *url)
{
	enum {
		NETSCAPE_URL_URL,
		NETSCAPE_URL_NAME
	};
	char **netscape_url;
	char  *name;
	char  *comment;

	g_return_val_if_fail (url != NULL, FALSE);

	if (!panel_profile_id_lists_are_writable ())
		return FALSE;

	netscape_url = g_strsplit (url, "\n", 2);
	if (!netscape_url ||
	    PANEL_GLIB_STR_EMPTY (netscape_url[NETSCAPE_URL_URL])) {
		g_strfreev (netscape_url);
		return FALSE;
	}

	comment = g_strdup_printf (_("Open URL: %s"),
				   netscape_url[NETSCAPE_URL_URL]);

	if (PANEL_GLIB_STR_EMPTY (netscape_url[NETSCAPE_URL_NAME]))
		name = netscape_url[NETSCAPE_URL_URL];
	else
		name = netscape_url[NETSCAPE_URL_NAME];

	panel_launcher_create_from_info (panel->toplevel, position, FALSE,
					 netscape_url[NETSCAPE_URL_URL],
					 name, comment, PANEL_ICON_REMOTE);

	g_free (comment);
	g_strfreev (netscape_url);

	return TRUE;
}

static gboolean
drop_menu (PanelWidget *panel,
	   int          position,
	   const char  *menu_filename,
	   const char  *menu_path)
{
	if (!panel_profile_id_lists_are_writable ())
		return FALSE;

	return panel_menu_button_create (panel->toplevel,
					 position,
					 menu_filename,
					 menu_path,
					 menu_path != NULL,
					 NULL);

}

static gboolean
drop_uri (PanelWidget *panel,
	  int          position,
	  const char  *uri,
	  const char  *fallback_icon)
{
	char  *name;
	char  *comment;
	char  *buf;
	char  *icon;
	GFile *file;

	if (!panel_profile_id_lists_are_writable ())
		return FALSE;

	name = panel_util_get_label_for_uri (uri);
	icon = panel_util_get_icon_for_uri (uri);
	if (!icon)
		icon = g_strdup (fallback_icon);

	/* FIXME: we might get icons like "folder-music" that might not exist in
	 * the icon theme. This would usually be okay if we could use fallback
	 * icons (and get "folder" this way). However, this is not possible for
	 * launchers: this could be an application that uses an icon named
	 * folder-magic-app, for which we don't want fallbacks. We just want to
	 * go to hicolor. */

	file = g_file_new_for_uri (uri);
	buf = g_file_get_parse_name (file);
	g_object_unref (file);
	/* Translators: %s is a URI */
	comment = g_strdup_printf (_("Open '%s'"), buf);
	g_free (buf);

	panel_launcher_create_from_info (panel->toplevel, position, FALSE,
					 uri, name, comment, icon);

	g_free (name);
	g_free (comment);
	g_free (icon);

	return TRUE;
}

static gboolean
drop_caja_desktop_uri (PanelWidget *panel,
			   int          pos,
			   const char  *uri)
{
	gboolean    success;
	const char *id;
	const char *basename;

	if (g_ascii_strncasecmp (uri, "x-caja-desktop:///",
				 strlen ("x-caja-desktop:///")) != 0)
			return FALSE;

	success = TRUE;
	id = panel_profile_get_toplevel_id (panel->toplevel);
	basename = uri + strlen ("x-caja-desktop:///");

	if (strncmp (basename, "trash", strlen ("trash")) == 0)
		mate_panel_applet_frame_create (panel->toplevel, pos,
					   "OAFIID:MATE_Panel_TrashApplet");
	else if (strncmp (basename, "home", strlen ("home")) == 0)
		panel_launcher_create_with_id (id, pos,
					       "caja-home.desktop");
	else if (strncmp (basename, "computer", strlen ("computer")) == 0)
		panel_launcher_create_with_id (id, pos,
					       "caja-computer.desktop");
	else if (strncmp (basename, "network", strlen ("network")) == 0)
		panel_launcher_create_with_id (id, pos,
					       "caja-scheme.desktop");
	else
		success = FALSE;

	return success;
}

enum {
	RESPONSE_SET_BACKGROUND,
	RESPONSE_CREATE_LAUNCHER
};

static void
image_drop_dialog_response (GtkWidget   *dialog,
                            int          response,
                            PanelWidget *panel)
{
	if (response == RESPONSE_SET_BACKGROUND) {
		const gchar *uri = g_object_get_data (G_OBJECT (dialog), "uri");

		set_background_image_from_uri (panel->toplevel, uri);
	} else if (response == RESPONSE_CREATE_LAUNCHER) {
		const gchar *uri = g_object_get_data (G_OBJECT (dialog), "uri");
		gint pos = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (dialog), "pos"));

		drop_uri (panel, pos, uri, PANEL_ICON_UNKNOWN);
	}

	panel_toplevel_pop_autohide_disabler (panel->toplevel);
	gtk_window_destroy (GTK_WINDOW (dialog));
}

static gboolean
image_drop_dialog_close_request (GtkWindow     *window,
				 gpointer       user_data)
{
	panel_toplevel_pop_autohide_disabler (PANEL_TOPLEVEL (user_data));
	return FALSE;
}

static GtkWidget *
image_drop_dialog (PanelToplevel *toplevel,
                   const gchar   *uri)
{
	GtkWidget *dialog;
	GFile *file;
	GFileInfo *info;
	gchar *display_name;
	gchar *secondary_p1;
	const gchar *secondary_p2;

	file = g_file_new_for_uri (uri);
	info = g_file_query_info (file, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME,
	                          G_FILE_QUERY_INFO_NONE, NULL, NULL);
	if (info) {
		display_name = g_strdup (g_file_info_get_display_name (info));
		g_object_unref (info);
	} else {
		display_name = g_file_get_basename (file);
	}
	g_object_unref (file);

	dialog = panel_message_dialog_new (
			GTK_WINDOW (toplevel),
			GTK_MESSAGE_QUESTION,
			_("You dropped an image on the panel, what do you want to do?"));

	secondary_p1 = g_strdup_printf (_("You dropped the image \"%s\" on the panel."),
	                                display_name);
	if (panel_profile_id_lists_are_writable ())
		secondary_p2 = _("Do you want to create a launcher for it or "
		                 "use it as the panel's background?");
	else
		secondary_p2 = _("Do you want to use it as the panel's background?");

	{
		char *secondary = g_strconcat (secondary_p1, " ", secondary_p2, NULL);
		panel_message_dialog_set_secondary_text (dialog, secondary);
		g_free (secondary);
	}

	g_free (secondary_p1);
	g_free (display_name);

	panel_dialog_add_button (PANEL_DIALOG (dialog),
	                         _("_Cancel"), "process-stop",
	                         GTK_RESPONSE_CANCEL);
	if (panel_profile_id_lists_are_writable ()) {
		panel_dialog_add_button (PANEL_DIALOG (dialog),
		                         _("Create _Launcher"), "mate-panel-launcher",
		                         RESPONSE_CREATE_LAUNCHER);
	}
	panel_dialog_add_button (PANEL_DIALOG (dialog),
	                         _("Set _Background Image"), "background",
	                         RESPONSE_SET_BACKGROUND);

	panel_dialog_set_default_response (PANEL_DIALOG (dialog), GTK_RESPONSE_CANCEL);

	g_signal_connect (dialog, "close-request",
	                  G_CALLBACK (image_drop_dialog_close_request),
	                  toplevel);

	panel_toplevel_push_autohide_disabler (toplevel);

	return dialog;
}

static gboolean
ask_about_image_drop (PanelWidget *panel,
                      int          pos,
                      const char  *uri)
{
	GtkWidget *dialog;

	/* if it's not possible to set the background image, add a launcher */
	if (! can_set_background_image (panel->toplevel, uri, NULL))
		return drop_uri (panel, pos, uri, PANEL_ICON_UNKNOWN);

	dialog = image_drop_dialog (panel->toplevel, uri);

	g_object_set_data (G_OBJECT (dialog), "pos", GINT_TO_POINTER (pos));
	g_object_set_data_full (G_OBJECT (dialog), "uri", g_strdup (uri), g_free);

	g_signal_connect (dialog, "response",
	                  G_CALLBACK (image_drop_dialog_response), panel);

	gtk_window_present (GTK_WINDOW (dialog));

	return TRUE;
}

static gboolean
drop_urilist (PanelWidget *panel,
	      int          pos,
	      char        *urilist)
{
	char     **uris;
	guint      n_uris;
	gboolean   success;
	int        i;

	uris = g_uri_list_extract_uris (urilist);
	n_uris = g_strv_length (uris);

	success = TRUE;
	for (i = 0; uris[i]; i++) {
		GFile      *file;
		GFileInfo  *info;
		const char *uri;

		uri = uris[i];

		if (g_ascii_strncasecmp (uri, "http:", strlen ("http:")) == 0 ||
		    g_ascii_strncasecmp (uri, "https:", strlen ("https:")) == 0 ||
		    g_ascii_strncasecmp (uri, "ftp:", strlen ("ftp:")) == 0 ||
		    g_ascii_strncasecmp (uri, "gopher:", strlen ("gopher:")) == 0 ||
		    g_ascii_strncasecmp (uri, "ghelp:", strlen ("ghelp:")) == 0 ||
		    g_ascii_strncasecmp (uri, "help:", strlen ("help:")) == 0 ||
		    g_ascii_strncasecmp (uri, "man:", strlen ("man:")) == 0 ||
		    g_ascii_strncasecmp (uri, "info:", strlen ("info:")) == 0) {
			/* FIXME: probably do this only on link,
			 * in fact, on link always set up a link,
			 * on copy do all the other stuff.  Or something. */
			if ( ! drop_url (panel, pos, uri))
				success = FALSE;
			continue;
		}

		if (g_ascii_strncasecmp (uri, "x-caja-desktop:",
					 strlen ("x-caja-desktop:")) == 0) {
			success = drop_caja_desktop_uri (panel, pos, uri);
			continue;
		}

		file = g_file_new_for_uri (uri);
		info = g_file_query_info (file,
					  "standard::type,"
					  "standard::content-type,"
					  "access::can-execute",
					  G_FILE_QUERY_INFO_NONE,
					  NULL, NULL);

		if (info) {
			const char *mime;
			GFileType   type;
			gboolean    can_exec;

			mime = g_file_info_get_content_type (info);
			type = g_file_info_get_file_type (info);
			can_exec = g_file_info_get_attribute_boolean (info,
								      G_FILE_ATTRIBUTE_ACCESS_CAN_EXECUTE);

			if (n_uris == 1 &&
			    mime && g_str_has_prefix (mime, "image")) {
				if (! ask_about_image_drop (panel, pos, uri))
					success = FALSE;
			} else if (mime &&
				   (!strcmp (mime, "application/x-mate-app-info") ||
				    !strcmp (mime, "application/x-desktop") ||
				    !strcmp (mime, "application/x-kde-app-info"))) {
				if (panel_profile_id_lists_are_writable ())
					panel_launcher_create (panel->toplevel, pos, uri);
				else
					success = FALSE;
			} else if (type != G_FILE_TYPE_DIRECTORY && can_exec) {
				char *filename;

				filename = g_file_get_path (file);

				if (panel_profile_id_lists_are_writable ())
					/* executable and local, so add a
					 * launcher with it */
					ask_about_launcher (filename, panel,
							    pos, TRUE);
				else
					success = FALSE;
				g_free (filename);
			} else {
				if (!drop_uri (panel, pos, uri,
					       PANEL_ICON_UNKNOWN))
					success = FALSE;
			}
		} else {
			if (!drop_uri (panel, pos, uri, PANEL_ICON_UNKNOWN))
				success = FALSE;
		}

		g_clear_object (&info);
		g_object_unref (file);
	}

	g_strfreev (uris);

	return success;
}

static gboolean
drop_internal_icon (PanelWidget *panel,
		    int          pos,
		    const char  *icon_name,
		    int          action)
{
	Launcher *old_launcher = NULL;

	if (!icon_name)
		return FALSE;

	if (!panel_profile_id_lists_are_writable ())
		return FALSE;

	if (action == GDK_ACTION_MOVE)
		old_launcher = find_launcher (icon_name);

	if (!panel_launcher_create_copy (panel->toplevel, pos, icon_name))
		return FALSE;

	if (old_launcher && old_launcher->button) {
		if (old_launcher->prop_dialog)
			launcher_properties_destroy (old_launcher);
		panel_profile_delete_object (old_launcher->info);
	}

	return TRUE;
}

static gboolean
move_applet (PanelWidget *panel, int pos, int applet_index)
{
	GSList     *applet_list;
	AppletInfo *info;
	GtkWidget  *parent;

	applet_list = mate_panel_applet_list_applets ();

	info = g_slist_nth_data (applet_list, applet_index);

	if ( ! mate_panel_applet_can_freely_move (info))
		return FALSE;

	if (pos < 0)
		pos = 0;

	parent = gtk_widget_get_parent (info->widget);

	if (info->widget != NULL &&
	    parent != NULL &&
	    PANEL_IS_WIDGET (parent)) {
		GSList *forb;
		forb = g_object_get_data (G_OBJECT (info->widget),
					  MATE_PANEL_APPLET_FORBIDDEN_PANELS);
		if ( ! g_slist_find (forb, panel))
			panel_widget_reparent (PANEL_WIDGET (parent),
					       panel,
					       info->widget,
					       pos);
	}

	return TRUE;
}

static gboolean
drop_internal_applet (PanelWidget *panel, int pos, const char *applet_type,
		      int action)
{
	int applet_index = -1;
	gboolean remove_applet = FALSE;
	gboolean success = FALSE;

	if (applet_type == NULL)
		return FALSE;

	if (sscanf (applet_type, "MENU:%d", &applet_index) == 1 ||
	    sscanf (applet_type, "DRAWER:%d", &applet_index) == 1) {
		if (action != GDK_ACTION_MOVE)
			g_warning ("Only MOVE supported for menus/drawers");
		success = move_applet (panel, pos, applet_index);

	} else if (strncmp (applet_type, "MENU:", strlen ("MENU:")) == 0) {
		const char *menu;
		const char *menu_path;

		menu = &applet_type[strlen ("MENU:")];
		menu_path = strchr (menu, '/');

		if (!menu_path) {
			if (strncmp (menu, "MAIN", strlen ("MAIN")) == 0)
				success = drop_menu (panel, pos, NULL, NULL);
			else
				success = drop_menu (panel, pos, menu, NULL);
		} else {
			char *menu_filename;

			menu_filename = g_strndup (menu, menu_path - menu);
			menu_path++;
			success = drop_menu (panel, pos,
					     menu_filename, menu_path);
			g_free (menu_filename);
		}

	} else if (!strcmp (applet_type, "DRAWER:NEW")) {
		if (panel_profile_id_lists_are_writable ()) {
			panel_drawer_create (panel->toplevel, pos, NULL, FALSE, NULL);
			success = TRUE;
		} else {
			success = FALSE;
		}

	} else if (!strncmp (applet_type, "ACTION:", strlen ("ACTION:"))) {
		if (panel_profile_id_lists_are_writable ()) {
			remove_applet = panel_action_button_load_from_drag (
							panel->toplevel,
							pos,
							applet_type,
							&applet_index);
			success = TRUE;
		} else {
			success = FALSE;
		}

	} else if (!strcmp (applet_type, "MENUBAR:NEW")) {
		if (panel_profile_id_lists_are_writable ()) {
			panel_menu_bar_create (panel->toplevel, pos);
			success = TRUE;
		} else {
			success = FALSE;
		}

	} else if (!strcmp(applet_type,"SEPARATOR:NEW")) {
		if (panel_profile_id_lists_are_writable ()) {
			panel_separator_create (panel->toplevel, pos);
			success = TRUE;
		} else {
			success = FALSE;
		}

	} else if (!strcmp(applet_type,"LAUNCHER:ASK")) {
		if (panel_profile_id_lists_are_writable ()) {
			ask_about_launcher (NULL, panel, pos, TRUE);
			success = TRUE;
		} else {
			success = FALSE;
		}
	}

	if (remove_applet &&
	    action == GDK_ACTION_MOVE) {
		AppletInfo *info;
		GSList     *applet_list;

		applet_list = mate_panel_applet_list_applets ();

		info = g_slist_nth_data (applet_list, applet_index);

		if (info)
			panel_profile_delete_object (info);
	}

	return success;
}

/* GTK4 drag and drop.
 *
 * GtkDropTarget/GtkDragSource negotiate GTypes, not arbitrary X atoms,
 * so the former custom targets are carried as strings with an
 * internal prefix.  External drops of files arrive as
 * GDK_TYPE_FILE_LIST; single links arrive as G_TYPE_STRING.
 * Custom atoms that only external GTK3 apps produced
 * (application/x-color, property/bgimage, x-special/...) can no
 * longer be negotiated and are effectively dropped. */

#define PANEL_DND_INTERNAL_PREFIX "mate-panel-dnd\n"

enum {
	TARGET_URL,
	TARGET_NETSCAPE_URL,
	TARGET_DIRECTORY,
	TARGET_COLOR,
	TARGET_APPLET,
	TARGET_APPLET_INTERNAL,
	TARGET_ICON_INTERNAL,
	TARGET_BGIMAGE,
	TARGET_BACKGROUND_RESET
};

/* Maps the token used in internal drag payloads to TARGET_*. */
static const struct {
	const char *token;
	guint       info;
} dnd_internal_types[] = {
	{ "directory",         TARGET_DIRECTORY         },
	{ "color",             TARGET_COLOR             },
	{ "applet-iid",        TARGET_APPLET             },
	{ "applet-internal",   TARGET_APPLET_INTERNAL    },
	{ "icon-internal",     TARGET_ICON_INTERNAL      },
	{ "bgimage",           TARGET_BGIMAGE            },
	{ "reset-background",  TARGET_BACKGROUND_RESET   },
};

char *
panel_dnd_pack_internal (const char *type,
			 const char *data)
{
	return g_strdup_printf (PANEL_DND_INTERNAL_PREFIX "%s\n%s",
				type, data ? data : "");
}

/* Returns the decoded payload (malloc'd) and sets *ret_info to the
 * TARGET_* value, or G_MAXUINT if the value is not a panel drop. */
static char *
panel_dnd_unpack (GValue *value, guint *ret_info)
{
	if (G_VALUE_HOLDS (value, GDK_TYPE_FILE_LIST)) {
		GdkFileList *files = g_value_get_object (value);
		GSList      *l;
		GString     *uris = g_string_new (NULL);

		for (l = gdk_file_list_get_files (files); l; l = l->next) {
			char *uri = g_file_get_uri (l->data);

			if (uris->len)
				g_string_append (uris, "\r\n");
			g_string_append (uris, uri);
			g_free (uri);
		}

		*ret_info = TARGET_URL;
		return g_string_free (uris, FALSE);
	}

	if (G_VALUE_HOLDS (value, G_TYPE_STRING)) {
		const char *str = g_value_get_string (value);
		const char *p;

		if (g_str_has_prefix (str, PANEL_DND_INTERNAL_PREFIX)) {
			p = str + strlen (PANEL_DND_INTERNAL_PREFIX);
			for (guint i = 0; i < G_N_ELEMENTS (dnd_internal_types); i++) {
				gsize len = strlen (dnd_internal_types[i].token);

				if (g_str_has_prefix (p, dnd_internal_types[i].token) &&
				    p[len] == '\n') {
					*ret_info = dnd_internal_types[i].info;
					return g_strdup (p + len + 1);
				}
			}
			*ret_info = G_MAXUINT;
			return NULL;
		}

		/* plain string: single URL (former _NETSCAPE_URL/x-url/*) */
		*ret_info = TARGET_NETSCAPE_URL;
		return g_strdup (str);
	}

	*ret_info = G_MAXUINT;
	return NULL;
}

static GdkContentFormats *
panel_drop_formats (void)
{
	static GdkContentFormats *formats = NULL;

	if (!formats) {
		const char *mime_types[] = {
			"text/uri-list",
			"text/plain",
			"_NETSCAPE_URL",
			"x-url/http",
			"x-url/ftp",
		};

		formats = gdk_content_formats_new (mime_types,
						   G_N_ELEMENTS (mime_types));
	}

	return formats;
}

gboolean
panel_dnd_formats_accepted (GdkDrop *drop)
{
	GdkContentFormats *formats;

	g_return_val_if_fail (GDK_IS_DROP (drop), FALSE);

	formats = gdk_drop_get_formats (drop);

	/* accept file lists and strings; anything else cannot be
	 * represented by GTK4 drop values anyway */
	return gdk_content_formats_contain_gtype (formats, GDK_TYPE_FILE_LIST) ||
	       gdk_content_formats_contain_gtype (formats, G_TYPE_STRING);
}

gboolean
panel_check_drop_forbidden (PanelWidget *panel,
			    GdkDrop     *drop,
			    guint        info,
			    guint        time_)
{
	GdkDrag *drag;

	if (!panel)
		return FALSE;

	if (panel_lockdown_get_locked_down ())
		return FALSE;

	if (info == TARGET_APPLET_INTERNAL) {
		GtkWidget *source_widget = NULL;

		drag = gdk_drop_get_drag (drop);
		if (drag)
			source_widget = g_object_get_data (G_OBJECT (drag),
							  "panel-source-widget");

		if (BUTTON_IS_WIDGET (source_widget)) {
			GSList *forb;

			forb = g_object_get_data (G_OBJECT (source_widget),
						  MATE_PANEL_APPLET_FORBIDDEN_PANELS);

			if (g_slist_find (forb, panel))
				return FALSE;
		}
	}

	return TRUE;
}

void
panel_receive_dnd_data (PanelWidget *panel,
			guint        info,
			int          pos,
			const char  *data,
			gsize        data_len,
			GdkDrop     *drop,
			guint        time_)
{
	gboolean success = FALSE;

	if (panel_lockdown_get_locked_down ()) {
		gdk_drop_finish (drop, FALSE);
		return;
	}

	switch (info) {
	case TARGET_URL:
		success = drop_urilist (panel, pos, (char *)data);
		break;
	case TARGET_NETSCAPE_URL:
		success = drop_url (panel, pos, (char *)data);
		break;
	case TARGET_COLOR:
		/* application/x-color was a raw guint16[4] payload and
		 * cannot be negotiated by GTK4; unreachable for now */
		break;
	case TARGET_BGIMAGE:
		success = set_background_image_from_uri (panel->toplevel, (char *) data);
		break;
	case TARGET_BACKGROUND_RESET:
		if (panel_profile_background_key_is_writable (panel->toplevel, "type")) {
			panel_profile_set_background_type (panel->toplevel, PANEL_BACK_NONE);
			success = TRUE;
		} else {
			success = FALSE;
		}
		break;
	case TARGET_DIRECTORY:
		success = drop_uri (panel, pos, (char *)data,
				    PANEL_ICON_FOLDER);
		break;
	case TARGET_APPLET:
		if (!data || data_len == 0) {
			gdk_drop_finish (drop, FALSE);
			return;
		}
		if (panel_profile_id_lists_are_writable ()) {
			mate_panel_applet_frame_create (panel->toplevel, pos, (char *) data);
			success = TRUE;
		} else {
			success = FALSE;
		}
		break;
	case TARGET_APPLET_INTERNAL:
		success = drop_internal_applet (panel, pos, (char *)data,
						gdk_drag_get_selected_action (gdk_drop_get_drag (drop)));
		break;
	case TARGET_ICON_INTERNAL:
		success = drop_internal_icon (panel, pos, (char *)data,
					      gdk_drag_get_selected_action (gdk_drop_get_drag (drop)));
		break;
	default:
		gdk_drop_finish (drop, FALSE);
		return;
	}

	gdk_drop_finish (drop, success);
}

static gboolean
panel_toplevel_drop_enter (GtkDropTarget *target,
			   gdouble         x,
			   gdouble         y,
			   GdkDrop        *drop)
{
	PanelToplevel *toplevel;
	PanelWidget   *panel_widget;

	toplevel = PANEL_TOPLEVEL (gtk_widget_get_ancestor (GTK_WIDGET (target),
							    GTK_TYPE_WINDOW));
	if (!toplevel)
		return FALSE;

	if (!panel_dnd_formats_accepted (drop))
		return FALSE;

	panel_widget = panel_toplevel_get_panel_widget (toplevel);
	if (!panel_check_drop_forbidden (panel_widget, drop, G_MAXUINT, 0))
		return FALSE;

	panel_toplevel_unhide (toplevel);

	return TRUE;
}

static void
panel_toplevel_drop_leave (GtkDropTarget *target)
{
	PanelToplevel *toplevel;

	toplevel = PANEL_TOPLEVEL (gtk_widget_get_ancestor (GTK_WIDGET (target),
							    GTK_TYPE_WINDOW));
	if (toplevel)
		panel_toplevel_queue_auto_hide (toplevel);
}

static gboolean
panel_toplevel_drop (GtkDropTarget *target,
		     gdouble         x,
		     gdouble         y,
		     GValue         *value,
		     GdkDrop        *drop)
{
	PanelToplevel *toplevel;
	PanelWidget   *panel_widget;
	guint          info = G_MAXUINT;
	char          *data;
	int            pos;

	toplevel = PANEL_TOPLEVEL (gtk_widget_get_ancestor (GTK_WIDGET (target),
							    GTK_TYPE_WINDOW));
	if (!toplevel)
		return FALSE;

	data = panel_dnd_unpack (value, &info);
	if (!data || info == G_MAXUINT)
		return FALSE;

	panel_widget = panel_toplevel_get_panel_widget (toplevel);

	if (!panel_check_drop_forbidden (panel_widget, drop, info, 0)) {
		g_free (data);
		return FALSE;
	}

	pos = panel_widget_get_cursorloc (panel_widget);

	/*
	 * -1 passed to mate_panel_applet_register will turn on
	 * the insert_at_pos flag for panel_widget_add_full,
	 * which will not place it after the first applet.
	 */
	if (pos < 0)
		pos = -1;
	else if (pos > panel_widget->size)
		pos = panel_widget->size;

	panel_receive_dnd_data (panel_widget, info, pos, data,
				strlen (data), drop, 0);

	g_free (data);

	return TRUE;
}

static void
panel_widget_setup(PanelWidget *panel)
{
	g_signal_connect (panel, "applet-added",
			  G_CALLBACK(mate_panel_applet_added),
			  NULL);
	g_signal_connect (panel, "applet-removed",
			  G_CALLBACK(mate_panel_applet_removed),
			  NULL);
	g_signal_connect (panel, "applet-move",
			  G_CALLBACK(mate_panel_applet_move),
			  NULL);
	g_signal_connect (panel, "back-change",
			  G_CALLBACK (panel_back_change),
			  NULL);
	g_signal_connect (panel, "size-change",
			  G_CALLBACK (panel_size_change),
			  NULL);
}

PanelData *
panel_setup (PanelToplevel *toplevel)
{
	PanelWidget *panel_widget;
	PanelData   *pd;
	GtkDropTarget *drop_target;

	g_return_val_if_fail (PANEL_IS_TOPLEVEL (toplevel), NULL);

	panel_widget = panel_toplevel_get_panel_widget (toplevel);

	pd = g_new0 (PanelData,1);
	pd->menu = NULL;
	pd->panel = GTK_WIDGET (toplevel);
	pd->insertion_pos = -1;
	pd->deactivate_idle = 0;

	panel_list = g_slist_append (panel_list, pd);

	g_object_set_data (G_OBJECT (toplevel), "PanelData", pd);

	panel_lockdown_notify_add (G_CALLBACK (panel_recreate_context_menu),
				   pd);

	panel_widget_setup (panel_widget);

	drop_target = gtk_drop_target_new (GDK_TYPE_FILE_LIST,
					   GDK_ACTION_COPY | GDK_ACTION_MOVE);
	gtk_drop_target_set_preload (drop_target, TRUE);
	g_signal_connect (drop_target, "enter",
			  G_CALLBACK (panel_toplevel_drop_enter), NULL);
	g_signal_connect (drop_target, "leave",
			  G_CALLBACK (panel_toplevel_drop_leave), NULL);
	g_signal_connect (drop_target, "drop",
			  G_CALLBACK (panel_toplevel_drop), NULL);
	gtk_widget_add_controller (GTK_WIDGET (toplevel),
				    GTK_EVENT_CONTROLLER (drop_target));

	g_signal_connect (toplevel, "destroy", G_CALLBACK (panel_destroy), pd);

	return pd;
}

GdkDisplay *
panel_screen_from_panel_widget (PanelWidget *panel)
{
	g_return_val_if_fail (PANEL_IS_WIDGET (panel), NULL);
	g_return_val_if_fail (PANEL_IS_TOPLEVEL (panel->toplevel), NULL);

	return gtk_widget_get_display (GTK_WIDGET (panel->toplevel));
}

static void
panel_delete_without_query (PanelToplevel *toplevel)
{
	PanelWidget *panel_widget;

	panel_widget = panel_toplevel_get_panel_widget (toplevel);

	if (panel_toplevel_get_is_attached (toplevel) &&
	    panel_widget->master_widget) {
		AppletInfo *info;

		info = g_object_get_data (G_OBJECT (panel_widget->master_widget),
					  "applet_info");

		panel_profile_delete_object (info);
	} else
		panel_profile_delete_toplevel (toplevel);
}

static void
panel_deletion_response (GtkWidget     *dialog,
			 int            response,
			 PanelToplevel *toplevel)
{
	if (response == GTK_RESPONSE_OK) {
		panel_push_window_busy (GTK_WIDGET (dialog));
		panel_delete_without_query (toplevel);
		panel_pop_window_busy (GTK_WIDGET (dialog));
	}

	panel_toplevel_pop_autohide_disabler (toplevel);
	g_object_set_data (G_OBJECT (toplevel), "panel-delete-dialog", NULL);
	gtk_window_destroy (GTK_WINDOW (dialog));
}

static gboolean
panel_deletion_close_request (GtkWindow     *window,
			      gpointer       user_data)
{
	PanelToplevel *toplevel = PANEL_TOPLEVEL (user_data);

	panel_toplevel_pop_autohide_disabler (toplevel);
	g_object_set_data (G_OBJECT (toplevel), "panel-delete-dialog", NULL);
	return FALSE;
}

GtkWidget *
panel_deletion_dialog (PanelToplevel *toplevel)
{

	GtkWidget *dialog;
	char *text1;
	char *text2;

	if (panel_toplevel_get_is_attached (toplevel)) {
		text1 = _("Delete this drawer?");
		text2 = _("When a drawer is deleted, the drawer and its\n"
			 "settings are lost.");
	} else {
		text1 = _("Delete this panel?");
		text2 = _("When a panel is deleted, the panel and its\n"
			 "settings are lost.");
	}

	dialog = panel_message_dialog_new (
			GTK_WINDOW (toplevel),
			GTK_MESSAGE_WARNING,
			text1);

	panel_message_dialog_set_secondary_text (dialog, text2);

	panel_dialog_add_button (PANEL_DIALOG (dialog),
				 _("_Cancel"), "process-stop",
				 GTK_RESPONSE_CANCEL);

	panel_dialog_add_button (PANEL_DIALOG (dialog),
				 _("_Delete"), "edit-delete",
				 GTK_RESPONSE_OK);

	panel_dialog_set_default_response (PANEL_DIALOG (dialog), GTK_RESPONSE_CANCEL);

	g_signal_connect (dialog, "close-request",
	                  G_CALLBACK (panel_deletion_close_request),
	                  toplevel);

	g_object_set_data (G_OBJECT (toplevel), "panel-delete-dialog", dialog);
	panel_toplevel_push_autohide_disabler (toplevel);

	return dialog;
}

static void
panel_query_deletion (PanelToplevel *toplevel)
{
	GtkWidget *dialog;

	dialog = g_object_get_data (G_OBJECT (toplevel), "panel-delete-dialog");

	if (dialog) {
		gtk_window_present (GTK_WINDOW (dialog));
		return;
	}

	dialog = panel_deletion_dialog (toplevel);

	g_signal_connect (dialog, "response",
			  G_CALLBACK (panel_deletion_response),
			  toplevel);

	g_signal_connect_object (toplevel, "destroy",
				 G_CALLBACK (gtk_window_destroy),
				 dialog,
				 G_CONNECT_SWAPPED);

	gtk_window_present (GTK_WINDOW (dialog));
}

void
panel_delete (PanelToplevel *toplevel)
{
	PanelWidget *panel_widget;

	panel_widget = panel_toplevel_get_panel_widget (toplevel);

	if (!panel_global_config_get_confirm_panel_remove () ||
	    !g_list_length (panel_widget->applet_list)) {
		panel_delete_without_query (toplevel);
		return;
	}

	panel_query_deletion (toplevel);
}
