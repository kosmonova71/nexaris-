/*
 * Copyright (C) 1997 - 2000 The Free Software Foundation
 * Copyright (C) 2000 Helix Code, Inc.
 * Copyright (C) 2000 Eazel, Inc.
 * Copyright (C) 2004 Red Hat Inc.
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
 */

#include <config.h>

#include "menu.h"

#include <string.h>

#include <glib/gi18n.h>
#include <gio/gio.h>
#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_WAYLAND
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#endif
#include <libnexaris-desktop/nexaris-gsettings.h>
#include <libnexaris-desktop/nexaris-image-menu-item.h>
#include <nexarismenu-tree.h>

#include <libpanel-util/panel-keyfile.h>
#include <libpanel-util/panel-xdg.h>

#include "launcher.h"
#include "panel-util.h"
#include "panel.h"
#include "drawer.h"
#include "panel-config-global.h"
#include "panel-stock-icons.h"
#include "panel-action-button.h"
#include "panel-profile.h"
#include "panel-menu-button.h"
#include "panel-menu-items.h"
#include "panel-globals.h"
#include "panel-run-dialog.h"
#include "panel-lockdown.h"
#include "panel-icon-names.h"
#include "panel-schemas.h"

static GtkWidget *populate_menu_from_directory (GtkWidget          *menu,
						NexarisMenuTreeDirectory *directory);

static gboolean panel_menu_key_pressed (GtkEventControllerKey *controller,
					guint keyval, guint keycode,
					GdkModifierType state,
					GtkWidget *widget);

static inline gboolean desktop_is_home_dir(void)
{
	gboolean retval = FALSE;

	if (nexaris_gsettings_schema_exists (CAJA_PREFS_SCHEMA)) {
		GSettings *settings = g_settings_new (CAJA_PREFS_SCHEMA);
		retval = g_settings_get_boolean (settings, CAJA_PREFS_DESKTOP_IS_HOME_DIR_KEY);
		g_object_unref (settings);
	}

	return retval;
}

GtkWidget *
add_menu_separator (GtkWidget *menu)
{
	GtkWidget *menuitem;

	menuitem = panel_separator_menu_item_new ();
	gtk_widget_set_sensitive (menuitem, FALSE);
	gtk_widget_set_visible (menuitem, TRUE);
	panel_menu_shell_append (menu, menuitem);

	return menuitem;
}

static void
activate_app_def (GtkWidget      *menuitem,
		  NexarisMenuTreeEntry *entry)
{
	const char       *path;

	path = nexarismenu_tree_entry_get_desktop_file_path (entry);
	panel_menu_item_activate_desktop_file (menuitem, path);
}

PanelWidget *
menu_get_panel (GtkWidget *menu)
{
	PanelWidget *retval = NULL;
	GtkWidget   *cur;

	g_return_val_if_fail (menu != NULL, NULL);

	/* find the PanelMenu (GtkPopover) this widget belongs to */
	cur = GTK_IS_POPOVER (menu) ? menu : gtk_widget_get_ancestor (menu, GTK_TYPE_POPOVER);
	if (!cur) {
		g_warning ("Cannot find the PanelWidget associated with menu");
		return panels->data;
	}

	while (cur) {
		retval = g_object_get_data (G_OBJECT (cur), "menu_panel");
		if (retval)
			break;

		/* a popover's parent is the item/button it is attached to;
		 * continue at the enclosing popover, if any */
		{
			GtkWidget *p = gtk_widget_get_parent (cur);
			GtkWidget *next = NULL;

			if (p) {
				next = GTK_IS_POPOVER (p) ? p
					: gtk_widget_get_ancestor (p, GTK_TYPE_POPOVER);
			}
			if (!next) {
				GtkWidget *attach = panel_menu_get_attach_widget (cur);
				if (attach)
					next = gtk_widget_get_ancestor (attach, GTK_TYPE_POPOVER);
			}
			cur = next;
		}
	}

	if (retval && !PANEL_IS_WIDGET (retval)) {
		g_warning ("Invalid PanelWidget associated with menu");
		retval = NULL;
	}

	if (!retval) {
		g_warning ("Cannot find the PanelWidget associated with menu");
		retval = panels->data;
	}

	return retval;
}

static void
setup_menu_panel (GtkWidget *menu)
{
	PanelWidget *panel;

	panel = g_object_get_data (G_OBJECT (menu), "menu_panel");
	if (panel)
		return;

	panel = menu_get_panel (menu);
	g_object_set_data (G_OBJECT (menu), "menu_panel", panel);

	if (panel)
		panel_menu_set_screen (menu,
				       gtk_widget_get_display (GTK_WIDGET (panel)));
}

GdkDisplay *
menuitem_to_screen (GtkWidget *menuitem)
{
	PanelWidget *panel_widget;

	panel_widget = menu_get_panel (menuitem);

	return gtk_widget_get_display (GTK_WIDGET (panel_widget->toplevel));
}

GtkWidget *
panel_create_menu (void)
{
	GtkWidget       *retval;

	retval = panel_menu_new ();

	gtk_widget_set_name (retval, "nexaris-panel-main-menu");

	{
		GtkEventController *key = gtk_event_controller_key_new ();
		g_signal_connect (key, "key-pressed",
				  G_CALLBACK (panel_menu_key_pressed), retval);
		gtk_widget_add_controller (retval, key);
	}

	return retval;
}

GtkWidget *
create_empty_menu (void)
{
	GtkWidget *retval;

	retval = panel_create_menu ();

	g_signal_connect (retval, "show", G_CALLBACK (setup_menu_panel), NULL);

	return retval;
}

static void
add_app_to_panel (GtkWidget      *item,
		  NexarisMenuTreeEntry *entry)
{
	PanelWidget   *panel_widget;
	PanelToplevel *toplevel;
	PanelData     *pd;
	int            position;

	panel_widget = menu_get_panel (item);
	toplevel = panel_widget->toplevel;

	pd = g_object_get_data (G_OBJECT (toplevel), "PanelData");
	position = pd ?  pd->insertion_pos : -1;

	panel_launcher_create (toplevel,
			       position,
			       nexarismenu_tree_entry_get_desktop_file_path (entry));
}

static void
add_app_to_desktop (GtkWidget      *item,
		    NexarisMenuTreeEntry *entry)
{
	char       *source_uri;
	const char *source;
	char       *target_dir;
	char       *target_uri;
	char       *target;
	GError     *error;

	g_return_if_fail (entry != NULL);

	if (desktop_is_home_dir ()) {
		target_dir = g_build_filename (g_get_home_dir (), NULL);
	} else {
		target_dir = g_strdup (g_get_user_special_dir (G_USER_DIRECTORY_DESKTOP));
	}

	source = nexarismenu_tree_entry_get_desktop_file_path (entry);
	source_uri = g_filename_to_uri (source, NULL, NULL);

	target_uri = panel_make_unique_desktop_uri (target_dir, source_uri);
	g_free (target_dir);
	g_free (source_uri);

	g_return_if_fail (target_uri != NULL);

	target = g_filename_from_uri (target_uri, NULL, NULL);
	g_free (target_uri);

	error = NULL;
	panel_key_file_copy_and_mark_trusted (source, target, &error);

	g_free (target);

	if (error != NULL) {
		g_warning ("Problem while copying launcher to desktop: %s",
			   error->message);
		g_error_free (error);
	}
}

static void add_drawers_from_dir (NexarisMenuTreeDirectory *directory,
				  int                 pos,
				  const char         *toplevel_id);

static void
add_drawers_from_alias (NexarisMenuTreeAlias *alias,
			const char     *toplevel_id)
{
	gpointer item;

	switch (nexarismenu_tree_alias_get_aliased_item_type (alias)) {
	case NEXARIS_MENU_TREE_ITEM_DIRECTORY:
		item = nexarismenu_tree_alias_get_directory (alias);
		add_drawers_from_dir (item,
				      G_MAXINT/2,
				      toplevel_id);
		nexarismenu_tree_item_unref (item);
		break;

	case NEXARIS_MENU_TREE_ITEM_ENTRY:
		item = nexarismenu_tree_alias_get_aliased_entry (alias);
		panel_launcher_create_with_id (toplevel_id,
					       G_MAXINT/2,
					       nexarismenu_tree_entry_get_desktop_file_path (item));
		nexarismenu_tree_item_unref (item);
		break;

	default:
		break;
	}
}

static void
add_drawers_from_dir (NexarisMenuTreeDirectory *directory,
		      int                 pos,
		      const char         *toplevel_id)
{
	const char *name;
	GIcon *icon;
	char       *attached_toplevel_id;
	NexarisMenuTreeIter *iter;
	NexarisMenuTreeItemType type;

	name = nexarismenu_tree_directory_get_name (directory);
	icon = nexarismenu_tree_directory_get_icon (directory);

	attached_toplevel_id = panel_drawer_create_with_id (toplevel_id,
							    pos,
							    icon,
							    icon != NULL,
							    name);
	if (!attached_toplevel_id)
		return;

	iter = nexarismenu_tree_directory_iter (directory);
	while ((type = nexarismenu_tree_iter_next (iter)) != NEXARIS_MENU_TREE_ITEM_INVALID) {
		gpointer item;
		switch (type) {
			case NEXARIS_MENU_TREE_ITEM_ENTRY:
				item = nexarismenu_tree_iter_get_entry (iter);
				panel_launcher_create_with_id (attached_toplevel_id,
						G_MAXINT/2,
						nexarismenu_tree_entry_get_desktop_file_path (item));
				nexarismenu_tree_item_unref (item);
				break;

			case NEXARIS_MENU_TREE_ITEM_DIRECTORY:
				item = nexarismenu_tree_iter_get_directory (iter);
				add_drawers_from_dir (item,
						G_MAXINT/2,
						attached_toplevel_id);
				nexarismenu_tree_item_unref (item);
				break;

			case NEXARIS_MENU_TREE_ITEM_ALIAS:
				item = nexarismenu_tree_iter_get_alias (iter);
				add_drawers_from_alias (item, attached_toplevel_id);
				nexarismenu_tree_item_unref (item);
				break;
			default:
				break;
		}
	}
	nexarismenu_tree_iter_unref (iter);
	g_free (attached_toplevel_id);
}

static void
add_menudrawer_to_panel (GtkWidget      *menuitem,
			 NexarisMenuTreeEntry *entry)

{
	NexarisMenuTreeDirectory *directory;
	PanelWidget       *panel;
	PanelData         *pd;
	int                insertion_pos;

	directory = nexarismenu_tree_entry_get_parent (entry);

	panel = menu_get_panel (menuitem);

	pd = g_object_get_data (G_OBJECT (panel->toplevel), "PanelData");
	insertion_pos = pd ? pd->insertion_pos : -1;

	add_drawers_from_dir (directory,
			      insertion_pos,
			      panel_profile_get_toplevel_id (panel->toplevel));

	nexarismenu_tree_item_unref (directory);
}

static void
add_menu_to_panel (GtkWidget      *menuitem,
		   NexarisMenuTreeEntry *entry)
{
	NexarisMenuTreeDirectory *directory;
	NexarisMenuTree          *tree;
	PanelWidget        *panel;
	PanelData          *pd;
	int                 insertion_pos;
	char               *menu_path;
	const char         *menu_filename;

	directory = nexarismenu_tree_entry_get_parent (entry);
	if (!directory) {
		g_warning ("Cannot find the filename for the menu: no directory");
		return;
	}

	tree = nexarismenu_tree_directory_get_tree (directory);
	if (!tree) {
		nexarismenu_tree_item_unref (directory);
		g_warning ("Cannot find the filename for the menu: no tree");
		return;
	}

	menu_filename = nexarismenu_tree_get_canonical_menu_path (tree);
	g_object_unref (tree);
	if (!menu_filename) {
		nexarismenu_tree_item_unref (directory);
		g_warning ("Cannot find the filename for the menu: no filename");
		return;
	}

	panel = menu_get_panel (menuitem);

	pd = g_object_get_data (G_OBJECT (panel->toplevel), "PanelData");
	insertion_pos = pd ? pd->insertion_pos : -1;

	menu_path = nexarismenu_tree_directory_make_path (directory, NULL);

	panel_menu_button_create (panel->toplevel,
				  insertion_pos,
				  menu_filename,
				  menu_path,
				  TRUE,
				  nexarismenu_tree_directory_get_name (directory));

	g_free (menu_path);

	nexarismenu_tree_item_unref (directory);
}

static GtkWidget *
create_item_context_menu (GtkWidget   *item,
			  PanelWidget *panel_widget)
{
	NexarisMenuTreeEntry     *entry;
	NexarisMenuTreeDirectory *directory;
	NexarisMenuTree          *tree;
	GtkWidget          *menu;
	GtkWidget          *submenu;
	GtkWidget          *menuitem;
	const char         *menu_filename;
	gboolean            id_lists_writable;

	id_lists_writable = panel_profile_id_lists_are_writable ();

	entry = g_object_get_data (G_OBJECT (item), "panel-menu-tree-entry");
	if (!entry)
		return NULL;

	directory = nexarismenu_tree_entry_get_parent (entry);
	if (!directory)
		return NULL;

	tree = nexarismenu_tree_directory_get_tree (directory);
	nexarismenu_tree_item_unref (directory);
	if (!tree)
		return NULL;

	menu_filename = nexarismenu_tree_get_canonical_menu_path(tree);
	g_object_unref (tree);
	if (!menu_filename)
		return NULL;

	menu = create_empty_menu ();
	g_object_set_data (G_OBJECT (item), "panel-item-context-menu", menu);
	g_object_set_data (G_OBJECT (menu), "menu_panel", panel_widget);

	/* the context menu popover is parented to the item when shown,
	 * so it is disposed together with it */

	menuitem = panel_menu_item_new_with_mnemonic (_("Add this launcher to _panel"));
	g_signal_connect (menuitem, "activate",
			  G_CALLBACK (add_app_to_panel), entry);
	gtk_widget_set_sensitive (menuitem, id_lists_writable);
	panel_menu_shell_append (menu, menuitem);
	gtk_widget_set_visible (menuitem, TRUE);

	menuitem = panel_menu_item_new_with_mnemonic (_("Add this launcher to _desktop"));
	g_signal_connect (menuitem, "activate",
			  G_CALLBACK (add_app_to_desktop), entry);
	gtk_widget_set_sensitive (menuitem, id_lists_writable);
	panel_menu_shell_append (menu, menuitem);
	gtk_widget_set_visible (menuitem, TRUE);

	submenu = create_empty_menu ();

	g_object_set_data (G_OBJECT (submenu), "menu_panel", panel_widget);

	menuitem = panel_menu_item_new_with_mnemonic (_("_Entire menu"));
	panel_menu_item_set_submenu (menuitem, submenu);
	panel_menu_shell_append (menu, menuitem);
	gtk_widget_set_visible (menuitem, TRUE);

	menuitem = panel_menu_item_new_with_mnemonic (_("Add this as _drawer to panel"));
	g_signal_connect (menuitem, "activate",
			  G_CALLBACK (add_menudrawer_to_panel), entry);
	gtk_widget_set_sensitive (menuitem, id_lists_writable);
	panel_menu_shell_append (submenu, menuitem);
	gtk_widget_set_visible (menuitem, TRUE);

	menuitem = panel_menu_item_new_with_mnemonic (_("Add this as _menu to panel"));
	g_signal_connect (menuitem, "activate",
			  G_CALLBACK (add_menu_to_panel), entry);
	gtk_widget_set_sensitive (menuitem, id_lists_writable);
	panel_menu_shell_append (submenu, menuitem);
	gtk_widget_set_visible (menuitem, TRUE);

	return menu;
}

static gboolean
show_item_menu (GtkWidget      *item,
		double         x,
		double         y)
{
	PanelWidget *panel_widget;
	GtkWidget   *menu;

	if (panel_lockdown_get_locked_down ())
		return FALSE;

	panel_widget = menu_get_panel (item);

	menu = g_object_get_data (G_OBJECT (item), "panel-item-context-menu");

	if (!menu)
		menu = create_item_context_menu (item, panel_widget);

	if (!menu)
		return FALSE;

	panel_menu_popup_at_point (menu, item, x, y);

	return TRUE;
}

void menuitem_secondary_activate (GtkWidget *menuitem,
				     double     x,
				     double     y);

void
menuitem_secondary_activate (GtkWidget *menuitem,
			     double     x,
			     double     y)
{
	show_item_menu (menuitem, x, y);
}

void
setup_menuitem_with_icon (GtkWidget   *menuitem,
			  GtkIconSize  icon_size,
			  GIcon       *gicon,
			  const char  *image_filename,
			  const char  *title)
{
	GtkWidget *image;
	GIcon *icon = NULL;

	image = gtk_image_new ();

	if (gicon)
		icon = g_object_ref (gicon);
	else if (image_filename)
		icon = panel_gicon_from_icon_name (image_filename);

	if (icon)
		gtk_image_set_from_gicon (GTK_IMAGE (image), icon);
	gtk_image_set_pixel_size (GTK_IMAGE (image), PANEL_DEFAULT_MENU_ICON_SIZE);
	g_clear_object (&icon);

	gtk_widget_set_visible (image, TRUE);

	setup_menuitem (menuitem, icon_size, image, title);
}

void
setup_menuitem (GtkWidget   *menuitem,
		GtkIconSize  icon_size,
		GtkWidget   *image,
		const char  *title)

{
	(void) icon_size;

	panel_menu_item_set_label (menuitem, title);

	if (image) {
		gtk_widget_set_visible (image, TRUE);
		panel_menu_item_set_image (menuitem, image);
	}

	gtk_widget_set_visible (menuitem, TRUE);
}

static void
menu_drag_source_setup (GtkWidget  *widget,
			const char *mime_type,
			const char *data,
			const char *icon_name)
{
	GtkDragSource *source = gtk_drag_source_new ();
	GBytes *bytes;
	GdkContentProvider *provider;

	gtk_drag_source_set_actions (source, GDK_ACTION_COPY);

	bytes = g_bytes_new (data, strlen (data));
	provider = gdk_content_provider_new_for_bytes (mime_type, bytes);
	g_bytes_unref (bytes);
	gtk_drag_source_set_content (source, provider);
	g_object_unref (provider);

	if (icon_name) {
		GdkPaintable *paintable;
		GtkIconTheme *theme = gtk_icon_theme_get_for_display
			(gtk_widget_get_display (widget));
		GIcon *gicon = panel_gicon_from_icon_name (icon_name);
		paintable = GDK_PAINTABLE (gtk_icon_theme_lookup_by_gicon (theme, gicon, 32, 1, GTK_TEXT_DIR_LTR, GTK_ICON_LOOKUP_NONE));
		if (paintable)
			gtk_drag_source_set_icon (source, paintable, 16, 16);
		g_clear_object (&gicon);
	}

	gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (source));
}

void
setup_uri_drag (GtkWidget  *menuitem,
		const char *uri,
		const char *icon,
		GdkDragAction action)
{
	GtkDragSource *source;
	GBytes *bytes;
	GdkContentProvider *provider;

	if (panel_lockdown_get_locked_down ())
		return;

	source = gtk_drag_source_new ();
	gtk_drag_source_set_actions (source, action);

	bytes = g_bytes_new (uri, strlen (uri));
	provider = gdk_content_provider_new_for_bytes ("text/uri-list", bytes);
	g_bytes_unref (bytes);
	gtk_drag_source_set_content (source, provider);
	g_object_unref (provider);

	if (icon != NULL) {
		GdkPaintable *paintable;
		GtkIconTheme *theme = gtk_icon_theme_get_for_display
			(gtk_widget_get_display (menuitem));
		GIcon *gicon = panel_gicon_from_icon_name (icon);
		paintable = GDK_PAINTABLE (gtk_icon_theme_lookup_by_gicon (theme, gicon, 32, 1, GTK_TEXT_DIR_LTR, GTK_ICON_LOOKUP_NONE));
		if (paintable)
			gtk_drag_source_set_icon (source, paintable, 16, 16);
		g_clear_object (&gicon);
	}

	gtk_widget_add_controller (menuitem, GTK_EVENT_CONTROLLER (source));
}

void
setup_internal_applet_drag (GtkWidget             *menuitem,
			    PanelActionButtonType  type)
{
	GtkDragSource *source;
	GBytes *bytes;
	GdkContentProvider *provider;
	const char *drag_id = panel_action_get_drag_id (type);
	const char *icon_name = panel_action_get_icon_name (type);

	if (panel_lockdown_get_locked_down ())
		return;

	source = gtk_drag_source_new ();
	gtk_drag_source_set_actions (source, GDK_ACTION_COPY);

	bytes = g_bytes_new (drag_id, strlen (drag_id));
	provider = gdk_content_provider_new_for_bytes
		("application/x-nexaris-panel-applet-internal", bytes);
	g_bytes_unref (bytes);
	gtk_drag_source_set_content (source, provider);
	g_object_unref (provider);

	if (icon_name) {
		GdkPaintable *paintable;
		GtkIconTheme *theme = gtk_icon_theme_get_for_display
			(gtk_widget_get_display (menuitem));
		GIcon *gicon = panel_gicon_from_icon_name (icon_name);
		paintable = GDK_PAINTABLE (gtk_icon_theme_lookup_by_gicon (theme, gicon, 32, 1, GTK_TEXT_DIR_LTR, GTK_ICON_LOOKUP_NONE));
		if (paintable)
			gtk_drag_source_set_icon (source, paintable, 16, 16);
		g_clear_object (&gicon);
	}

	gtk_widget_add_controller (menuitem, GTK_EVENT_CONTROLLER (source));
}

static void
submenu_to_display (GtkWidget *menu)
{
	void      (*append_callback) (GtkWidget *, gpointer);
	gpointer  append_data;

	if (!g_object_get_data (G_OBJECT (menu), "panel-menu-needs-loading"))
		return;

	g_object_set_data (G_OBJECT (menu), "panel-menu-needs-loading", NULL);

	NexarisMenuTreeDirectory *directory =
		g_object_get_data (G_OBJECT (menu),
		                   "panel-menu-tree-directory");
	if (!directory) {
		const char *menu_path =
			g_object_get_data (G_OBJECT (menu),
		                           "panel-menu-tree-path");
		if (!menu_path)
			return;

		NexarisMenuTree *tree =
			g_object_get_data (G_OBJECT (menu),
			                   "panel-menu-tree");
		if (!tree)
			return;

		directory = nexarismenu_tree_get_directory_from_path (tree, menu_path);

		g_object_set_data_full (G_OBJECT (menu),
					"panel-menu-tree-directory",
					directory,
					(GDestroyNotify) nexarismenu_tree_item_unref);
	}

	if (directory)
		populate_menu_from_directory (menu, directory);

	append_callback = g_object_get_data (G_OBJECT (menu),
					     "panel-menu-append-callback");
	append_data     = g_object_get_data (G_OBJECT (menu),
					     "panel-menu-append-callback-data");
	if (append_callback)
		append_callback (menu, append_data);
}

static gboolean
submenu_to_display_in_idle (gpointer data)
{
	GtkWidget *menu = GTK_WIDGET (data);

	g_object_set_data (G_OBJECT (menu), "panel-menu-idle-id", NULL);

	submenu_to_display (menu);

	return FALSE;
}

static void
remove_submenu_to_display_idle (gpointer data)
{
	guint idle_id = GPOINTER_TO_UINT (data);

	g_source_remove (idle_id);
}

static GtkWidget *
create_fake_menu (NexarisMenuTreeDirectory *directory)
{
	GtkWidget *menu;
	guint      idle_id;

	menu = create_empty_menu ();

	g_object_set_data_full (G_OBJECT (menu),
				"panel-menu-tree-directory",
				nexarismenu_tree_item_ref (directory),
				(GDestroyNotify) nexarismenu_tree_item_unref);

	g_object_set_data (G_OBJECT (menu),
			   "panel-menu-needs-loading",
			   GUINT_TO_POINTER (TRUE));

	g_signal_connect (menu, "show",
			  G_CALLBACK (submenu_to_display), NULL);

	idle_id = g_idle_add_full (G_PRIORITY_LOW,
				   submenu_to_display_in_idle,
				   menu,
				   NULL);
	g_object_set_data_full (G_OBJECT (menu),
				"panel-menu-idle-id",
				GUINT_TO_POINTER (idle_id),
				remove_submenu_to_display_idle);

	return menu;
}
GtkWidget *
panel_image_menu_item_new (void)
{
	GtkWidget *menuitem;

	menuitem = panel_menu_item_new ();
	return menuitem;
}

static GtkWidget *
create_submenu_entry (GtkWidget          *menu,
		      NexarisMenuTreeDirectory *directory)
{
	GtkWidget *menuitem;
	gboolean   force_categories_icon;

	force_categories_icon = g_object_get_data (G_OBJECT (menu),
						   "panel-menu-force-icon-for-categories") != NULL;

	if (force_categories_icon)
		menuitem = panel_image_menu_item_new ();
	else
		menuitem = panel_menu_item_new ();

	setup_menuitem_with_icon (menuitem,
				  panel_menu_icon_get_size (),
				  nexarismenu_tree_directory_get_icon (directory),
				  NULL,
				  nexarismenu_tree_directory_get_name (directory));

	panel_menu_shell_append (menu, menuitem);

	gtk_widget_set_visible (menuitem, TRUE);

	return menuitem;
}

static void
create_submenu (GtkWidget          *menu,
		NexarisMenuTreeDirectory *directory,
		NexarisMenuTreeDirectory *alias_directory)
{
	GtkWidget *menuitem;
	GtkWidget *submenu;
	gboolean   force_categories_icon;

	if (alias_directory)
		menuitem = create_submenu_entry (menu, alias_directory);
	else
		menuitem = create_submenu_entry (menu, directory);

	submenu = create_fake_menu (directory);

	panel_menu_item_set_submenu (menuitem, submenu);

	/* Keep the infor that we force (or not) the icons to be visible */
	force_categories_icon = g_object_get_data (G_OBJECT (menu),
						   "panel-menu-force-icon-for-categories") != NULL;
	g_object_set_data (G_OBJECT (submenu),
			   "panel-menu-force-icon-for-categories",
			   GINT_TO_POINTER (force_categories_icon));
}

static void
panel_menu_item_activate_noop (GtkWidget *item)
{
}

static void
create_header (GtkWidget       *menu,
	       NexarisMenuTreeHeader *header)
{
	NexarisMenuTreeDirectory *directory;
	GtkWidget          *menuitem;

	directory = nexarismenu_tree_header_get_directory (header);
	menuitem = create_submenu_entry (menu, directory);
	nexarismenu_tree_item_unref (directory);

	g_object_set_data_full (G_OBJECT (menuitem),
				"panel-nexarismenu-tree.header",
				nexarismenu_tree_item_ref (header),
				(GDestroyNotify) nexarismenu_tree_item_unref);

	g_signal_connect (menuitem, "activate",
			  G_CALLBACK (panel_menu_item_activate_noop), NULL);
}

static void
create_menuitem (GtkWidget          *menu,
		 NexarisMenuTreeEntry     *entry,
		 NexarisMenuTreeDirectory *alias_directory)
{
	GtkWidget  *menuitem;

	menuitem = panel_image_menu_item_new ();

	g_object_set_data_full (G_OBJECT (menuitem),
				"panel-menu-tree-entry",
				nexarismenu_tree_item_ref (entry),
				(GDestroyNotify) nexarismenu_tree_item_unref);

	if (alias_directory) {
		/* FIXME: we should probably use this data when we do dnd or
		 * context menu for this menu item
		 */
		g_object_set_data_full (G_OBJECT (menuitem),
					"panel-menu-tree-alias-directory",
					nexarismenu_tree_item_ref (alias_directory),
					(GDestroyNotify) nexarismenu_tree_item_unref);

		setup_menuitem_with_icon (menuitem,
				panel_menu_icon_get_size (),
				nexarismenu_tree_directory_get_icon (alias_directory),
				NULL,
				nexarismenu_tree_directory_get_name (alias_directory));
		if (nexarismenu_tree_directory_get_comment (alias_directory)) {
			panel_util_set_tooltip_text (menuitem, nexarismenu_tree_directory_get_comment (alias_directory));
		}
	} else {
		GDesktopAppInfo *ginfo;
		const gchar* desc;
		const gchar* gename;

		ginfo = nexarismenu_tree_entry_get_app_info (entry);
		desc= g_app_info_get_description(G_APP_INFO(ginfo));
		gename = g_desktop_app_info_get_generic_name(ginfo);

		setup_menuitem_with_icon (menuitem,
				panel_menu_icon_get_size (),
				g_app_info_get_icon(G_APP_INFO(ginfo)),
				NULL,
				g_app_info_get_name(G_APP_INFO(ginfo)));

		if (desc != NULL) {
			panel_util_set_tooltip_text (menuitem, desc);
		} else if ( gename != NULL) {
			panel_util_set_tooltip_text (menuitem, gename);
		}
	}

	g_signal_connect (menuitem, "secondary-activate",
			  G_CALLBACK (menuitem_secondary_activate), NULL);

	if (!panel_lockdown_get_locked_down ()) {
		const char *path = nexarismenu_tree_entry_get_desktop_file_path (entry);
		char *uri = g_filename_to_uri (path, NULL, NULL);
		char *uri_list = g_strconcat (uri, "\r\n", NULL);
		GIcon *gicon = g_app_info_get_icon
			(G_APP_INFO (nexarismenu_tree_entry_get_app_info (entry)));

		menu_drag_source_setup (menuitem, "text/uri-list", uri_list,
					gicon ? g_icon_to_string (gicon) : NULL);

		g_free (uri_list);
		g_free (uri);
	}

	panel_menu_shell_append (menu, menuitem);

	g_signal_connect (menuitem, "activate",
			  G_CALLBACK (activate_app_def), entry);

	gtk_widget_set_visible (menuitem, TRUE);
}

static void
create_menuitem_from_alias (GtkWidget      *menu,
			    NexarisMenuTreeAlias *alias)
{
	gpointer item, entry;

	switch (nexarismenu_tree_alias_get_aliased_item_type (alias)) {
	case NEXARIS_MENU_TREE_ITEM_DIRECTORY:
		item = nexarismenu_tree_alias_get_directory (alias);
		create_submenu (menu, item, item);
		nexarismenu_tree_item_unref (item);
		break;

	case NEXARIS_MENU_TREE_ITEM_ENTRY:
		entry = nexarismenu_tree_alias_get_aliased_entry(alias);
		item = nexarismenu_tree_alias_get_directory (alias);
		create_menuitem (menu, entry, item);
		nexarismenu_tree_item_unref (entry);
		nexarismenu_tree_item_unref (item);
		break;

	default:
		break;
	}
}

static void
handle_nexarismenu_tree_changed (NexarisMenuTree *tree,
			   GtkWidget *menu)
{
	GError *error = NULL;
	guint idle_id;

	GList *list, *l;
	list = panel_menu_get_children (menu);
	for (l = list; l; l = l->next)
		gtk_widget_unparent (l->data);
	g_list_free (list);

	if (! nexarismenu_tree_load_sync (tree, &error)) {
		g_warning("Menu tree reload got error:%s\n", error->message);
		g_error_free(error);
	}

	g_object_set_data_full (G_OBJECT (menu),
				"panel-menu-tree-directory",
				NULL, NULL);

	g_object_set_data (G_OBJECT (menu),
			   "panel-menu-needs-loading",
			   GUINT_TO_POINTER (TRUE));

	idle_id = g_idle_add_full (G_PRIORITY_LOW,
				   submenu_to_display_in_idle,
				   menu,
				   NULL);
	g_object_set_data_full (G_OBJECT (menu),
				"panel-menu-idle-id",
				GUINT_TO_POINTER (idle_id),
				remove_submenu_to_display_idle);
}

static void
remove_nexarismenu_tree_monitor (gpointer     data,
			      NexarisMenuTree *tree)
{
        g_signal_handlers_disconnect_by_func (tree,
                                              G_CALLBACK (handle_nexarismenu_tree_changed),
                                              data);
}

GtkWidget *
create_applications_menu (const char *menu_file,
			  const char *menu_path,
			  gboolean    always_show_image)
{
	NexarisMenuTree *tree;
	GtkWidget *menu;
	guint      idle_id;
	GError *error = NULL;

	menu = create_empty_menu ();

	if (always_show_image)
		g_object_set_data (G_OBJECT (menu),
				   "panel-menu-force-icon-for-categories",
				   GINT_TO_POINTER (TRUE));

	tree = nexarismenu_tree_new (menu_file, NEXARIS_MENU_TREE_FLAGS_SORT_DISPLAY_NAME);
	if (! nexarismenu_tree_load_sync (tree, &error)) {
		g_warning("Menu tree loading got error:%s\n", error->message);
		g_error_free(error);
		g_object_unref(tree);
		tree = NULL;
	}

	if (tree != NULL) {
		g_object_set_data_full (G_OBJECT (menu),
					"panel-menu-tree",
					g_object_ref(tree),
					(GDestroyNotify) g_object_unref);

		g_signal_connect (tree, "changed", G_CALLBACK (handle_nexarismenu_tree_changed), menu);
		g_object_weak_ref (G_OBJECT (menu),
				   (GWeakNotify) remove_nexarismenu_tree_monitor, tree);

		g_object_unref(tree);
	}

	g_object_set_data_full (G_OBJECT (menu),
				"panel-menu-tree-path",
				g_strdup (menu_path ? menu_path : "/"),
				(GDestroyNotify) g_free);

	g_object_set_data (G_OBJECT (menu),
			   "panel-menu-needs-loading",
			   GUINT_TO_POINTER (TRUE));

	g_signal_connect (menu, "show",
			  G_CALLBACK (submenu_to_display), NULL);

	idle_id = g_idle_add_full (G_PRIORITY_LOW,
				   submenu_to_display_in_idle,
				   menu,
				   NULL);
	g_object_set_data_full (G_OBJECT (menu),
				"panel-menu-idle-id",
				GUINT_TO_POINTER (idle_id),
				remove_submenu_to_display_idle);

	return menu;
}

static GtkWidget *
populate_menu_from_directory (GtkWidget          *menu,
			      NexarisMenuTreeDirectory *directory)
{
	GList    *children;
	gboolean  add_separator;
	NexarisMenuTreeIter *iter;
	NexarisMenuTreeItemType type;

	children = panel_menu_get_children (menu);
	add_separator = (children != NULL);
	g_list_free (children);

	iter = nexarismenu_tree_directory_iter (directory);
	while ((type = nexarismenu_tree_iter_next (iter)) != NEXARIS_MENU_TREE_ITEM_INVALID) {
		gpointer item;

		if (add_separator || type == NEXARIS_MENU_TREE_ITEM_SEPARATOR) {
			add_menu_separator (menu);
			add_separator = FALSE;
		}
		switch (type) {
			case NEXARIS_MENU_TREE_ITEM_DIRECTORY:
				item = nexarismenu_tree_iter_get_directory(iter);
				create_submenu (menu, item, NULL);
				nexarismenu_tree_item_unref (item);
				break;

			case NEXARIS_MENU_TREE_ITEM_ENTRY:
				item = nexarismenu_tree_iter_get_entry (iter);
				create_menuitem (menu, item, NULL);
				nexarismenu_tree_item_unref (item);
				break;

			case NEXARIS_MENU_TREE_ITEM_SEPARATOR :
				/* already added */
				break;

			case NEXARIS_MENU_TREE_ITEM_ALIAS:
				item = nexarismenu_tree_iter_get_alias(iter);
				create_menuitem_from_alias (menu, item);
				nexarismenu_tree_item_unref (item);
				break;

			case NEXARIS_MENU_TREE_ITEM_HEADER:
				item = nexarismenu_tree_iter_get_header(iter);
				create_header (menu, item);
				nexarismenu_tree_item_unref (item);
				break;

			default:
				break;
		}
	}
	nexarismenu_tree_iter_unref (iter);

	return menu;
}

static void
main_menu_append (GtkWidget *main_menu,
		  gpointer   data)
{
	PanelWidget *panel;
	GtkWidget   *item;
	gboolean     add_separator;
	GList       *children;
	GList       *last;

	panel = PANEL_WIDGET (data);

	add_separator = FALSE;
	children = panel_menu_get_children (main_menu);
	last = g_list_last (children);
	if (last != NULL) {
		add_separator = !GTK_IS_SEPARATOR (GTK_WIDGET (last->data));
	}
	g_list_free (children);

	if (add_separator)
		add_menu_separator (main_menu);

	item = panel_place_menu_item_new (TRUE);
	panel_place_menu_item_set_panel (item, panel);
	panel_menu_shell_append (main_menu, item);
	gtk_widget_set_visible (item, TRUE);

	item = panel_desktop_menu_item_new (TRUE, FALSE);
	panel_desktop_menu_item_set_panel (item, panel);
	panel_menu_shell_append (main_menu, item);
	gtk_widget_set_visible (item, TRUE);

	panel_menu_items_append_lock_logout (main_menu);
}

GtkWidget* create_main_menu(PanelWidget* panel)
{
	GtkWidget* main_menu;

	main_menu = create_applications_menu("nexaris-applications.menu", NULL, TRUE);

	g_object_set_data(G_OBJECT(main_menu), "menu_panel", panel);
	/* FIXME need to update the panel on parent_set */

	g_object_set_data(G_OBJECT(main_menu), "panel-menu-append-callback", main_menu_append);
	g_object_set_data(G_OBJECT(main_menu), "panel-menu-append-callback-data", panel);

	return main_menu;
}

/* ================================================================== */
/* GTK4 widget-menu compatibility layer.
 *
 * GtkMenu/GtkMenuItem/GtkMenuShell were removed in GTK4.  The panel
 * menus hold arbitrary custom widgets (nexaris-menu trees, drag sources,
 * applet user menus), so GMenuModel cannot express them.  Instead we
 * implement the small subset of the GtkMenu API the panel uses on top
 * of GtkPopover (PanelMenu) and a GtkButton subclass (PanelMenuItem)
 * that keeps emitting the classic "activate" signal.
 * ================================================================== */

enum {
	PANEL_MENU_ITEM_ACTIVATE,
	PANEL_MENU_ITEM_SECONDARY_ACTIVATE,
	PANEL_MENU_ITEM_TOGGLED,
	PANEL_MENU_ITEM_LAST_SIGNAL
};

struct _PanelMenuItemPrivate {
	GtkWidget *box;
	GtkWidget *image;
	GtkWidget *label;
	GtkWidget *arrow;
	GtkWidget *check;
	GtkWidget *accel;
	GtkWidget *submenu;
	gboolean   is_check;
	gboolean   active;
	gboolean   in_clicked;
};

static guint panel_menu_item_signals[PANEL_MENU_ITEM_LAST_SIGNAL];

#define PANEL_TYPE_MENU_ITEM (panel_menu_item_get_type ())
#define PANEL_MENU_ITEM(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST ((obj), PANEL_TYPE_MENU_ITEM, PanelMenuItem))
#ifndef PANEL_IS_MENU_ITEM
#define PANEL_IS_MENU_ITEM(obj) \
	(G_TYPE_CHECK_INSTANCE_TYPE ((obj), PANEL_TYPE_MENU_ITEM))
#endif

G_DEFINE_TYPE_WITH_PRIVATE (PanelMenuItem, panel_menu_item, GTK_TYPE_BUTTON)

static void panel_menu_item_popup_submenu (PanelMenuItem *item);
static gboolean panel_menu_item_in_popup (PanelMenuItem *item);
static void panel_menu_item_clicked (GtkButton *button, gpointer user_data);
static void panel_menu_item_gesture_pressed (GtkGestureClick *gesture,
					     guint n_press,
					     double x, double y,
					     PanelMenuItem *item);
static void panel_menu_item_motion_enter (GtkEventControllerMotion *controller,
					  gdouble x, gdouble y,
					  PanelMenuItem *item);

static void
panel_menu_item_constructed_label (PanelMenuItem *item,
				   const char    *text)
{
	PanelMenuItemPrivate *priv = item->priv;
	char *escaped;

	priv->label = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (priv->label), 0.0);
	gtk_label_set_yalign (GTK_LABEL (priv->label), 0.5);
	gtk_label_set_ellipsize (GTK_LABEL (priv->label), PANGO_ELLIPSIZE_END);

	/* GTK3 callers pass text containing '_' mnemonic markers; a plain
	 * GtkLabel would show them literally, so strip mnemonic markers
	 * (a '_' followed by a character, '__' collapses to '_').
	 */
	if (text) {
		GString *out = g_string_sized_new (strlen (text));
		const char *p = text;
		while (*p) {
			if (*p == '_' && p[1] != '\0' && p[1] != '_') {
				p++;
				continue;
			}
			if (*p == '_' && p[1] == '_') {
				g_string_append_c (out, '_');
				p += 2;
				continue;
			}
			g_string_append_c (out, *p);
			p++;
		}
		escaped = g_string_free (out, FALSE);
		gtk_label_set_text (GTK_LABEL (priv->label), escaped);
		g_free (escaped);
	}

	gtk_box_append (GTK_BOX (priv->box), priv->label);
}

static void
panel_menu_item_init (PanelMenuItem *item)
{
	PanelMenuItemPrivate *priv;

	item->priv = panel_menu_item_get_instance_private (item);
	priv = item->priv;

	priv->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_hexpand (priv->box, TRUE);
	gtk_button_set_child (GTK_BUTTON (item), priv->box);

	/* check indicator, only shown for check items */
	priv->check = gtk_image_new_from_icon_name ("object-select-symbolic");
	gtk_widget_set_visible (priv->check, FALSE);
	gtk_box_append (GTK_BOX (priv->box), priv->check);

	priv->image = NULL;
	priv->arrow = gtk_image_new_from_icon_name ("pan-end-symbolic");
	gtk_widget_set_visible (priv->arrow, FALSE);
	gtk_box_append (GTK_BOX (priv->box), priv->arrow);

	priv->submenu = NULL;
	priv->is_check = FALSE;
	priv->active = FALSE;
	priv->in_clicked = FALSE;

	/* right-click support (used for item context menus) */
	{
		GtkGesture *gesture = gtk_gesture_click_new ();
		g_signal_connect (gesture, "pressed",
				  G_CALLBACK (panel_menu_item_gesture_pressed), item);
		gtk_widget_add_controller (GTK_WIDGET (item),
					   GTK_EVENT_CONTROLLER (gesture));
	}

	/* hover opens submenu, like classic menus */
	{
		GtkEventController *motion = gtk_event_controller_motion_new ();
		g_signal_connect (motion, "enter",
				  G_CALLBACK (panel_menu_item_motion_enter), item);
		gtk_widget_add_controller (GTK_WIDGET (item), motion);
	}

	g_signal_connect (item, "clicked",
			  G_CALLBACK (panel_menu_item_clicked), item);
}

static void
panel_menu_item_clicked (GtkButton     *button,
			 gpointer      user_data)
{
	PanelMenuItem *item = PANEL_MENU_ITEM (button);

	/* GtkButton's "activate" signal class-closure calls the activate
	 * vfunc, which re-emits "clicked"; guard against that re-entry. */
	if (item->priv->in_clicked)
		return;

	if (item->priv->submenu) {
		if (gtk_widget_get_visible (item->priv->submenu))
			gtk_popover_popdown (GTK_POPOVER (item->priv->submenu));
		else
			panel_menu_item_popup_submenu (item);
		return;
	}

	if (item->priv->is_check) {
		panel_check_menu_item_set_active (GTK_WIDGET (item),
						  !item->priv->active);
		return;
	}

	/* Emitting "activate" is the action path.  in_clicked prevents
	 * re-entry when this emission invokes the activate vfunc, which
	 * re-emits "clicked". */
	item->priv->in_clicked = TRUE;
	g_signal_emit (item, panel_menu_item_signals[PANEL_MENU_ITEM_ACTIVATE], 0);
	item->priv->in_clicked = FALSE;

	/* Windows-style: activating an item dismisses the whole menu
	 * stack.  Walk the ancestor chain popping down every popover —
	 * each submenu popover is parented to the item it belongs to. */
	{
		GtkWidget *w = gtk_widget_get_parent (GTK_WIDGET (item));

		while (w) {
			GtkWidget *p = gtk_widget_get_parent (w);
			if (GTK_IS_POPOVER (w))
				gtk_popover_popdown (GTK_POPOVER (w));
			w = p;
		}
	}
}

static void
panel_menu_item_gesture_pressed (GtkGestureClick *gesture,
				 guint           n_press,
				 double          x,
				 double          y,
				 PanelMenuItem  *item)
{
	if (gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture)) != 3)
		return;

	g_signal_emit (item, panel_menu_item_signals[PANEL_MENU_ITEM_SECONDARY_ACTIVATE],
		       0, x, y);
}

static void
panel_menu_item_motion_enter (GtkEventControllerMotion *controller,
			      gdouble                    x,
			      gdouble                    y,
			      PanelMenuItem             *item)
{
	if (!item->priv->submenu)
		return;

	/* Inside an open menu: hovering a category cascades its submenu. */
	if (panel_menu_item_in_popup (item)) {
		panel_menu_item_popup_submenu (item);
		return;
	}

	/* Top-level menubar item: hover alone must not pop a menu — wait
	 * for a click.  But once a menu is open, sweeping the pointer
	 * across the bar switches to the hovered menu, like Windows. */
	{
		GtkWidget *parent = gtk_widget_get_parent (GTK_WIDGET (item));
		GtkWidget *sibling;
		gboolean   any_open = FALSE;

		if (!parent)
			return;

		for (sibling = gtk_widget_get_first_child (parent);
		     sibling != NULL;
		     sibling = gtk_widget_get_next_sibling (sibling)) {
			GtkWidget *sub;

			if (sibling == GTK_WIDGET (item) ||
			    !PANEL_IS_MENU_ITEM (sibling))
				continue;

			sub = panel_menu_item_get_submenu (sibling);
			if (sub && gtk_widget_get_visible (sub)) {
				any_open = TRUE;
				break;
			}
		}

		if (any_open)
			panel_menu_item_popup_submenu (item);
	}
}

/* GtkButton's default activate vfunc animates the button and emits
 * "clicked".  The port made this a no-op, which silently disabled
 * keyboard/accessibility activation.  Emit "clicked" so those paths
 * reach panel_menu_item_clicked; re-entry from the resulting "clicked"
 * emission is guarded by in_clicked. */
static void
panel_menu_item_activate (GtkButton *button)
{
	g_signal_emit_by_name (button, "clicked");
}

static void
panel_menu_item_class_init (PanelMenuItemClass *klass)
{
	klass->parent_class.activate = panel_menu_item_activate;

	/* GtkButton already provides an "activate" signal in GTK4; reuse it
	 * instead of registering a duplicate (which would fail and leave the
	 * signal id 0, silently dropping every "activate" emission). */
	panel_menu_item_signals[PANEL_MENU_ITEM_ACTIVATE] =
		g_signal_lookup ("activate", G_TYPE_FROM_CLASS (klass));
	if (panel_menu_item_signals[PANEL_MENU_ITEM_ACTIVATE] == 0)
		panel_menu_item_signals[PANEL_MENU_ITEM_ACTIVATE] =
			g_signal_new ("activate",
				      G_TYPE_FROM_CLASS (klass),
				      G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
				      0, NULL, NULL,
				      g_cclosure_marshal_VOID__VOID,
				      G_TYPE_NONE, 0);

	panel_menu_item_signals[PANEL_MENU_ITEM_SECONDARY_ACTIVATE] =
		g_signal_new ("secondary-activate",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
			      0, NULL, NULL,
			      g_cclosure_marshal_generic,
			      G_TYPE_NONE, 2,
			      G_TYPE_DOUBLE, G_TYPE_DOUBLE);

	panel_menu_item_signals[PANEL_MENU_ITEM_TOGGLED] =
		g_signal_new ("toggled",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      0, NULL, NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE, 0);
}

/* ---------------- public constructors ---------------- */

GtkWidget *
panel_menu_item_new (void)
{
	return g_object_new (PANEL_TYPE_MENU_ITEM, NULL);
}

GtkWidget *
panel_menu_item_new_with_mnemonic (const char *label)
{
	PanelMenuItem *item = g_object_new (PANEL_TYPE_MENU_ITEM, NULL);
	panel_menu_item_constructed_label (item, label);
	return GTK_WIDGET (item);
}

GtkWidget *
panel_check_menu_item_new_with_mnemonic (const char *label)
{
	PanelMenuItem *item = g_object_new (PANEL_TYPE_MENU_ITEM, NULL);
	item->priv->is_check = TRUE;
	gtk_widget_set_visible (item->priv->check, TRUE);
	panel_menu_item_constructed_label (item, label);
	return GTK_WIDGET (item);
}

GtkWidget *
panel_separator_menu_item_new (void)
{
	return gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
}

/* ---------------- item accessors ---------------- */

void
panel_menu_item_set_label (GtkWidget  *widget,
			   const char *label)
{
	PanelMenuItem *item = PANEL_MENU_ITEM (widget);

	if (!item->priv->label) {
		/* label was never constructed; build the box contents now */
		panel_menu_item_constructed_label (item, label);
		return;
	}

	{
		/* strip mnemonic markers the same way as construction */
		GString *out = g_string_sized_new (strlen (label));
		const char *p = label;
		while (*p) {
			if (*p == '_' && p[1] != '\0' && p[1] != '_') { p++; continue; }
			if (*p == '_' && p[1] == '_') { g_string_append_c (out, '_'); p += 2; continue; }
			g_string_append_c (out, *p);
			p++;
		}
		char *plain = g_string_free (out, FALSE);
		gtk_label_set_text (GTK_LABEL (item->priv->label), plain);
		g_free (plain);
	}
}

const char *
panel_menu_item_get_label (GtkWidget *widget)
{
	PanelMenuItem *item = PANEL_MENU_ITEM (widget);

	if (!item->priv->label)
		return NULL;
	return gtk_label_get_text (GTK_LABEL (item->priv->label));
}

void
panel_menu_item_set_image (GtkWidget *widget,
			   GtkWidget *image)
{
	PanelMenuItem *item = PANEL_MENU_ITEM (widget);
	PanelMenuItemPrivate *priv = item->priv;

	if (priv->image) {
		gtk_box_remove (GTK_BOX (priv->box), priv->image);
	}

	priv->image = image;
	if (image) {
		gtk_widget_set_valign (image, GTK_ALIGN_CENTER);
		gtk_box_insert_child_after (GTK_BOX (priv->box), image,
					    priv->check);
		gtk_widget_set_visible (image, TRUE);
	}
}

void
panel_menu_item_set_accel_label (GtkWidget  *widget,
				 const char *accel)
{
	PanelMenuItem *item = PANEL_MENU_ITEM (widget);
	PanelMenuItemPrivate *priv = item->priv;

	if (!accel || !accel[0]) {
		if (priv->accel) {
			gtk_box_remove (GTK_BOX (priv->box), priv->accel);
			priv->accel = NULL;
		}
		return;
	}

	if (!priv->accel) {
		priv->accel = gtk_label_new (accel);
		gtk_widget_add_css_class (priv->accel, "dim-label");
		gtk_box_append (GTK_BOX (priv->box), priv->accel);
	} else {
		gtk_label_set_text (GTK_LABEL (priv->accel), accel);
	}
}

void
panel_menu_item_set_submenu (GtkWidget *widget,
			     GtkWidget *submenu)
{
	PanelMenuItem *item = PANEL_MENU_ITEM (widget);

	item->priv->submenu = submenu;
	gtk_widget_set_visible (item->priv->arrow, submenu != NULL);
}

GtkWidget *
panel_menu_item_get_submenu (GtkWidget *widget)
{
	PanelMenuItem *item;

	/* Menu children are not all PanelMenuItems (separators, boxes);
	 * nexaris_panel_applet_menu_set_recurse() walks every child. */
	if (!PANEL_IS_MENU_ITEM (widget))
		return NULL;

	item = PANEL_MENU_ITEM (widget);
	return item->priv ? item->priv->submenu : NULL;
}

void
panel_check_menu_item_set_active (GtkWidget *widget,
				  gboolean   active)
{
	PanelMenuItem *item = PANEL_MENU_ITEM (widget);

	if (item->priv->active == active)
		return;
	item->priv->active = active;
	gtk_widget_set_visible (item->priv->check, active);
	g_signal_emit (item, panel_menu_item_signals[PANEL_MENU_ITEM_TOGGLED], 0);
}

gboolean
panel_check_menu_item_get_active (GtkWidget *widget)
{
	PanelMenuItem *item = PANEL_MENU_ITEM (widget);
	return item->priv->active;
}

/* ---------------- submenu popup ---------------- */

/* True when the item lives inside an already-open menu (its ancestor
 * chain crosses a GtkPopover).  Top-level menubar items do not. */
static gboolean
panel_menu_item_in_popup (PanelMenuItem *item)
{
	return gtk_widget_get_ancestor (GTK_WIDGET (item), GTK_TYPE_POPOVER) != NULL;
}

/* Close every visible sibling submenu except the one owned by
 * keep_item (or all of them when keep_item is NULL).  Menu items are
 * siblings in their menu box — the menubar box for top-level items,
 * the popover's box for cascaded items — so this is a flat sibling
 * scan that works at any menu level. */
static void
panel_menu_bar_close_others (GtkWidget *keep_item)
{
	GtkWidget *parent = keep_item ? gtk_widget_get_parent (keep_item) : NULL;
	GtkWidget *sibling;

	if (!parent)
		return;

	for (sibling = gtk_widget_get_first_child (parent);
	     sibling != NULL;
	     sibling = gtk_widget_get_next_sibling (sibling)) {
		GtkWidget *sub;

		if (sibling == keep_item || !PANEL_IS_MENU_ITEM (sibling))
			continue;

		sub = panel_menu_item_get_submenu (sibling);
		if (sub && gtk_widget_get_visible (sub))
			gtk_popover_popdown (GTK_POPOVER (sub));
	}
}

#ifdef GDK_WINDOWING_WAYLAND
static void menu_popup_set_layer (GtkWidget *popover, GtkWidget *widget);
#endif

static void
panel_menu_item_popup_submenu (PanelMenuItem *item)
{
	GtkWidget *submenu = item->priv->submenu;
	gboolean   in_popup;

	if (!submenu)
		return;

	/* if already visible, just keep it */
	if (gtk_widget_get_visible (submenu))
		return;

	in_popup = panel_menu_item_in_popup (item);

	/* Windows-style: only one menu open per level.  Opening a dropdown
	 * dismisses whichever sibling was showing — a sibling menubar
	 * category or a cascaded submenu item. */
	panel_menu_bar_close_others (GTK_WIDGET (item));

	/* parent the submenu popover to this item and point at it */
	gtk_widget_set_parent (submenu, GTK_WIDGET (item));
	{
		int w = gtk_widget_get_width (GTK_WIDGET (item));
		int h = gtk_widget_get_height (GTK_WIDGET (item));
		GdkRectangle rect = { 0, 0, w > 0 ? w : 1, h > 0 ? h : 1 };
		gtk_popover_set_pointing_to (GTK_POPOVER (submenu), &rect);
	}
	/* Menubar items drop down below the button; items inside a menu
	 * cascade to the right, like Windows. */
	gtk_popover_set_position (GTK_POPOVER (submenu),
				  in_popup ? GTK_POS_RIGHT : GTK_POS_BOTTOM);
	gtk_popover_set_has_arrow (GTK_POPOVER (submenu), FALSE);
	gtk_popover_set_autohide (GTK_POPOVER (submenu), TRUE);

#ifdef GDK_WINDOWING_WAYLAND
	menu_popup_set_layer (submenu, GTK_WIDGET (item));
#endif

	gtk_popover_popup (GTK_POPOVER (submenu));
}

/* ---------------- PanelMenu (GtkPopover based) ---------------- */

/* Menu chrome scoped to popovers carrying the "nexaris-menu" class.
 * Colors are derived from currentColor so the menu follows the active
 * libAdapta/Adwaita theme (including dark themes) instead of hardcoding
 * a light surface.  Applied once per display. */
static void
panel_menu_ensure_css (GtkWidget *widget)
{
	static const char css[] =
		"popover.nexaris-menu {"
		"  border: 1px solid alpha(currentColor, 0.2);"
		"  border-radius: 4px;"
		"  box-shadow: 0 4px 16px alpha(black, 0.35);"
		"}"
		"popover.nexaris-menu .menu {"
		"  background: transparent;"
		"  padding: 4px 0;"
		"}"
		"popover.nexaris-menu button {"
		"  background-color: transparent;"
		"  color: inherit;"
		"  border: none;"
		"  box-shadow: none;"
		"  border-radius: 0;"
		"  padding: 5px 28px 5px 12px;"
		"  min-height: 0;"
		"}"
		"popover.nexaris-menu button:hover,"
		"popover.nexaris-menu button:selected {"
		"  background-color: color-mix(in srgb, currentColor 12%, transparent);"
		"  color: inherit;"
		"}"
		"popover.nexaris-menu button:disabled {"
		"  opacity: 0.5;"
		"}"
		"popover.nexaris-menu button:hover .dim-label,"
		"popover.nexaris-menu button:selected .dim-label {"
		"  color: inherit;"
		"}"
		"popover.nexaris-menu separator {"
		"  background: alpha(currentColor, 0.2);"
		"  min-height: 1px;"
		"  margin: 4px 12px;"
		"}";
	GdkDisplay *display = gtk_widget_get_display (widget);
	GtkCssProvider *provider;

	if (g_object_get_data (G_OBJECT (display), "nexaris-menu-css"))
		return;
	g_object_set_data (G_OBJECT (display), "nexaris-menu-css",
			   GINT_TO_POINTER (1));

	provider = gtk_css_provider_new ();
	gtk_css_provider_load_from_string (provider, css);
	gtk_style_context_add_provider_for_display (
		display, GTK_STYLE_PROVIDER (provider),
		GTK_STYLE_PROVIDER_PRIORITY_USER);
	g_object_unref (provider);
}

GtkWidget *
panel_menu_new (void)
{
	GtkWidget *popover = gtk_popover_new ();
	GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

	gtk_widget_add_css_class (popover, "nexaris-menu");
	gtk_widget_add_css_class (box, "menu");
	gtk_popover_set_child (GTK_POPOVER (popover), box);
	gtk_popover_set_has_arrow (GTK_POPOVER (popover), FALSE);
	gtk_popover_set_autohide (GTK_POPOVER (popover), TRUE);

	panel_menu_ensure_css (popover);

	return popover;
}

GtkWidget *
panel_menu_box (GtkWidget *menu)
{
	return gtk_popover_get_child (GTK_POPOVER (menu));
}

void
panel_menu_shell_append (GtkWidget *menu,
			 GtkWidget *item)
{
	gtk_box_append (GTK_BOX (panel_menu_box (menu)), item);
}

GList *
panel_menu_get_children (GtkWidget *menu)
{
	GList *children = NULL;
	GtkWidget *child;

	child = gtk_widget_get_first_child (panel_menu_box (menu));
	while (child) {
		children = g_list_prepend (children, child);
		child = gtk_widget_get_next_sibling (child);
	}

	return g_list_reverse (children);
}

void
panel_menu_item_set_drag_uri (GtkWidget  *item,
			      const char *uri,
			      const char *icon_name)
{
	GtkDragSource *source = gtk_drag_source_new ();
	GBytes *bytes;
	GdkContentProvider *provider;

	gtk_drag_source_set_actions (source, GDK_ACTION_COPY);

	bytes = g_bytes_new (uri, strlen (uri));
	provider = gdk_content_provider_new_for_bytes ("text/uri-list", bytes);
	g_bytes_unref (bytes);
	gtk_drag_source_set_content (source, provider);
	g_object_unref (provider);

	if (icon_name) {
		GdkPaintable *paintable;
		GtkIconTheme *theme = gtk_icon_theme_get_for_display
			(gtk_widget_get_display (item));
		GIcon *gicon = panel_gicon_from_icon_name (icon_name);
		paintable = GDK_PAINTABLE (gtk_icon_theme_lookup_by_gicon
			(theme, gicon, 32, 1, GTK_TEXT_DIR_LTR,
			 GTK_ICON_LOOKUP_NONE));
		if (paintable)
			gtk_drag_source_set_icon (source, paintable, 16, 16);
		g_clear_object (&gicon);
	}

	gtk_widget_add_controller (item, GTK_EVENT_CONTROLLER (source));
}

#ifdef GDK_WINDOWING_WAYLAND
#define PANEL_POPUP_LAYER_TOPLEVEL "panel-popup-layer-toplevel"
#define PANEL_POPUP_LAYER_TIMER "panel-popup-layer-timer"

static void
menu_popup_restore_layer (GtkWidget *popover, gpointer user_data)
{
	PanelToplevel *toplevel = PANEL_TOPLEVEL (user_data);

	gtk_layer_set_layer (GTK_WINDOW (toplevel), GTK_LAYER_SHELL_LAYER_TOP);

	guint *timer_id = g_object_get_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TIMER);
	if (timer_id) {
		g_source_remove (*timer_id);
		g_free (timer_id);
	}
	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TIMER, NULL);
	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TOPLEVEL, NULL);
}

static gboolean
menu_popup_layer_restore_timeout (gpointer user_data)
{
	GtkWidget *popover = GTK_WIDGET (user_data);
	PanelToplevel *toplevel = g_object_get_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TOPLEVEL);

	if (toplevel)
		gtk_layer_set_layer (GTK_WINDOW (toplevel), GTK_LAYER_SHELL_LAYER_TOP);

	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TIMER, NULL);
	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TOPLEVEL, NULL);
	return G_SOURCE_REMOVE;
}

static void
menu_popup_promote_layer (GtkWidget       *popover,
			  PanelToplevel   *toplevel)
{
	gtk_layer_set_layer (GTK_WINDOW (toplevel), GTK_LAYER_SHELL_LAYER_OVERLAY);

	guint *timer_id = g_object_get_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TIMER);
	if (timer_id) {
		g_source_remove (*timer_id);
		g_free (timer_id);
	}

	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TOPLEVEL, toplevel);
	g_signal_connect (popover, "closed", G_CALLBACK (menu_popup_restore_layer), toplevel);

	timer_id = g_new0 (guint, 1);
	*timer_id = g_timeout_add_seconds (30, menu_popup_layer_restore_timeout, popover);
	g_object_set_data (G_OBJECT (popover), PANEL_POPUP_LAYER_TIMER, timer_id);
}

static void
menu_popup_set_layer (GtkWidget *popover, GtkWidget *widget)
{
	PanelToplevel *toplevel = NULL;

	if (widget != NULL) {
		GtkWidget *panel_widget = gtk_widget_get_ancestor (widget, PANEL_TYPE_WIDGET);
		if (panel_widget)
			toplevel = PANEL_WIDGET (panel_widget)->toplevel;
	}

	if (toplevel)
		menu_popup_promote_layer (popover, toplevel);
}
#endif /* GDK_WINDOWING_WAYLAND */

void
panel_menu_popup_at_widget (GtkWidget       *menu,
			    GtkWidget       *widget,
			    GdkGravity      widget_anchor,
			    GdkGravity      menu_anchor,
			    const GdkRectangle *rect)
{
	GtkPositionType pos = GTK_POS_BOTTOM;
	GdkRectangle r;

#ifdef GDK_WINDOWING_WAYLAND
	menu_popup_set_layer (menu, widget);
#endif

	if (widget_anchor == GDK_GRAVITY_NORTH_WEST ||
	    widget_anchor == GDK_GRAVITY_NORTH ||
	    widget_anchor == GDK_GRAVITY_NORTH_EAST)
		pos = GTK_POS_TOP;
	else if (widget_anchor == GDK_GRAVITY_EAST ||
		 widget_anchor == GDK_GRAVITY_CENTER ||
		 widget_anchor == GDK_GRAVITY_WEST)
		pos = GTK_POS_RIGHT;
	else if (widget_anchor == GDK_GRAVITY_SOUTH_EAST ||
		 widget_anchor == GDK_GRAVITY_SOUTH ||
		 widget_anchor == GDK_GRAVITY_SOUTH_WEST)
		pos = GTK_POS_BOTTOM;

	if (rect)
		r = *rect;
	else {
		int w = gtk_widget_get_width (widget);
		int h = gtk_widget_get_height (widget);
		r = (GdkRectangle) { 0, 0, w > 0 ? w : 1, h > 0 ? h : 1 };
	}

	gtk_widget_set_parent (menu, widget);
	gtk_popover_set_pointing_to (GTK_POPOVER (menu), &r);
	gtk_popover_set_position (GTK_POPOVER (menu), pos);
	gtk_popover_popup (GTK_POPOVER (menu));
}

void
panel_menu_popup_at_point (GtkWidget *menu,
			   GtkWidget *widget,
			   double     x,
			   double     y)
{
	GdkRectangle r = { x, y, 1, 1 };

#ifdef GDK_WINDOWING_WAYLAND
	menu_popup_set_layer (menu, widget);
#endif

	gtk_widget_set_parent (menu, widget);
	gtk_popover_set_pointing_to (GTK_POPOVER (menu), &r);
	gtk_popover_set_position (GTK_POPOVER (menu), GTK_POS_RIGHT);
	gtk_popover_popup (GTK_POPOVER (menu));
}

void
panel_menu_popdown (GtkWidget *menu)
{
	gtk_popover_popdown (GTK_POPOVER (menu));
}

GtkWidget *
panel_menu_get_attach_widget (GtkWidget *menu)
{
	return g_object_get_data (G_OBJECT (menu), "panel-attach-widget");
}

void
panel_menu_attach_to_widget (GtkWidget *menu,
			     GtkWidget *widget)
{
	g_object_set_data (G_OBJECT (menu), "panel-attach-widget", widget);
}

void
panel_menu_set_screen (GtkWidget   *menu,
		       GdkDisplay *display)
{
	(void) menu;
	(void) display;
}

static gboolean
panel_menu_key_pressed (GtkEventControllerKey *controller,
			guint                   keyval,
			guint                   keycode,
			GdkModifierType         state,
			GtkWidget              *widget)
{
	if (keyval == GDK_KEY_Escape) {
		panel_menu_popdown (widget);
		return TRUE;
	}

	return FALSE;
}

gboolean
menu_dummy_button_press_event (GtkWidget      *menuitem,
			       GdkEvent       *event)
{
	return FALSE;
}
