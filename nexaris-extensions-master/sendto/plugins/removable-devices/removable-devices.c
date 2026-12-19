/*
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
 * Authors:  Maxim Ermilov <ermilov.maxim@gmail.com>
 *           Bastien Nocera <hadess@hadess.net>
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n-lib.h>

#include <string.h>
#include <gio/gio.h>
#include "nst-common.h"
#include "caja-sendto-plugin.h"

/* Item type used as the model for the mount GtkDropDown. */
typedef struct _MountItem MountItem;

struct _MountItem {
	GObject parent_instance;
	gchar *name;
	GIcon *icon;
	GMount *mount;
};

typedef struct _MountItemClass MountItemClass;
struct _MountItemClass {
	GObjectClass parent_class;
};

#define MOUNT_TYPE_ITEM (mount_item_get_type ())
#define MOUNT_ITEM(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), MOUNT_TYPE_ITEM, MountItem))

G_DEFINE_TYPE (MountItem, mount_item, G_TYPE_OBJECT)

static void
mount_item_init (MountItem *item)
{
}

static void
mount_item_finalize (GObject *object)
{
	MountItem *item = MOUNT_ITEM (object);

	g_free (item->name);
	g_clear_object (&item->icon);
	g_clear_object (&item->mount);

	G_OBJECT_CLASS (mount_item_parent_class)->finalize (object);
}

static void
mount_item_class_init (MountItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mount_item_finalize;
}

static MountItem *
mount_item_new (const gchar *name, GIcon *icon, GMount *mount)
{
	MountItem *item;

	item = g_object_new (MOUNT_TYPE_ITEM, NULL);
	item->name = g_strdup (name);
	item->icon = icon != NULL ? g_object_ref (icon) : NULL;
	item->mount = mount != NULL ? g_object_ref (mount) : NULL;

	return item;
}

static void
mount_item_setup (GtkSignalListItemFactory *factory,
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
mount_item_bind (GtkSignalListItemFactory *factory,
		 GtkListItem *list_item,
		 gpointer user_data)
{
	MountItem *item;
	GtkWidget *image, *label;
	gpointer list_item_obj;

	list_item_obj = gtk_list_item_get_item (list_item);
	item = list_item_obj != NULL ? MOUNT_ITEM (list_item_obj) : NULL;

	image = g_object_get_data (G_OBJECT (list_item), "icon");
	label = g_object_get_data (G_OBJECT (list_item), "label");

	if (item != NULL) {
		gtk_image_set_from_gicon (GTK_IMAGE (image), item->icon);
		gtk_label_set_text (GTK_LABEL (label), item->name);
	} else {
		gtk_image_set_from_gicon (GTK_IMAGE (image), NULL);
		gtk_label_set_text (GTK_LABEL (label), "");
	}
}

GVolumeMonitor* vol_monitor = NULL;
GtkWidget *cb;

static GListStore *
get_mount_store (void)
{
	GListStore *store;
	GList *l, *mounts;

	mounts = g_volume_monitor_get_mounts (vol_monitor);
	store = g_list_store_new (MOUNT_TYPE_ITEM);

	for (l = mounts; l != NULL; l = l->next) {
		char *name;

		if (g_mount_is_shadowed (l->data) != FALSE) {
			g_object_unref (l->data);
			continue;
		}

		name = g_mount_get_name (l->data);
		g_list_store_append (store,
				     mount_item_new (name,
						    g_mount_get_icon (l->data),
						    l->data));
		g_free (name);

		g_object_unref (l->data);
	}
	g_list_free (mounts);

	return store;
}

static void
cb_mount_removed (GVolumeMonitor *volume_monitor,
		  GMount         *mount,
		  NstPlugin      *plugin)
{
	GListStore *store;
	guint n_items, i;
	gboolean found = FALSE;

	store = G_LIST_STORE (gtk_drop_down_get_model (GTK_DROP_DOWN (cb)));

	n_items = g_list_model_get_n_items (G_LIST_MODEL (store));
	for (i = 0; i < n_items && !found; i++) {
		MountItem *item;

		item = g_list_model_get_item (G_LIST_MODEL (store), i);
		if (item != NULL) {
			if (item->mount == mount) {
				g_list_store_remove (store, i);
				found = TRUE;
			}
			g_object_unref (item);
		}
	}

	/* If a mount was removed */
	if (found != FALSE) {
		/* And it was the selected one */
		if (gtk_drop_down_get_selected (GTK_DROP_DOWN (cb)) == GTK_INVALID_LIST_POSITION) {
			/* Select the first item in the list */
			gtk_drop_down_set_selected (GTK_DROP_DOWN (cb), 0);
		}
	}
}

static void
cb_mount_changed (GVolumeMonitor *volume_monitor,
		  GMount         *mount,
		  NstPlugin      *plugin)
{
	GListStore *store;
	guint n_items, i;

	if (g_mount_is_shadowed (mount) != FALSE) {
		cb_mount_removed (volume_monitor, mount, plugin);
		return;
	}

	store = G_LIST_STORE (gtk_drop_down_get_model (GTK_DROP_DOWN (cb)));

	n_items = g_list_model_get_n_items (G_LIST_MODEL (store));
	for (i = 0; i < n_items; i++) {
		MountItem *item;

		item = g_list_model_get_item (G_LIST_MODEL (store), i);
		if (item != NULL) {
			if (item->mount == mount) {
				char *name;

				name = g_mount_get_name (mount);
				g_free (item->name);
				item->name = name;
				g_clear_object (&item->icon);
				item->icon = g_mount_get_icon (mount);
				g_object_unref (item);
				break;
			}
			g_object_unref (item);
		}
	}
}

static void
cb_mount_added (GVolumeMonitor *volume_monitor,
		GMount         *mount,
		NstPlugin      *plugin)
{
	char *name;
	GListStore *store;
	gboolean select_added;

	if (g_mount_is_shadowed (mount) != FALSE)
		return;

	name = g_mount_get_name (mount);
	store = G_LIST_STORE (gtk_drop_down_get_model (GTK_DROP_DOWN (cb)));

	select_added = g_list_model_get_n_items (G_LIST_MODEL (store)) == 0;

	g_list_store_append (store,
			     mount_item_new (name,
					    g_mount_get_icon (mount),
					    mount));

	g_free (name);

	if (select_added != FALSE)
		gtk_drop_down_set_selected (GTK_DROP_DOWN (cb), 0);

}

static gboolean
init (NstPlugin *plugin)
{
	g_print ("Init removable-devices plugin\n");

#ifdef ENABLE_NLS
	bindtextdomain (GETTEXT_PACKAGE, NEXARISLOCALEDIR);
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
#endif /* ENABLE_NLS */

	vol_monitor = g_volume_monitor_get ();
	cb = gtk_drop_down_new (NULL, NULL);

	return TRUE;
}

static GtkWidget*
get_contacts_widget (NstPlugin *plugin)
{
	GListStore *store;
	GtkListItemFactory *factory;

	store = get_mount_store ();
	gtk_drop_down_set_model (GTK_DROP_DOWN (cb), G_LIST_MODEL (store));
	g_object_unref (store);

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (mount_item_setup), NULL);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (mount_item_bind), NULL);
	gtk_drop_down_set_factory (GTK_DROP_DOWN (cb), factory);
	gtk_drop_down_set_list_factory (GTK_DROP_DOWN (cb), factory);
	g_object_unref (factory);

	if (g_list_model_get_n_items (G_LIST_MODEL (store)) > 0)
		gtk_drop_down_set_selected (GTK_DROP_DOWN (cb), 0);

	g_signal_connect (G_OBJECT (vol_monitor), "mount-removed", G_CALLBACK (cb_mount_removed), plugin);
	g_signal_connect (G_OBJECT (vol_monitor), "mount-added", G_CALLBACK (cb_mount_added), plugin);
	g_signal_connect (G_OBJECT (vol_monitor), "mount-changed", G_CALLBACK (cb_mount_changed), plugin);

	return cb;
}

static void
show_error (const gchar *title, const gchar *message)
{
	GtkWidget *dialog, *box, *label, *button;
	GMainLoop *loop;
	gchar *msg;

	dialog = gtk_window_new ();
	gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_title (GTK_WINDOW (dialog), title);

	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_set_margin_start (box, 12);
	gtk_widget_set_margin_end (box, 12);
	gtk_widget_set_margin_top (box, 12);
	gtk_widget_set_margin_bottom (box, 12);
	gtk_window_set_child (GTK_WINDOW (dialog), box);

	msg = g_markup_printf_escaped ("<b>%s</b>\n\n%s", title, message);
	label = gtk_label_new (NULL);
	gtk_label_set_markup (GTK_LABEL (label), msg);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	g_free (msg);
	gtk_box_append (GTK_BOX (box), label);

	button = gtk_button_new_with_label (_("Close"));
	gtk_widget_set_halign (button, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (box), button);

	loop = g_main_loop_new (NULL, FALSE);
	g_signal_connect_swapped (button, "clicked",
				  G_CALLBACK (g_main_loop_quit), loop);
	g_signal_connect_swapped (dialog, "close-request",
				  G_CALLBACK (g_main_loop_quit), loop);
	gtk_window_present (GTK_WINDOW (dialog));
	g_main_loop_run (loop);
	g_main_loop_unref (loop);
}

static gboolean
send_files (NstPlugin *plugin, GtkWidget *contact_widget,
	    GList *file_list)
{
	MountItem *item;
	GMount *dest_mount;
	GFile *mount_root;
	gboolean ret;

	item = gtk_drop_down_get_selected_item (GTK_DROP_DOWN (contact_widget));
	if (item == NULL)
		return TRUE;

	dest_mount = item->mount;
	mount_root = g_mount_get_root (dest_mount);

	ret = copy_files_to (file_list, mount_root);
	if (ret == FALSE)
		show_error(_("Failed"),
			_("One or more files failed to copy."));

	g_object_unref (mount_root);
	g_object_unref (item);

	return ret;
}

static gboolean
destroy (NstPlugin *plugin)
{
	gtk_widget_unparent (cb);
	cb = NULL;

	g_object_unref (vol_monitor);
	return TRUE;
}

static
NstPluginInfo plugin_info = {
	"folder-remote",
	"folder-remote",
	N_("Removable disks and shares"),
	NULL,
	CAJA_CAPS_SEND_DIRECTORIES,
	init,
	get_contacts_widget,
	NULL,
	send_files,
	destroy
};

NST_INIT_PLUGIN (plugin_info)
