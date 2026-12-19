/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*- */

/*
 * Copyright (C) 2008 Jader Henrique da Silva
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
 * Author:  Jader Henrique da Silva <vovozito@gmail.com>
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n-lib.h>

#include <string.h>
#include "nst-common.h"
#include "caja-sendto-plugin.h"

#define COMBOBOX_OPTION_NEW_DVD 0
#define COMBOBOX_OPTION_EXISTING_DVD 1

/* Item type used as the model for the burn-type GtkDropDown. */
typedef struct _BurnItem BurnItem;

struct _BurnItem {
	GObject parent_instance;
	gchar *icon_name;
	gchar *label;
};

typedef struct _BurnItemClass BurnItemClass;
struct _BurnItemClass {
	GObjectClass parent_class;
};

#define BURN_TYPE_ITEM (burn_item_get_type ())
#define BURN_ITEM(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), BURN_TYPE_ITEM, BurnItem))

G_DEFINE_TYPE (BurnItem, burn_item, G_TYPE_OBJECT)

static void
burn_item_init (BurnItem *item)
{
}

static void
burn_item_finalize (GObject *object)
{
	BurnItem *item = BURN_ITEM (object);

	g_free (item->icon_name);
	g_free (item->label);

	G_OBJECT_CLASS (burn_item_parent_class)->finalize (object);
}

static void
burn_item_class_init (BurnItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = burn_item_finalize;
}

static BurnItem *
burn_item_new (const gchar *icon_name, const gchar *label)
{
	BurnItem *item;

	item = g_object_new (BURN_TYPE_ITEM, NULL);
	item->icon_name = g_strdup (icon_name);
	item->label = g_strdup (label);

	return item;
}

static void
burn_item_setup (GtkSignalListItemFactory *factory,
		 GtkListItem *list_item,
		 gpointer user_data)
{
	GtkWidget *box, *image, *label;

	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_hexpand (box, TRUE);

	image = gtk_image_new ();
	gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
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
burn_item_bind (GtkSignalListItemFactory *factory,
		GtkListItem *list_item,
		gpointer user_data)
{
	BurnItem *item;
	GtkWidget *image, *label;
	gpointer list_item_obj;

	list_item_obj = gtk_list_item_get_item (list_item);
	item = list_item_obj != NULL ? BURN_ITEM (list_item_obj) : NULL;

	image = g_object_get_data (G_OBJECT (list_item), "icon");
	label = g_object_get_data (G_OBJECT (list_item), "label");

	if (item != NULL) {
		gtk_image_set_from_icon_name (GTK_IMAGE (image), item->icon_name);
		gtk_label_set_text (GTK_LABEL (label), item->label);
	} else {
		gtk_image_set_from_icon_name (GTK_IMAGE (image), NULL);
		gtk_label_set_text (GTK_LABEL (label), "");
	}
}

static GFile *burn = NULL;

static
gboolean init (NstPlugin *plugin)
{
	char *cmd;

	g_print ("Init caja burn plugin\n");

#ifdef ENABLE_NLS
	bindtextdomain (GETTEXT_PACKAGE, NEXARISLOCALEDIR);
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
#endif /* ENABLE_NLS */

	cmd = g_find_program_in_path ("brasero");
	if (cmd == NULL)
		return FALSE;
	g_free (cmd);

	burn = g_file_new_for_uri ("burn:/");

	return TRUE;
}

static
GtkWidget* get_contacts_widget (NstPlugin *plugin)
{
	GtkWidget *widget;
	GListStore *store;
	GtkListItemFactory *factory;
	GFileEnumerator *fenum;
	GFileInfo *file_info = NULL;
	int selection = COMBOBOX_OPTION_NEW_DVD;

	fenum = g_file_enumerate_children (burn,
					   G_FILE_ATTRIBUTE_STANDARD_NAME,
					   G_FILE_QUERY_INFO_NONE,
					   NULL,
					   NULL);

	if (fenum != NULL) {
		file_info = g_file_enumerator_next_file (fenum, NULL, NULL);
		g_object_unref (fenum);
	}

	store = g_list_store_new (BURN_TYPE_ITEM);

	g_list_store_append (store,
			     burn_item_new ("media-optical-blank",
					    _("New CD/DVD")));

	if (file_info != NULL) {
		g_list_store_append (store,
				     burn_item_new ("media-optical-data-new",
						    _("Existing CD/DVD")));
		g_object_unref (file_info);
		selection = COMBOBOX_OPTION_EXISTING_DVD;
	}

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (burn_item_setup), NULL);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (burn_item_bind), NULL);

	widget = gtk_drop_down_new (G_LIST_MODEL (store), NULL);
	gtk_drop_down_set_factory (GTK_DROP_DOWN (widget), factory);
	gtk_drop_down_set_list_factory (GTK_DROP_DOWN (widget), factory);
	g_object_unref (factory);
	g_object_unref (store);

	gtk_drop_down_set_selected (GTK_DROP_DOWN (widget), selection);

	return widget;
}

static
gboolean send_files (NstPlugin *plugin,
		     GtkWidget *burntype_widget,
		     GList *file_list)
{
	GFileEnumerator *fenum;
	GFileInfo *file_info;
	GFile *child;

	if (gtk_drop_down_get_selected (GTK_DROP_DOWN (burntype_widget)) == COMBOBOX_OPTION_NEW_DVD) {
		fenum = g_file_enumerate_children (burn,
						   G_FILE_ATTRIBUTE_STANDARD_NAME,
						   G_FILE_QUERY_INFO_NONE,
						   NULL,
						   NULL);

		if (fenum != NULL) {
			while ((file_info = g_file_enumerator_next_file (fenum, NULL, NULL)) != NULL) {
				child = g_file_get_child (burn,
							  g_file_info_get_name(file_info));

				g_object_unref (file_info);
				g_file_delete (child, NULL, NULL);
				g_object_unref (child);
			}
			g_object_unref (fenum);
		}
	}

	copy_files_to (file_list, burn);

	{
		GtkUriLauncher *launcher;

		launcher = gtk_uri_launcher_new ("burn:///");
		gtk_uri_launcher_launch (launcher, NULL, NULL, NULL, NULL);
		g_object_unref (launcher);
	}

	return TRUE;
}

static
gboolean destroy (NstPlugin *plugin)
{
	g_object_unref (burn);
	burn = NULL;
	return TRUE;
}

static
NstPluginInfo plugin_info = {
	"brasero",
	"caja-burn",
	N_("CD/DVD Creator"),
	NULL,
	CAJA_CAPS_SEND_DIRECTORIES,
	init,
	get_contacts_widget,
	NULL,
	send_files,
	destroy
};

NST_INIT_PLUGIN (plugin_info)
