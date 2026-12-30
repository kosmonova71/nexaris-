/*
 * panel-addto.c:
 *
 * Copyright (C) 2004 Vincent Untz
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
 *	Vincent Untz <vincent@vuntz.net>
 */

#include <config.h>
#include <string.h>

#include <glib/gi18n.h>
#include <gio/gio.h>

#include <nexarismenu-tree.h>

#include <libpanel-util/panel-glib.h>
#include <libpanel-util/panel-show.h>
#include <libpanel-util/panel-gtk.h>

#include "launcher.h"
#include "panel.h"
#include "drawer.h"
#include "panel-applets-manager.h"
#include "panel-applet-frame.h"
#include "panel-action-button.h"
#include "panel-menu-bar.h"
#include "panel-separator.h"
#include "panel-toplevel.h"
#include "panel-menu-button.h"
#include "panel-globals.h"
#include "panel-lockdown.h"
#include "panel-util.h"
#include "panel-profile.h"
#include "panel-addto.h"
#include "panel-icon-names.h"
#include "panel-schemas.h"
#include "panel-stock-icons.h"

#ifdef HAVE_X11
#include "xstuff.h"
#endif
#ifdef HAVE_WAYLAND
#ifdef HAVE_GTK4
#include <gdk/wayland/gdkwayland.h>
#else
#include <gdk/gdkwayland.h>
#endif
#endif

typedef struct {
	PanelWidget *panel_widget;

	GtkWidget    *addto_dialog;
	GtkWidget    *label;
	GtkWidget    *search_entry;
	GtkWidget    *back_button;
	GtkWidget          *add_button;
	GtkWidget          *list_view;
	GListStore        *applet_model;
	GtkFilterListModel *filter_applet_model;
	GtkCustomFilter    *applet_custom_filter;
	GListStore        *application_model;
	GtkFilterListModel *filter_application_model;
	GtkCustomFilter    *application_custom_filter;
	GtkFilterListModel *active_filter;

	NexarisMenuTree    *menu_tree;

	GSList       *applet_list;
	GSList       *application_list;
	GSList       *settings_list;

	gchar        *search_text;
	gchar        *applet_search_text;

	int           insertion_position;
} PanelAddtoDialog;

static GQuark panel_addto_dialog_quark = 0;

typedef enum {
	PANEL_ADDTO_APPLET,
	PANEL_ADDTO_ACTION,
	PANEL_ADDTO_LAUNCHER_MENU,
	PANEL_ADDTO_LAUNCHER,
	PANEL_ADDTO_LAUNCHER_NEW,
	PANEL_ADDTO_MENU,
	PANEL_ADDTO_MENUBAR,
	PANEL_ADDTO_SEPARATOR,
	PANEL_ADDTO_DRAWER
} PanelAddtoItemType;

typedef struct {
	PanelAddtoItemType     type;
	char                  *name;
	char                  *description;
	char                  *icon;
	PanelActionButtonType  action_type;
	char                  *launcher_path;
	char                  *menu_filename;
	char                  *menu_path;
	char                  *iid;
	gboolean               enabled;
	gboolean               static_data;
} PanelAddtoItemInfo;

typedef struct {
	GSList             *children;
	PanelAddtoItemInfo  item_info;
} PanelAddtoAppList;

#define PANEL_ADDTO_TYPE_ITEM (panel_addto_item_get_type ())
G_DECLARE_FINAL_TYPE (PanelAddtoItem, panel_addto_item, PANEL_ADDTO, ITEM, GObject)

struct _PanelAddtoItem {
	GObject             parent;
	PanelAddtoItemInfo *info;
	int                 depth;
};

G_DEFINE_TYPE (PanelAddtoItem, panel_addto_item, G_TYPE_OBJECT)

static void
panel_addto_item_init (PanelAddtoItem *item)
{
}

static void
panel_addto_item_class_init (PanelAddtoItemClass *klass)
{
}

static PanelAddtoItem *
panel_addto_item_new (PanelAddtoItemInfo *info,
		      int                 depth)
{
	PanelAddtoItem *item = g_object_new (PANEL_ADDTO_TYPE_ITEM, NULL);

	item->info  = info;
	item->depth = depth;

	return item;
}

static PanelAddtoItemInfo special_addto_items [] = {

	{ PANEL_ADDTO_LAUNCHER_NEW,
	  N_("Custom Application Launcher"),
	  N_("Create a new launcher"),
	  PANEL_ICON_LAUNCHER,
	  PANEL_ACTION_NONE,
	  NULL,
	  NULL,
	  NULL,
	  "LAUNCHER:ASK",
	  TRUE,
	  TRUE },

	{ PANEL_ADDTO_LAUNCHER_MENU,
	  N_("Application Launcher..."),
	  N_("Copy a launcher from the applications menu"),
	  PANEL_ICON_LAUNCHER,
	  PANEL_ACTION_NONE,
	  NULL,
	  NULL,
	  NULL,
	  "LAUNCHER:MENU",
	  TRUE,
	  TRUE }

};

static PanelAddtoItemInfo internal_addto_items [] = {

	{ PANEL_ADDTO_MENU,
	  N_("Compact Menu"),
	  N_("A compact menu"),
	  PANEL_ICON_MAIN_MENU,
	  PANEL_ACTION_NONE,
	  NULL,
	  NULL,
	  NULL,
	  "MENU:MAIN",
	  TRUE,
	  TRUE },

	{ PANEL_ADDTO_MENUBAR,
	  N_("Classic Menu"),
	  N_("The classic Applications, Places and System menu bar"),
	  PANEL_ICON_MAIN_MENU,
	  PANEL_ACTION_NONE,
	  NULL,
	  NULL,
	  NULL,
	  "MENUBAR:NEW",
	  TRUE,
	  TRUE },

	{ PANEL_ADDTO_SEPARATOR,
	  N_("Separator"),
	  N_("A separator to organize the panel items"),
	  PANEL_ICON_SEPARATOR,
	  PANEL_ACTION_NONE,
	  NULL,
	  NULL,
	  NULL,
	  "SEPARATOR:NEW",
	  TRUE,
	  TRUE },

	{ PANEL_ADDTO_DRAWER,
	  N_("Drawer"),
	  N_("A pop out drawer to store other items in"),
	  PANEL_ICON_DRAWER,
	  PANEL_ACTION_NONE,
	  NULL,
	  NULL,
	  NULL,
	  "DRAWER:NEW",
	  TRUE,
	  TRUE }
};

enum {
	PANEL_ADDTO_RESPONSE_BACK,
	PANEL_ADDTO_RESPONSE_ADD
};

static void panel_addto_present_applications (PanelAddtoDialog *dialog);
static void panel_addto_present_applets      (PanelAddtoDialog *dialog);
static void panel_addto_set_model (PanelAddtoDialog *dialog,
				     GtkFilterListModel *filter);
static void panel_addto_add_item (PanelAddtoDialog   *dialog,
				  PanelAddtoItemInfo *item_info);
static void panel_addto_add_selected (PanelAddtoDialog *dialog);
static gboolean panel_addto_filter_func (gpointer item,
					 gpointer user_data);
static void panel_addto_selection_changed (GtkSingleSelection *selection,
					   GParamSpec         *pspec,
					   PanelAddtoDialog   *dialog);

static int
panel_addto_applet_info_sort_func (PanelAddtoItemInfo *a,
				   PanelAddtoItemInfo *b)
{
	return g_utf8_collate (a->name, b->name);
}

static GSList *
panel_addto_prepend_internal_applets (GSList *list)
{
	static gboolean       translated = FALSE;
	gsize                 i;
	PanelActionButtonType p;

	for (i = 0; i < G_N_ELEMENTS (internal_addto_items); i++) {
		if (!translated) {
			internal_addto_items [i].name        = _(internal_addto_items [i].name);
			internal_addto_items [i].description = _(internal_addto_items [i].description);
		}

                list = g_slist_prepend (list, &internal_addto_items [i]);
        }

	translated = TRUE;

	for (p = PANEL_ACTION_LOCK; p < PANEL_ACTION_LAST; p++) {
		PanelAddtoItemInfo *info;

		if (panel_action_get_is_disabled (p))
			continue;

		info              = g_new0 (PanelAddtoItemInfo, 1);
		info->type        = PANEL_ADDTO_ACTION;
		info->action_type = p;
		info->name        = g_strdup (panel_action_get_text (p));
		info->description = g_strdup (panel_action_get_tooltip (p));
		info->icon        = g_strdup (panel_action_get_icon_name (p));
		info->iid         = g_strdup (panel_action_get_drag_id (p));
		info->enabled     = TRUE;
		info->static_data = FALSE;

		list = g_slist_prepend (list, info);
	}

        return list;
}

static char *
panel_addto_make_text (const char *name,
		       const char *desc)
{
	const char *real_name;
	char       *result;

	real_name = name ? name : _("(empty)");

	if (!PANEL_GLIB_STR_EMPTY (desc)) {
		result = g_markup_printf_escaped ("<span weight=\"bold\">%s</span>\n%s",
						  real_name, desc);
	} else {
		result = g_markup_printf_escaped ("<span weight=\"bold\">%s</span>",
						  real_name);
	}

	return result;
}

static char *
panel_addto_drag_payload_for (PanelAddtoItemInfo *data)
{
	char *payload;

	if (data == NULL || panel_lockdown_get_locked_down ())
		return NULL;

	switch (data->type) {
	case PANEL_ADDTO_LAUNCHER: {
		char *uri;

		uri = g_filename_to_uri (data->launcher_path, NULL, NULL);
		return uri;
	}
	case PANEL_ADDTO_APPLET:
		return panel_dnd_pack_internal ("applet-iid", data->iid);
	case PANEL_ADDTO_LAUNCHER_MENU:
		return NULL;
	case PANEL_ADDTO_MENU: {
		char *iid;

		if (data->iid == NULL) {
			iid = g_strdup_printf ("MENU:%s/%s",
					       data->menu_filename,
					       data->menu_path);
		} else {
			iid = g_strdup (data->iid);
		}
		payload = panel_dnd_pack_internal ("applet-internal", iid);
		g_free (iid);
		return payload;
	}
	default:
		return panel_dnd_pack_internal ("applet-internal", data->iid);
	}
}

static GdkContentProvider *
panel_addto_drag_prepare (GtkDragSource *source,
			  double         x,
			  double         y,
			  gpointer       user_data)
{
	GtkWidget        *row = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (source));
	PanelAddtoItem   *item;
	PanelAddtoItemInfo *info;
	char             *payload;
	GValue            value = G_VALUE_INIT;

	item = g_object_get_data (G_OBJECT (row), "addto-item");
	info = item ? item->info : NULL;

	payload = panel_addto_drag_payload_for (info);
	if (payload == NULL)
		return NULL;

	g_value_init (&value, G_TYPE_STRING);
	g_value_set_string (&value, payload);
	g_free (payload);

	return gdk_content_provider_new_for_value (&value);
}

static void
panel_addto_drag_begin (GtkDragSource *source,
			GtkDragIcon   *icon,
			gpointer       user_data)
{
	GtkWidget        *row = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (source));
	PanelAddtoItem   *item;
	PanelAddtoItemInfo *info;
	GtkWidget        *image;

	item = g_object_get_data (G_OBJECT (row), "addto-item");
	info = item ? item->info : NULL;

	if (info && info->icon) {
		image = gtk_image_new_from_icon_name (info->icon);
		gtk_drag_icon_set_child (icon, image);
	}
}

static void
panel_addto_row_activated (GtkGesture       *gesture,
			   int              n_press,
			   double           x,
			   double           y,
			   PanelAddtoDialog *dialog)
{
	GtkWidget        *row  = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));
	PanelAddtoItem   *item;
	PanelAddtoItemInfo *info;

	if (n_press != 2)
		return;

	item = g_object_get_data (G_OBJECT (row), "addto-item");
	info = item ? item->info : NULL;

	if (info != NULL)
		panel_addto_add_item (dialog, info);
}

static GSList *
panel_addto_query_applets (GSList *list)
{
	GList *applet_list, *l;

	applet_list = nexaris_panel_applets_manager_get_applets ();

	for (l = applet_list; l; l = g_list_next (l)) {
		NexarisPanelAppletInfo *info;
		const char *iid, *name, *description, *icon;
		gboolean enabled;
		PanelAddtoItemInfo *applet;

		info = (NexarisPanelAppletInfo *)l->data;

		iid = nexaris_panel_applet_info_get_iid (info);
		name = nexaris_panel_applet_info_get_name (info);
		description = nexaris_panel_applet_info_get_description (info);
		icon = nexaris_panel_applet_info_get_icon (info);

		if (!name || panel_lockdown_is_applet_disabled (iid)) {
			continue;
		}

		enabled = TRUE;
#ifdef HAVE_X11
		if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()) &&
		    !nexaris_panel_applet_info_get_x11_supported (info)) {
			enabled = FALSE;
			description = _("Not compatible with X11");
		}
#endif
#ifdef HAVE_WAYLAND
		if (GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ()) &&
		    !nexaris_panel_applet_info_get_wayland_supported (info)) {
			enabled = FALSE;
			description = _("Not compatible with Wayland");
		}
#endif

		applet = g_new0 (PanelAddtoItemInfo, 1);
		applet->type = PANEL_ADDTO_APPLET;
		applet->name = g_strdup (name);
		applet->description = g_strdup (description);
		applet->icon = g_strdup (icon);
		applet->iid = g_strdup (iid);
		applet->enabled = enabled;
		applet->static_data = FALSE;

		list = g_slist_prepend (list, applet);
	}

	g_list_free (applet_list);

	return list;
}

static void
panel_addto_append_item (PanelAddtoDialog *dialog,
			 GListStore        *model,
			 PanelAddtoItemInfo *applet)
{
	PanelAddtoItem *item;

	item = panel_addto_item_new (applet, 0);
	g_list_store_append (model, item);
	g_object_unref (item);
}

static void
panel_addto_append_special_applets (PanelAddtoDialog *dialog,
				    GListStore *model)
{
	static gboolean translated = FALSE;
	gsize i;

	for (i = 0; i < G_N_ELEMENTS (special_addto_items); i++) {
		if (!translated) {
			special_addto_items [i].name = _(special_addto_items [i].name);
			special_addto_items [i].description = _(special_addto_items [i].description);
		}

		if (special_addto_items [i].type == PANEL_ADDTO_LAUNCHER_NEW
		    && panel_lockdown_get_disable_command_line ())
			continue;

		panel_addto_append_item (dialog, model, &special_addto_items [i]);
	}

	translated = TRUE;
}

static void
panel_addto_make_applet_model (PanelAddtoDialog *dialog)
{
	GListStore *model;
	GSList     *l;

	if (dialog->filter_applet_model != NULL)
		return;

	if (panel_profile_id_lists_are_writable ()) {
		dialog->applet_list = panel_addto_query_applets (dialog->applet_list);
		dialog->applet_list = panel_addto_prepend_internal_applets (dialog->applet_list);
	}

	dialog->applet_list = g_slist_sort (dialog->applet_list,
					    (GCompareFunc) panel_addto_applet_info_sort_func);

	model = g_list_store_new (PANEL_ADDTO_TYPE_ITEM);

	if (panel_profile_id_lists_are_writable ()) {
		panel_addto_append_special_applets (dialog, model);
		if (dialog->applet_list)
			panel_addto_append_item (dialog, model, NULL);
	}

	for (l = dialog->applet_list; l; l = l->next)
		panel_addto_append_item (dialog, model, l->data);

	dialog->applet_model = model;
	dialog->applet_custom_filter = gtk_custom_filter_new (panel_addto_filter_func,
								     dialog, NULL);
	dialog->filter_applet_model = gtk_filter_list_model_new (G_LIST_MODEL (model),
							       GTK_FILTER (dialog->applet_custom_filter));
	g_object_unref (dialog->applet_custom_filter);
}

static void panel_addto_make_application_list (GSList             **parent_list,
					       NexarisMenuTreeDirectory  *directory,
					       const char          *filename);

static void
panel_addto_prepend_directory (GSList             **parent_list,
			       NexarisMenuTreeDirectory  *directory,
			       const char          *filename)
{
	PanelAddtoAppList *data;
	GIcon              *gicon;

	data = g_new0 (PanelAddtoAppList, 1);
	gicon = nexarismenu_tree_directory_get_icon (directory);

	data->item_info.type          = PANEL_ADDTO_MENU;
	data->item_info.name          = g_strdup (nexarismenu_tree_directory_get_name (directory));
	data->item_info.description   = g_strdup (nexarismenu_tree_directory_get_comment (directory));
	data->item_info.icon          = gicon ? g_icon_to_string(gicon) : g_strdup(PANEL_ICON_UNKNOWN);
	data->item_info.menu_filename = g_strdup (filename);
	data->item_info.menu_path     = nexarismenu_tree_directory_make_path (directory, NULL);
	data->item_info.enabled       = TRUE;
	data->item_info.static_data   = FALSE;

	/* We should set the iid here to something and do
	 * iid = g_strdup_printf ("MENU:%s", tfr->name)
	 * but this means we'd have to free the iid later
	 * and this would complexify too much the free
	 * function.
	 * So the iid is built when we select the row.
	 */

	*parent_list = g_slist_prepend (*parent_list, data);

	panel_addto_make_application_list (&data->children, directory, filename);
}

static void
panel_addto_prepend_entry (GSList         **parent_list,
			   NexarisMenuTreeEntry  *entry,
			   const char      *filename)
{
	PanelAddtoAppList *data;
	GDesktopAppInfo    *ginfo;
	GIcon              *gicon;

	ginfo = nexarismenu_tree_entry_get_app_info (entry);
	gicon = g_app_info_get_icon(G_APP_INFO(ginfo));

	data = g_new0 (PanelAddtoAppList, 1);

	data->item_info.type          = PANEL_ADDTO_LAUNCHER;
	data->item_info.name          = g_strdup (g_app_info_get_display_name(G_APP_INFO(ginfo)));
	data->item_info.description   = g_strdup (g_app_info_get_description(G_APP_INFO(ginfo)));
	data->item_info.icon          = gicon ? g_icon_to_string(gicon) : g_strdup(PANEL_ICON_UNKNOWN);
	data->item_info.launcher_path = g_strdup (nexarismenu_tree_entry_get_desktop_file_path (entry));
	data->item_info.enabled       = TRUE;
	data->item_info.static_data   = FALSE;

	*parent_list = g_slist_prepend (*parent_list, data);
}

static void
panel_addto_prepend_alias (GSList         **parent_list,
			   NexarisMenuTreeAlias  *alias,
			   const char      *filename)
{
	gpointer item;

	switch (nexarismenu_tree_alias_get_aliased_item_type (alias)) {
	case NEXARIS_MENU_TREE_ITEM_DIRECTORY:
		item = nexarismenu_tree_alias_get_directory(alias);
		panel_addto_prepend_directory (parent_list,
				item,
				filename);
		nexarismenu_tree_item_unref (item);
		break;

	case NEXARIS_MENU_TREE_ITEM_ENTRY:
		item = nexarismenu_tree_alias_get_aliased_entry(alias);
		panel_addto_prepend_entry (parent_list,
				item,
				filename);
		nexarismenu_tree_item_unref (item);
		break;

	default:
		break;
	}
}

static void
panel_addto_make_application_list (GSList             **parent_list,
				   NexarisMenuTreeDirectory  *directory,
				   const char          *filename)
{
	NexarisMenuTreeIter *iter;
	iter = nexarismenu_tree_directory_iter (directory);
	NexarisMenuTreeItemType type;
	while ((type = nexarismenu_tree_iter_next (iter)) != NEXARIS_MENU_TREE_ITEM_INVALID) {
		gpointer item;
		switch (type) {
		case NEXARIS_MENU_TREE_ITEM_DIRECTORY:
			item = nexarismenu_tree_iter_get_directory(iter);
			panel_addto_prepend_directory (parent_list, item, filename);
			nexarismenu_tree_item_unref (item);
			break;

		case NEXARIS_MENU_TREE_ITEM_ENTRY:
			item = nexarismenu_tree_iter_get_entry (iter);
			panel_addto_prepend_entry (parent_list, item, filename);
			nexarismenu_tree_item_unref (item);
			break;

		case NEXARIS_MENU_TREE_ITEM_ALIAS:
			item = nexarismenu_tree_iter_get_alias(iter);
			panel_addto_prepend_alias (parent_list, item, filename);
			nexarismenu_tree_item_unref (item);
			break;
		default:
			break;
		}
	}
	nexarismenu_tree_iter_unref (iter);

	*parent_list = g_slist_reverse (*parent_list);
}

static void
panel_addto_populate_application_model (GListStore  *store,
                                        GSList      *app_list,
                                        int          depth)
{
	GSList *app;

	for (app = app_list; app != NULL; app = app->next) {
		PanelAddtoAppList *data = app->data;
		PanelAddtoItem    *item;

		item = panel_addto_item_new (&(data->item_info), depth);
		g_list_store_append (store, item);
		g_object_unref (item);

		if (data->children != NULL)
			panel_addto_populate_application_model (store,
								data->children,
								depth + 1);
	}
}

static void panel_addto_make_application_model(PanelAddtoDialog* dialog)
{
	GListStore* store;
	NexarisMenuTree* tree;
	NexarisMenuTreeDirectory* root;
	GError *error = NULL;

	if (dialog->filter_application_model != NULL)
		return;

	store = g_list_store_new (PANEL_ADDTO_TYPE_ITEM);

	tree = nexarismenu_tree_new ("nexaris-applications.menu", NEXARIS_MENU_TREE_FLAGS_SORT_DISPLAY_NAME);
	if (! nexarismenu_tree_load_sync (tree, &error)) {
		g_warning("Applications menu tree loading got error:%s\n", error->message);
		g_error_free(error);
		error = NULL;
		g_clear_object(&tree);
	}

	if ((root = nexarismenu_tree_get_root_directory (tree)) != NULL )
	{
		panel_addto_make_application_list(&dialog->application_list, root, "nexaris-applications.menu");
		panel_addto_populate_application_model(store, dialog->application_list, 0);

		nexarismenu_tree_item_unref(root);
	}

	g_clear_object(&tree);

	tree = nexarismenu_tree_new ("nexaris-settings.menu", NEXARIS_MENU_TREE_FLAGS_SORT_DISPLAY_NAME);
	if (! nexarismenu_tree_load_sync (tree, &error)) {
		g_warning("Settings menu tree loading got error:%s\n", error->message);
		g_error_free(error);
		error = NULL;
		g_clear_object(&tree);
	}

	if ((root = nexarismenu_tree_get_root_directory(tree)))
	{
		{
			PanelAddtoItem *sep = panel_addto_item_new (NULL, 0);
			g_list_store_append (store, sep);
			g_object_unref (sep);
		}

		panel_addto_make_application_list(&dialog->settings_list, root, "nexaris-settings.menu");
		panel_addto_populate_application_model(store, dialog->settings_list, 0);

		nexarismenu_tree_item_unref(root);
	}

	g_object_unref(tree);

	dialog->application_model = store;
	dialog->application_custom_filter = gtk_custom_filter_new (panel_addto_filter_func,
								       dialog, NULL);
	dialog->filter_application_model = gtk_filter_list_model_new (G_LIST_MODEL (store),
							       GTK_FILTER (dialog->application_custom_filter));
	g_object_unref (dialog->application_custom_filter);
}

static void
panel_addto_add_item (PanelAddtoDialog   *dialog,
	 	      PanelAddtoItemInfo *item_info)
{
	g_assert (item_info != NULL);

	switch (item_info->type) {
	case PANEL_ADDTO_APPLET:
		nexaris_panel_applet_frame_create (dialog->panel_widget->toplevel,
					   dialog->insertion_position,
					   item_info->iid);
		break;
	case PANEL_ADDTO_ACTION:
		panel_action_button_create (dialog->panel_widget->toplevel,
					    dialog->insertion_position,
					    item_info->action_type);
		break;
	case PANEL_ADDTO_LAUNCHER_MENU:
		panel_addto_present_applications (dialog);
		break;
	case PANEL_ADDTO_LAUNCHER:
		panel_launcher_create (dialog->panel_widget->toplevel,
				       dialog->insertion_position,
				       item_info->launcher_path);
		break;
	case PANEL_ADDTO_LAUNCHER_NEW:
		ask_about_launcher (NULL, dialog->panel_widget,
				    dialog->insertion_position, FALSE);
		break;
	case PANEL_ADDTO_MENU:
		panel_menu_button_create (dialog->panel_widget->toplevel,
					  dialog->insertion_position,
					  item_info->menu_filename,
					  item_info->menu_path,
					  item_info->menu_path != NULL,
					  item_info->name);
		break;
	case PANEL_ADDTO_MENUBAR:
		panel_menu_bar_create (dialog->panel_widget->toplevel,
				       dialog->insertion_position);
		break;
	case PANEL_ADDTO_SEPARATOR:
		panel_separator_create (dialog->panel_widget->toplevel,
					dialog->insertion_position);
		break;
	case PANEL_ADDTO_DRAWER:
		panel_drawer_create (dialog->panel_widget->toplevel,
				     dialog->insertion_position,
				     NULL, FALSE, NULL);
		break;
	}
}

static void
panel_addto_dialog_response (GtkWidget *widget_dialog,
			     guint response_id,
			     PanelAddtoDialog *dialog)
{
	switch (response_id) {
	case GTK_RESPONSE_HELP:
		panel_show_help (gtk_widget_get_display (GTK_WIDGET (dialog->addto_dialog)),
				 "nexaris-user-guide", "gospanel-15", NULL);
		break;

	case PANEL_ADDTO_RESPONSE_ADD:
		panel_addto_add_selected (dialog);
		break;

	case PANEL_ADDTO_RESPONSE_BACK:
		/* This response only happens when we're showing the
		 * application list and the user wants to go back to the
		 * applet list. */
		panel_addto_present_applets (dialog);
		break;

	case GTK_RESPONSE_CLOSE:
		gtk_window_destroy (GTK_WINDOW (widget_dialog));
		break;

	default:
		break;
	}
}

static void
panel_addto_dialog_destroy (GtkWidget *widget_dialog,
			    PanelAddtoDialog *dialog)
{
	panel_toplevel_pop_autohide_disabler (PANEL_TOPLEVEL (dialog->panel_widget->toplevel));
	g_object_set_qdata (G_OBJECT (dialog->panel_widget->toplevel),
			    panel_addto_dialog_quark,
			    NULL);
}

static void
panel_addto_present_applications (PanelAddtoDialog *dialog)
{
	if (dialog->filter_application_model == NULL)
		panel_addto_make_application_model (dialog);
	panel_addto_set_model (dialog, dialog->filter_application_model);
	gtk_window_set_focus (GTK_WINDOW (dialog->addto_dialog),
			      dialog->search_entry);
	gtk_widget_set_sensitive (dialog->back_button, TRUE);

	g_free (dialog->applet_search_text);
	dialog->applet_search_text = g_strdup (gtk_editable_get_text (GTK_EDITABLE (dialog->search_entry)));
	/* show everything */
	gtk_editable_set_text (GTK_EDITABLE (dialog->search_entry), "");
}

static void
panel_addto_present_applets (PanelAddtoDialog *dialog)
{
	if (dialog->filter_applet_model == NULL)
		panel_addto_make_applet_model (dialog);
	panel_addto_set_model (dialog, dialog->filter_applet_model);
	gtk_window_set_focus (GTK_WINDOW (dialog->addto_dialog),
			      dialog->search_entry);
	gtk_widget_set_sensitive (dialog->back_button, FALSE);

	if (dialog->applet_search_text) {
		gtk_editable_set_text (GTK_EDITABLE (dialog->search_entry),
				      dialog->applet_search_text);
		gtk_editable_set_position (GTK_EDITABLE (dialog->search_entry), -1);
		g_clear_pointer (&dialog->applet_search_text, g_free);
	}
}

static void
panel_addto_dialog_free_item_info (PanelAddtoItemInfo *item_info)
{
	if (item_info == NULL || item_info->static_data)
		return;

	g_clear_pointer (&item_info->name, g_free);
	g_clear_pointer (&item_info->description, g_free);
	g_clear_pointer (&item_info->icon, g_free);
	g_clear_pointer (&item_info->iid, g_free);
	g_clear_pointer (&item_info->launcher_path, g_free);
	g_clear_pointer (&item_info->menu_filename, g_free);
	g_clear_pointer (&item_info->menu_path, g_free);
}

static void
panel_addto_dialog_free_application_list (GSList *application_list)
{
	PanelAddtoAppList *data;
	GSList            *app;

	if (application_list == NULL)
		return;

	for (app = application_list; app != NULL; app = app->next) {
		data = app->data;
		if (data->children) {
			panel_addto_dialog_free_application_list (data->children);
		}
		panel_addto_dialog_free_item_info (&data->item_info);
		g_free (data);
	}
	g_slist_free (application_list);
}

static void
panel_addto_name_notify (GSettings        *settings,
			 gchar            *key,
			 PanelAddtoDialog *dialog);

static void
panel_addto_dialog_free (PanelAddtoDialog *dialog)
{
	GSList      *item;

	g_signal_handlers_disconnect_by_func(dialog->panel_widget->toplevel->settings,
					     G_CALLBACK (panel_addto_name_notify),
					     dialog);

	g_free (dialog->search_text);
	g_free (dialog->applet_search_text);

	if (dialog->addto_dialog)
		gtk_window_destroy (GTK_WINDOW (dialog->addto_dialog));
	dialog->addto_dialog = NULL;

	/* Free the item models before the PanelAddtoItemInfo structs they
	 * reference, so no live PanelAddtoItem is left pointing at freed
	 * memory. */
	g_clear_object (&dialog->filter_applet_model);
	g_clear_object (&dialog->applet_model);
	g_clear_object (&dialog->filter_application_model);
	g_clear_object (&dialog->application_model);
	g_clear_object (&dialog->menu_tree);

	for (item = dialog->applet_list; item != NULL; item = item->next) {
		PanelAddtoItemInfo *applet;

		applet = (PanelAddtoItemInfo *) item->data;
		if (!applet->static_data) {
			panel_addto_dialog_free_item_info (applet);
			g_free (applet);
		}
	}
	g_slist_free (dialog->applet_list);

	panel_addto_dialog_free_application_list (dialog->application_list);
	panel_addto_dialog_free_application_list (dialog->settings_list);

	g_free (dialog);
}

static void
panel_addto_name_change (PanelAddtoDialog *dialog,
			 const char       *name)
{
	char *title;
	char *label;

	label = NULL;

	if (!PANEL_GLIB_STR_EMPTY (name))
		label = g_strdup_printf (_("Find an _item to add to \"%s\":"),
					 name);

	if (panel_toplevel_get_is_attached (dialog->panel_widget->toplevel)) {
		title = g_strdup_printf (_("Add to Drawer"));
		if (label == NULL)
			label = g_strdup (_("Find an _item to add to the drawer:"));
	} else {
		title = g_strdup_printf (_("Add to Panel"));
		if (label == NULL)
			label = g_strdup (_("Find an _item to add to the panel:"));
	}

	gtk_window_set_title (GTK_WINDOW (dialog->addto_dialog), title);
	g_free (title);

	gtk_label_set_text_with_mnemonic (GTK_LABEL (dialog->label), label);
	g_free (label);
}

static void
panel_addto_name_notify (GSettings        *settings,
			 gchar            *key,
			 PanelAddtoDialog *dialog)
{
	gchar *name = g_settings_get_string (settings, key);
	panel_addto_name_change (dialog, name);
	g_free (name);
}

static gboolean
panel_addto_filter_func (gpointer item,
			 gpointer user_data)
{
	PanelAddtoDialog   *dialog = user_data;
	PanelAddtoItem     *aitem = item;
	PanelAddtoItemInfo *data   = aitem->info;

	if (!dialog->search_text || !dialog->search_text[0])
		return TRUE;

	if (data == NULL)
		return FALSE;

	/* Keep top-level items visible while searching, as before */
	if (aitem->depth == 0)
		return TRUE;

	return (panel_g_utf8_strstrcase (data->name,
					 dialog->search_text) != NULL ||
	        panel_g_utf8_strstrcase (data->description,
					 dialog->search_text) != NULL);
}

static PanelAddtoItemInfo *
panel_addto_get_selected_info (PanelAddtoDialog *dialog)
{
	GtkSelectionModel *selection;
	guint               pos;
	PanelAddtoItem     *item;
	PanelAddtoItemInfo *info;

	selection = gtk_list_view_get_model (GTK_LIST_VIEW (dialog->list_view));
	if (selection == NULL || dialog->active_filter == NULL)
		return NULL;

	pos = gtk_single_selection_get_selected (GTK_SINGLE_SELECTION (selection));
	if (pos == GTK_INVALID_LIST_POSITION)
		return NULL;

	item = g_list_model_get_item (G_LIST_MODEL (dialog->active_filter), pos);
	if (item == NULL)
		return NULL;

	info = item->info;
	g_object_unref (item);

	return info;
}

static void
panel_addto_add_selected (PanelAddtoDialog *dialog)
{
	PanelAddtoItemInfo *data = panel_addto_get_selected_info (dialog);

	if (data != NULL)
		panel_addto_add_item (dialog, data);
}

static void
panel_addto_set_model (PanelAddtoDialog   *dialog,
		       GtkFilterListModel *filter)
{
	GtkSingleSelection *selection;

	dialog->active_filter = filter;

	selection = gtk_single_selection_new (G_LIST_MODEL (filter));
	g_signal_connect (selection, "notify::selected",
			  G_CALLBACK (panel_addto_selection_changed), dialog);
	gtk_list_view_set_model (GTK_LIST_VIEW (dialog->list_view),
				 GTK_SELECTION_MODEL (selection));
	g_object_unref (selection);
}

static void
panel_addto_search_entry_changed (GtkWidget        *entry,
				  PanelAddtoDialog *dialog)
{
	char *new_text;

	new_text = g_strdup (gtk_editable_get_text (GTK_EDITABLE (dialog->search_entry)));
	g_strchomp (new_text);

	if (dialog->search_text &&
	    g_utf8_collate (new_text, dialog->search_text) == 0) {
		g_free (new_text);
		return;
	}

	g_free (dialog->search_text);
	dialog->search_text = new_text;

	if (dialog->applet_custom_filter)
		gtk_filter_changed (GTK_FILTER (dialog->applet_custom_filter),
				     GTK_FILTER_CHANGE_DIFFERENT);
	if (dialog->application_custom_filter)
		gtk_filter_changed (GTK_FILTER (dialog->application_custom_filter),
				     GTK_FILTER_CHANGE_DIFFERENT);

	/* Select the first visible item */
	{
		GtkSelectionModel *selection;

		selection = gtk_list_view_get_model (GTK_LIST_VIEW (dialog->list_view));
		if (selection != NULL &&
		    g_list_model_get_n_items (G_LIST_MODEL (selection)) > 0)
			gtk_single_selection_set_selected (GTK_SINGLE_SELECTION (selection), 0);
	}
}

static void
panel_addto_search_entry_activated (GtkWidget        *entry,
				    PanelAddtoDialog *dialog)
{
	g_signal_emit_by_name (dialog->addto_dialog, "response",
				PANEL_ADDTO_RESPONSE_ADD);
}

static void
panel_addto_selection_changed (GtkSingleSelection *selection,
			       GParamSpec         *pspec,
			       PanelAddtoDialog   *dialog)
{
	PanelAddtoItemInfo *data;

	data = panel_addto_get_selected_info (dialog);

	if (data == NULL) {
		gtk_widget_set_sensitive (GTK_WIDGET (dialog->add_button),
					  FALSE);
		return;
	}

	gtk_widget_set_sensitive (GTK_WIDGET (dialog->add_button), TRUE);

	if (data->type == PANEL_ADDTO_LAUNCHER_MENU)
		gtk_button_set_icon_name (GTK_BUTTON (dialog->add_button), "go-next");
	else
		gtk_button_set_icon_name (GTK_BUTTON (dialog->add_button), "list-add");
}

static void
panel_addto_list_item_setup (GtkSignalListItemFactory *factory,
			     GtkListItem               *list_item,
			     gpointer                   user_data)
{
	GtkWidget        *row     = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget        *image   = gtk_image_new ();
	GtkWidget        *label   = gtk_label_new (NULL);
	GtkWidget        *sep     = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
	GtkDragSource    *source;
	GtkGesture       *gesture;

	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_widget_set_hexpand (label, TRUE);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_valign (sep, GTK_ALIGN_CENTER);

	gtk_box_append (GTK_BOX (row), image);
	gtk_box_append (GTK_BOX (row), label);
	gtk_box_append (GTK_BOX (row), sep);
	gtk_widget_set_visible (sep, FALSE);

	g_object_set_data (G_OBJECT (row), "image", image);
	g_object_set_data (G_OBJECT (row), "label", label);
	g_object_set_data (G_OBJECT (row), "separator", sep);

	source = gtk_drag_source_new ();
	gtk_drag_source_set_actions (source, GDK_ACTION_COPY);
	gtk_widget_add_controller (row, GTK_EVENT_CONTROLLER (source));
	g_signal_connect (source, "prepare",
			  G_CALLBACK (panel_addto_drag_prepare), NULL);
	g_signal_connect (source, "drag-begin",
			  G_CALLBACK (panel_addto_drag_begin), NULL);

	gesture = gtk_gesture_click_new ();
	gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
	gtk_widget_add_controller (row, GTK_EVENT_CONTROLLER (gesture));
	g_signal_connect (gesture, "pressed",
			  G_CALLBACK (panel_addto_row_activated),
			  user_data);

	gtk_list_item_set_child (list_item, row);
}

static void
panel_addto_list_item_bind (GtkSignalListItemFactory *factory,
			    GtkListItem               *list_item,
			    gpointer                   user_data)
{
	PanelAddtoItem     *item = gtk_list_item_get_item (list_item);
	GtkWidget          *row  = gtk_list_item_get_child (list_item);
	GtkWidget          *image;
	GtkWidget          *label;
	GtkWidget          *sep;
	PanelAddtoItemInfo *info;
	char               *text;

	image = g_object_get_data (G_OBJECT (row), "image");
	label = g_object_get_data (G_OBJECT (row), "label");
	sep   = g_object_get_data (G_OBJECT (row), "separator");

	info = item->info;

	g_object_set_data (G_OBJECT (row), "addto-item", item);
	gtk_widget_set_margin_start (row, item->depth * 12);

	if (info == NULL) {
		gtk_widget_set_visible (sep, TRUE);
		gtk_widget_set_visible (image, FALSE);
		gtk_widget_set_visible (label, FALSE);
		gtk_widget_set_sensitive (row, FALSE);
		return;
	}

	gtk_widget_set_visible (sep, FALSE);
	gtk_widget_set_visible (image, TRUE);
	gtk_widget_set_visible (label, TRUE);
	gtk_widget_set_sensitive (row, info->enabled);

	if (info->icon)
		gtk_image_set_from_icon_name (GTK_IMAGE (image), info->icon);
	else
		gtk_image_clear (GTK_IMAGE (image));

	text = panel_addto_make_text (info->name, info->description);
	gtk_label_set_markup (GTK_LABEL (label), text);
	g_free (text);
}

static void
panel_addto_list_item_unbind (GtkSignalListItemFactory *factory,
			      GtkListItem               *list_item,
			      gpointer                   user_data)
{
	GtkWidget *row  = gtk_list_item_get_child (list_item);
	GtkWidget *image;
	GtkWidget *label;
	GtkWidget *sep;

	g_object_set_data (G_OBJECT (row), "addto-item", NULL);
	gtk_widget_set_margin_start (row, 0);
	gtk_widget_set_sensitive (row, TRUE);

	image = g_object_get_data (G_OBJECT (row), "image");
	label = g_object_get_data (G_OBJECT (row), "label");
	sep   = g_object_get_data (G_OBJECT (row), "separator");

	gtk_widget_set_visible (sep, FALSE);
	gtk_widget_set_visible (image, TRUE);
	gtk_widget_set_visible (label, TRUE);
	gtk_image_clear (GTK_IMAGE (image));
	gtk_label_set_text (GTK_LABEL (label), "");
}

static PanelAddtoDialog *
panel_addto_dialog_new (PanelWidget *panel_widget)
{
	PanelAddtoDialog *dialog;
	GtkWidget *dialog_vbox;
	GtkWidget *inner_vbox;
	GtkWidget *find_hbox;
	GtkWidget *sw;
	GtkListItemFactory       *factory;

	dialog = g_new0 (PanelAddtoDialog, 1);

	g_object_set_qdata_full (G_OBJECT (panel_widget->toplevel),
				 panel_addto_dialog_quark,
				 dialog,
				 (GDestroyNotify) panel_addto_dialog_free);

	dialog->panel_widget = panel_widget;

	g_signal_connect (dialog->panel_widget->toplevel->settings,
			  "changed::" PANEL_TOPLEVEL_NAME_KEY,
			  G_CALLBACK (panel_addto_name_notify),
			  dialog);

	dialog->addto_dialog = panel_dialog_new (NULL, "");

	panel_dialog_add_button (PANEL_DIALOG (dialog->addto_dialog),
				 _("_Help"), "help-browser", GTK_RESPONSE_HELP);

	dialog->back_button = panel_dialog_add_button (PANEL_DIALOG (dialog->addto_dialog),
						       _("_Back"), "go-previous",
						       PANEL_ADDTO_RESPONSE_BACK);

	dialog->add_button = panel_dialog_add_button (PANEL_DIALOG (dialog->addto_dialog),
						      _("_Add"), "list-add",
						      PANEL_ADDTO_RESPONSE_ADD);

	panel_dialog_add_button (PANEL_DIALOG (dialog->addto_dialog),
				 _("_Close"), "window-close",
				 GTK_RESPONSE_CLOSE);

	gtk_widget_set_sensitive (GTK_WIDGET (dialog->add_button), FALSE);

	panel_dialog_set_default_response (PANEL_DIALOG (dialog->addto_dialog),
					   PANEL_ADDTO_RESPONSE_ADD);

	gtk_window_set_default_size (GTK_WINDOW (dialog->addto_dialog), 480, 400);

	dialog_vbox = panel_dialog_get_content (PANEL_DIALOG (dialog->addto_dialog));
	gtk_box_set_spacing (GTK_BOX (dialog_vbox), 12);
	

	g_signal_connect (dialog->addto_dialog, "response",
	                  G_CALLBACK (panel_addto_dialog_response),
	                  dialog);
	g_signal_connect (dialog->addto_dialog, "close-request",
	                  G_CALLBACK (panel_addto_dialog_destroy),
	                  dialog);

	inner_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_box_append (GTK_BOX (dialog_vbox), inner_vbox);

	find_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_append (GTK_BOX (inner_vbox), find_hbox);

	dialog->label = gtk_label_new_with_mnemonic ("");
	gtk_label_set_xalign (GTK_LABEL (dialog->label), 0.0);
	gtk_label_set_yalign (GTK_LABEL (dialog->label), 0.5);
	gtk_label_set_use_markup (GTK_LABEL (dialog->label), TRUE);

	gtk_box_append (GTK_BOX (find_hbox), dialog->label);

	dialog->search_entry = gtk_entry_new ();
	g_signal_connect (dialog->search_entry, "changed",
	                  G_CALLBACK (panel_addto_search_entry_changed),
	                  dialog);
	g_signal_connect (dialog->search_entry, "activate",
			  G_CALLBACK (panel_addto_search_entry_activated),
	                  dialog);

	gtk_widget_set_hexpand (dialog->search_entry, TRUE);
	gtk_box_append (GTK_BOX (find_hbox), dialog->search_entry);

	gtk_label_set_mnemonic_widget (GTK_LABEL (dialog->label),
				       dialog->search_entry);

	sw = gtk_scrolled_window_new ();
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (sw),
					GTK_POLICY_AUTOMATIC,
					GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_has_frame (GTK_SCROLLED_WINDOW (sw), TRUE);
	gtk_widget_set_hexpand (sw, TRUE);
	gtk_widget_set_vexpand (sw, TRUE);
	gtk_box_append (GTK_BOX (inner_vbox), sw);

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (panel_addto_list_item_setup), dialog);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (panel_addto_list_item_bind), dialog);
	g_signal_connect (factory, "unbind",
			  G_CALLBACK (panel_addto_list_item_unbind), dialog);

	dialog->list_view = gtk_list_view_new (NULL, NULL);
	gtk_list_view_set_factory (GTK_LIST_VIEW (dialog->list_view),
				   GTK_LIST_ITEM_FACTORY (factory));
	g_object_unref (factory);

	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (sw), dialog->list_view);

	gtk_widget_set_visible (dialog_vbox, TRUE);

	panel_toplevel_push_autohide_disabler (dialog->panel_widget->toplevel);
	panel_widget_register_open_dialog (panel_widget,
					   dialog->addto_dialog);

	panel_addto_name_change (dialog,
				 panel_toplevel_get_name (dialog->panel_widget->toplevel));

	return dialog;
}

#define MAX_ADDTOPANEL_HEIGHT 490

void
panel_addto_present (GtkWidget *item,
		     PanelWidget *panel_widget)
{
	PanelAddtoDialog *dialog;
	PanelToplevel *toplevel;
	PanelData     *pd;
	GdkDisplay *display;
	GdkMonitor *monitor;
	GListModel *monitors;
	GdkRectangle monitor_geom;
	gint height;

	toplevel = panel_widget->toplevel;
	pd = g_object_get_data (G_OBJECT (toplevel), "PanelData");

	if (!panel_addto_dialog_quark)
		panel_addto_dialog_quark =
			g_quark_from_static_string ("panel-addto-dialog");

	dialog = g_object_get_qdata (G_OBJECT (toplevel),
				     panel_addto_dialog_quark);

	display = gtk_widget_get_display (GTK_WIDGET (toplevel));
	monitors = gdk_display_get_monitors (display);
	if (gtk_widget_get_realized (GTK_WIDGET (toplevel)))
		monitor = gdk_display_get_monitor_at_surface
			(display, gtk_native_get_surface (GTK_NATIVE (toplevel)));
	else
		monitor = NULL;
	if (!monitor)
		monitor = g_list_model_get_item (monitors, 0);
	/* gdk_display_get_monitors() is transfer-none; do not unref. */
	if (!monitor)
		g_error ("panel_addto_present: no monitor available");
	gdk_monitor_get_geometry (monitor, &monitor_geom);
	height = MIN (MAX_ADDTOPANEL_HEIGHT, 3 * (monitor_geom.height / 4));

	if (!dialog) {
		dialog = panel_addto_dialog_new (panel_widget);
		panel_addto_present_applets (dialog);
	}

	dialog->insertion_position = pd ? pd->insertion_pos : -1;
	gtk_window_set_display (GTK_WINDOW (dialog->addto_dialog), display);
	gtk_window_set_default_size (GTK_WINDOW (dialog->addto_dialog),
				     height * 8 / 7, height);
	gtk_window_present (GTK_WINDOW (dialog->addto_dialog));
}
