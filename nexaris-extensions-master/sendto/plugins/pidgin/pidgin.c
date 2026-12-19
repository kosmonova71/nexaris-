/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*- */

/*
 * pidgin.c
 *       pidgin plugin for caja-sendto
 *
 * Copyright (C) 2004 Roberto Majadas
 * Copyright (C) 2009 Pascal Terjan
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more av.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301  USA.
 *
 * Author:  Roberto Majadas <roberto.majadas@openshine.com>
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n-lib.h>

#include <dbus/dbus.h>
#include <dbus/dbus-glib.h>
#include "caja-sendto-plugin.h"

#define OBJ_PATH "/im/pidgin/purple/PurpleObject"
#define INTERFACE "im.pidgin.purple.PurpleInterface"
#define SERVICE "im.pidgin.purple.PurpleService"

static DBusGProxy *proxy = NULL;
static GHashTable *contact_hash = NULL;

static void handle_dbus_exception (GError *error);
static GdkTexture *get_buddy_icon (int id);

typedef struct _ContactData {
	int  account;
	int  id;
	char *name;
	char *alias;
} ContactData;

/* Item type used as the model for the contact GtkDropDown.
 * Group rows have contact == NULL and are not selectable targets;
 * leaf rows carry the ContactData to send to.
 */
typedef struct _PidginItem PidginItem;

struct _PidginItem {
	GObject parent_instance;
	GdkTexture *icon;
	gchar *alias;
	ContactData *contact;
};

typedef struct _PidginItemClass PidginItemClass;
struct _PidginItemClass {
	GObjectClass parent_class;
};

#define PIDGIN_TYPE_ITEM (pidgin_item_get_type ())
#define PIDGIN_ITEM(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), PIDGIN_TYPE_ITEM, PidginItem))

G_DEFINE_TYPE (PidginItem, pidgin_item, G_TYPE_OBJECT)

static void
pidgin_item_init (PidginItem *item)
{
}

static void
pidgin_item_finalize (GObject *object)
{
	PidginItem *item = PIDGIN_ITEM (object);

	g_clear_object (&item->icon);
	g_free (item->alias);

	G_OBJECT_CLASS (pidgin_item_parent_class)->finalize (object);
}

static void
pidgin_item_class_init (PidginItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = pidgin_item_finalize;
}

static PidginItem *
pidgin_item_new (GdkTexture *icon, const gchar *alias, ContactData *contact)
{
	PidginItem *item;

	item = g_object_new (PIDGIN_TYPE_ITEM, NULL);
	item->icon = icon;
	item->alias = g_strdup (alias);
	item->contact = contact;

	return item;
}

static void
pidgin_item_setup (GtkSignalListItemFactory *factory,
		   GtkListItem *list_item,
		   gpointer user_data)
{
	GtkWidget *box, *image, *label;

	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_hexpand (box, TRUE);

	image = gtk_image_new ();
	gtk_image_set_pixel_size (GTK_IMAGE (image), 24);
	gtk_box_append (GTK_BOX (box), image);

	label = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_hexpand (label, TRUE);
	gtk_box_append (GTK_BOX (box), label);

	gtk_list_item_set_child (list_item, box);

	g_object_set_data (G_OBJECT (list_item), "icon", image);
	g_object_set_data (G_OBJECT (list_item), "label", label);
}

static void
pidgin_item_bind (GtkSignalListItemFactory *factory,
		  GtkListItem *list_item,
		  gpointer user_data)
{
	PidginItem *item;
	GtkWidget *image, *label;
	gpointer list_item_obj;

	list_item_obj = gtk_list_item_get_item (list_item);
	item = list_item_obj != NULL ? PIDGIN_ITEM (list_item_obj) : NULL;

	image = g_object_get_data (G_OBJECT (list_item), "icon");
	label = g_object_get_data (G_OBJECT (list_item), "label");

	if (item != NULL) {
		gtk_image_set_from_paintable (GTK_IMAGE (image),
					      GDK_PAINTABLE (item->icon));
		gtk_label_set_text (GTK_LABEL (label), item->alias);
	} else {
		gtk_image_set_from_paintable (GTK_IMAGE (image), NULL);
		gtk_label_set_text (GTK_LABEL (label), "");
	}
}

static gint
compare_contact_groups (gconstpointer a, gconstpointer b)
{
	const gchar *alias_a = *(const gchar **) a;
	const gchar *alias_b = *(const gchar **) b;

	return strcmp (alias_a, alias_b);
}

/*
 * collect the pidgin contacts grouped by alias and fill a
 * GListStore suitable for the contact GtkDropDown.
 */
static void
add_pidgin_contacts_to_model (GListStore *store)
{
	GError *error;
	GArray *contacts_list;
	GArray *accounts;
	int i, j;

	GHashTableIter hiter;
	GPtrArray *contacts_group;
	ContactData *dat;
	GPtrArray *groups;
	guint g;

	if(proxy == NULL)
		return;

	error = NULL;
	if (!dbus_g_proxy_call (proxy, "PurpleAccountsGetAllActive", &error, G_TYPE_INVALID,
				DBUS_TYPE_G_INT_ARRAY,
				&accounts, G_TYPE_INVALID)) {
		handle_dbus_exception(error);
		return;
	}

	contact_hash = g_hash_table_new (g_str_hash, g_str_equal);

	for(i = 0; i < accounts->len; i++) {
		int account = g_array_index(accounts, int, i);
		error = NULL;
		if (!dbus_g_proxy_call (proxy, "PurpleFindBuddies", &error,
					G_TYPE_INT, account,
					G_TYPE_STRING, NULL,
					G_TYPE_INVALID,
					DBUS_TYPE_G_INT_ARRAY, &contacts_list, G_TYPE_INVALID))	{
			handle_dbus_exception(error);
			continue;
		}
		for(j = 0; j < contacts_list->len ; j++) {
			int id = g_array_index(contacts_list, int, j);
			int online;

			error = NULL;
			if (!dbus_g_proxy_call (proxy, "PurpleBuddyIsOnline", &error,
						G_TYPE_INT, id,
						G_TYPE_INVALID,
						G_TYPE_INT, &online, G_TYPE_INVALID)) {
				handle_dbus_exception(error);
				continue;
			}
			if (!online)
				continue;

			dat = g_new0 (ContactData, 1);

			dat->account = account;
			dat->id = id;

			error = NULL;
			if (!dbus_g_proxy_call (proxy, "PurpleBuddyGetName", &error,
						G_TYPE_INT, id,
						G_TYPE_INVALID,
						G_TYPE_STRING, &dat->name, G_TYPE_INVALID)) {
				handle_dbus_exception(error);
				g_free(dat);
				continue;
			}
			if (!dbus_g_proxy_call (proxy, "PurpleBuddyGetAlias", &error,
						G_TYPE_INT, id,
						G_TYPE_INVALID,
						G_TYPE_STRING, &dat->alias, G_TYPE_INVALID)) {
				handle_dbus_exception(error);
			}

			contacts_group = g_hash_table_lookup (contact_hash, dat->alias);
			if (contacts_group == NULL){
				GPtrArray *new_group = g_ptr_array_new ();
				g_ptr_array_add (new_group, dat);
				g_hash_table_insert (contact_hash, dat->alias, new_group);
			} else {
				g_ptr_array_add (contacts_group, dat);
			}
		}
		g_array_free(contacts_list, TRUE);
	}
	g_array_free (accounts, TRUE);

	/* Sort the groups by alias, as the GtkTreeModelSort did. */
	groups = g_ptr_array_new ();
	g_hash_table_iter_init (&hiter, contact_hash);
	while (g_hash_table_iter_next (&hiter, NULL, (gpointer)&contacts_group)) {
		dat = g_ptr_array_index (contacts_group, 0);
		g_ptr_array_add (groups, dat->alias);
	}
	g_ptr_array_sort (groups, compare_contact_groups);

	for (g = 0; g < groups->len; g++) {
		const gchar *alias = g_ptr_array_index (groups, g);
		contacts_group = g_hash_table_lookup (contact_hash, alias);
		guint num_accounts = contacts_group->len;

		/* Group header row */
		g_list_store_append (store, pidgin_item_new (NULL, alias, NULL));

		for (i = 0; i < num_accounts; ++i) {
			GdkTexture *texture;

			dat = g_ptr_array_index (contacts_group, i);

			texture = get_buddy_icon(dat->id);
			g_list_store_append (store,
					     pidgin_item_new (texture, dat->alias, dat));
		}
	}

	g_ptr_array_free (groups, TRUE);
}

static GtkWidget *
get_contacts_widget (NstPlugin *plugin)
{
	GtkWidget *cb;
	GListStore *store;
	GtkListItemFactory *factory;
	guint i, n_items, first_contact = GTK_INVALID_LIST_POSITION;

	store = g_list_store_new (PIDGIN_TYPE_ITEM);
	add_pidgin_contacts_to_model (store);

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (pidgin_item_setup), NULL);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (pidgin_item_bind), NULL);

	cb = gtk_drop_down_new (G_LIST_MODEL (store), NULL);
	gtk_drop_down_set_factory (GTK_DROP_DOWN (cb), factory);
	gtk_drop_down_set_list_factory (GTK_DROP_DOWN (cb), factory);
	g_object_unref (factory);
	g_object_unref (store);

	/* Select the first contact (skip group header rows) */
	n_items = g_list_model_get_n_items (gtk_drop_down_get_model (GTK_DROP_DOWN (cb)));
	for (i = 0; i < n_items; i++) {
		PidginItem *item;

		item = g_list_model_get_item (gtk_drop_down_get_model (GTK_DROP_DOWN (cb)), i);
		if (item != NULL) {
			if (item->contact != NULL) {
				first_contact = i;
				g_object_unref (item);
				break;
			}
			g_object_unref (item);
		}
	}
	if (first_contact != GTK_INVALID_LIST_POSITION)
		gtk_drop_down_set_selected (GTK_DROP_DOWN (cb), first_contact);

	return cb;
}

/*
 * Print appropriate warnings when dbus raised error
 * on queries
 */
static void
handle_dbus_exception(GError *error)
{
	if (error == NULL) {
		g_warning("[Pidgin] unable to parse result");
		return;
	}
	else if (error->domain == DBUS_GERROR && error->code == DBUS_GERROR_REMOTE_EXCEPTION) {
		g_warning ("[Pidgin] caught remote method exception %s: %s",
			   dbus_g_error_get_name (error),
			   error->message);
	}
	g_error_free (error);
}

static gboolean
init (NstPlugin *plugin)
{
	DBusGConnection *connection;
	GError *error;
	GArray *accounts;

	g_print ("Init pidgin plugin\n");

#ifdef ENABLE_NLS
	bindtextdomain (GETTEXT_PACKAGE, NEXARISLOCALEDIR);
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
#endif /* ENABLE_NLS */

	error = NULL;
	connection = dbus_g_bus_get (DBUS_BUS_SESSION, &error);
	if(error != NULL) {
		g_warning("[Pidgin] unable to get session bus, error was:\n %s", error->message);
		g_error_free(error);
		return FALSE;
	}

	proxy = dbus_g_proxy_new_for_name(connection,
					  SERVICE,
					  OBJ_PATH,
					  INTERFACE);
	dbus_g_connection_unref(connection);
	if (proxy == NULL)
		return FALSE;

	error = NULL;
	if (!dbus_g_proxy_call (proxy, "PurpleAccountsGetAllActive", &error, G_TYPE_INVALID,
				DBUS_TYPE_G_INT_ARRAY, &accounts, G_TYPE_INVALID)) {
		g_object_unref(proxy);
		g_error_free(error);
		return FALSE;
	}
	g_array_free(accounts, TRUE);

	return TRUE;
}

static GdkTexture *
get_buddy_icon(int id)
{
	GError *error;
	GdkTexture *texture = NULL;
	gchar *path = NULL;
	int icon;

	error=NULL;
	if (!dbus_g_proxy_call (proxy, "PurpleBuddyGetIcon", &error,
				G_TYPE_INT, id,
				G_TYPE_INVALID,
				G_TYPE_INT, &icon, G_TYPE_INVALID)) {
		handle_dbus_exception(error);
	}
	if (icon) {
		if (!dbus_g_proxy_call (proxy, "PurpleBuddyIconGetFullPath", &error,
					G_TYPE_INT, icon,
					G_TYPE_INVALID,
					G_TYPE_STRING, &path, G_TYPE_INVALID)) {
			handle_dbus_exception(error);
		}
		if (path != NULL) {
			/* The icon is displayed at 24x24 (see gtk_image_set_pixel_size),
			 * GtkImage scales the texture to that size. */
			texture = gdk_texture_new_from_filename (path, NULL);
			g_free (path);
		}
	}

	return texture;
}

static
gboolean send_file(int account, const char *who, const char *filename)
{
	GError *error;
	int connection;

	error = NULL;
	if (!dbus_g_proxy_call(proxy, "PurpleAccountGetConnection", &error,
			       G_TYPE_INT, account,
			       G_TYPE_INVALID,
			       G_TYPE_INT, &connection, G_TYPE_INVALID)) {
		handle_dbus_exception(error);
		return FALSE;
	}

	if (!connection) {
		g_warning("[Pidgin] account is not connected");
		return FALSE;
	}

	error = NULL;
	if (!dbus_g_proxy_call(proxy, "ServSendFile", &error,
			       G_TYPE_INT, connection,
			       G_TYPE_STRING, who,
			       G_TYPE_STRING, filename,
			       G_TYPE_INVALID, G_TYPE_INVALID)) {
		handle_dbus_exception(error);
		return FALSE;
	}
	return TRUE;
}

static
gboolean send_files (NstPlugin *plugin, GtkWidget *contact_widget,
		     GList *file_list)
{
	GList *file_iter;

	GFile *file;
	gchar *file_path;

	PidginItem *item;
	ContactData *dat;

	if (proxy == NULL)
		return FALSE;

	item = gtk_drop_down_get_selected_item (GTK_DROP_DOWN (contact_widget));
	if (item == NULL)
		return FALSE;

	dat = item->contact;
	if (dat == NULL) {
		g_object_unref (item);
		return FALSE;
	}

	for (file_iter = file_list; file_iter != NULL;
	    file_iter = g_list_next(file_iter)) {
		file = g_file_new_for_uri ((gchar *)file_iter->data);
		file_path = g_file_get_path (file);
		g_object_unref (file);

		if (file_path == NULL) {
			g_warning("[Pidgin] Unable to convert URI `%s' to absolute file path",
				  (gchar *)file_iter->data);
			continue;
		}

		if (!send_file(dat->account, dat->name, file_path))
			g_warning("[Pidgin] Failed to send %s file to %s", file_path, dat->name);

		g_free (file_path);
	}

	g_object_unref (item);
	return TRUE;
}

static void
free_contact (ContactData *dat)
{
	g_free(dat->name);
	g_free(dat->alias);
	g_free(dat);
}

static gboolean
destroy (NstPlugin *plugin)
{
	GHashTableIter iter;
	GPtrArray *contacts_group;
	ContactData *dat;

	g_hash_table_iter_init (&iter, contact_hash);
	while (g_hash_table_iter_next (&iter, NULL, (gpointer)&contacts_group)) {
		gint accounts;
		accounts = contacts_group->len;

		gint i;
		for (i = 0; i < accounts; ++i) {
			dat = g_ptr_array_index (contacts_group, i);
			free_contact (dat);
		}
		g_ptr_array_free (contacts_group, TRUE);
	}
	g_hash_table_destroy (contact_hash);
	return TRUE;
}

static
NstPluginInfo plugin_info = {
	"im",
	"pidgin",
	N_("Instant Message (Pidgin)"),
	NULL,
	CAJA_CAPS_NONE,
	init,
	get_contacts_widget,
	NULL,
	send_files,
	destroy
};

NST_INIT_PLUGIN (plugin_info)

