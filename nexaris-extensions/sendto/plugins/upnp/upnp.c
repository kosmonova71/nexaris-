/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*- */

/*
 * Copyright (C) 2008 Zeeshan Ali (Khattak)
 * Copyright (C) 2006 Peter Enseleit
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
 * Author:  Zeeshan Ali (Khattak) <zeeshanak@gnome.org>
 *          Peter Enseleit <penseleit@gmail.com>
 *          Roberto Majadas <telemaco@openshine.com>
 *
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n-lib.h>

#include <libgupnp/gupnp.h>
#include "caja-sendto-plugin.h"

#define MEDIA_SERVER "urn:schemas-upnp-org:device:MediaServer:1"
#define CDS "urn:schemas-upnp-org:service:ContentDirectory"

/* Item type used as the model for the MediaServer GtkDropDown. */
typedef struct _UpnpItem UpnpItem;

struct _UpnpItem {
	GObject parent_instance;
	gchar *udn;
	gchar *name;
	gchar *interface;
};

typedef struct _UpnpItemClass UpnpItemClass;
struct _UpnpItemClass {
	GObjectClass parent_class;
};

#define UPNP_TYPE_ITEM (upnp_item_get_type ())
#define UPNP_ITEM(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), UPNP_TYPE_ITEM, UpnpItem))

G_DEFINE_TYPE (UpnpItem, upnp_item, G_TYPE_OBJECT)

static void
upnp_item_init (UpnpItem *item)
{
}

static void
upnp_item_finalize (GObject *object)
{
	UpnpItem *item = UPNP_ITEM (object);

	g_free (item->udn);
	g_free (item->name);
	g_free (item->interface);

	G_OBJECT_CLASS (upnp_item_parent_class)->finalize (object);
}

static void
upnp_item_class_init (UpnpItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = upnp_item_finalize;
}

static UpnpItem *
upnp_item_new (const gchar *udn, const gchar *name, const gchar *interface)
{
	UpnpItem *item;

	item = g_object_new (UPNP_TYPE_ITEM, NULL);
	item->udn = g_strdup (udn);
	item->name = g_strdup (name);
	item->interface = g_strdup (interface);

	return item;
}

static void
upnp_item_setup (GtkSignalListItemFactory *factory,
		 GtkListItem *list_item,
		 gpointer user_data)
{
	GtkWidget *label;

	label = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	gtk_list_item_set_child (list_item, label);
}

static void
upnp_item_bind (GtkSignalListItemFactory *factory,
		GtkListItem *list_item,
		gpointer user_data)
{
	UpnpItem *item;
	GtkWidget *label;
	gpointer list_item_obj;

	list_item_obj = gtk_list_item_get_item (list_item);
	item = list_item_obj != NULL ? UPNP_ITEM (list_item_obj) : NULL;
	label = gtk_list_item_get_child (list_item);

	if (item != NULL)
		gtk_label_set_text (GTK_LABEL (label), item->name);
	else
		gtk_label_set_text (GTK_LABEL (label), "");
}

static GtkWidget *combobox;
static GListStore *model;
static GUPnPContextManager *context_manager;

static gboolean
find_device (const gchar *udn,
	     guint       *position)
{
	guint n_items, i;

	n_items = g_list_model_get_n_items (G_LIST_MODEL (model));
	for (i = 0; i < n_items; i++) {
		UpnpItem *item;
		gboolean found = FALSE;

		item = g_list_model_get_item (G_LIST_MODEL (model), i);
		if (item != NULL) {
			if (item->udn != NULL && strcmp (item->udn, udn) == 0)
				found = TRUE;
			g_object_unref (item);
		}

		if (found) {
			*position = i;
			return TRUE;
		}
	}

	return FALSE;
}

static gboolean
check_required_actions (GUPnPServiceIntrospection *introspection)
{
	if (gupnp_service_introspection_get_action (introspection,
						    "CreateObject") == NULL)
		return FALSE;
	if (gupnp_service_introspection_get_action (introspection,
						    "ImportResource") == NULL)
		return FALSE;
	return TRUE;
}

static void
get_introspection_cb (GObject *source_object,
                      GAsyncResult *res,
                      gpointer user_data)
{
	GUPnPDeviceInfo *device_info;
	gchar *name;
	const gchar *udn, *interface;
	guint position;
	GUPnPContext *context;
    GError *error = NULL;

	device_info = GUPNP_DEVICE_INFO (user_data);

    GUPnPServiceIntrospection *introspection =
      gupnp_service_info_introspect_finish (GUPNP_SERVICE_INFO (GUPNP_SERVICE_INFO (source_object)),
                                            res,
                                            &error);
    if (error) {
        g_warning ("Failed to create introspection for '%s': %s",
                   gupnp_service_info_get_udn (GUPNP_SERVICE_INFO (source_object)),
                   error->message);
        g_clear_error (&error);
        goto error;
    }

    /* If introspection is available, make sure required actions
     * are implemented.
     */
    if (!check_required_actions (introspection)) {
        goto error;
    }

	udn = gupnp_device_info_get_udn (device_info);
	if (G_UNLIKELY (udn == NULL))
		goto error;

	/* First check if the device is already added */
	if (find_device (udn, &position))
		goto error;

	name = g_strdup (gupnp_device_info_get_friendly_name (device_info));
	if (name == NULL)
		name = g_strdup (udn);

	context = gupnp_device_info_get_context (device_info);
	interface = gssdp_client_get_interface (GSSDP_CLIENT (context));

	g_list_store_append (model, upnp_item_new (udn, name, interface));

	g_free (name);
    g_object_unref (introspection);
error:
	g_object_ref (device_info);
}

static void
device_proxy_available_cb (GUPnPControlPoint *cp,
			   GUPnPDeviceProxy  *proxy)
{
	GUPnPServiceInfo *info;

	info = gupnp_device_info_get_service (GUPNP_DEVICE_INFO (proxy), CDS);
	if (G_UNLIKELY (info == NULL)) {
		/* No ContentDirectory implemented? Not interesting. */
		return;
	}

	gupnp_service_info_introspect_async (info,
                                         NULL,
                                         get_introspection_cb,
                                         g_object_ref (proxy));
}

static void
device_proxy_unavailable_cb (GUPnPControlPoint *cp,
			     GUPnPDeviceProxy  *proxy)
{
	const gchar *udn;
	guint position;

	udn = gupnp_device_info_get_udn (GUPNP_DEVICE_INFO (proxy));
	if (udn == NULL)
		return;

	/* First check if the device is already added */
	if (find_device (udn, &position))
		g_list_store_remove (model, position);
}

static void
on_context_available (GUPnPContextManager *manager,
                      GUPnPContext        *context,
                      gpointer             user_data)
{
	GUPnPControlPoint *cp;

	cp = gupnp_control_point_new (context, MEDIA_SERVER);

	g_signal_connect (cp,
			  "device-proxy-available",
			  G_CALLBACK (device_proxy_available_cb),
			  NULL);
	g_signal_connect (cp,
			  "device-proxy-unavailable",
			  G_CALLBACK (device_proxy_unavailable_cb),
			  NULL);

	gssdp_resource_browser_set_active (GSSDP_RESOURCE_BROWSER (cp), TRUE);

	/* Let context manager take care of the control point life cycle */
	gupnp_context_manager_manage_control_point (manager, cp);
	g_object_unref (cp);
}

static gboolean
init (NstPlugin *plugin)
{
	GtkListItemFactory *factory;
	char *upload_cmd;

#ifdef ENABLE_NLS
	bindtextdomain (GETTEXT_PACKAGE, NEXARISLOCALEDIR);
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
#endif /* ENABLE_NLS */

	upload_cmd = g_find_program_in_path ("gupnp-upload");
	if (upload_cmd == NULL)
		return FALSE;
	g_free (upload_cmd);

	context_manager = gupnp_context_manager_create (0);
	g_assert (context_manager != NULL);
	g_signal_connect (context_manager, "context-available",
			  G_CALLBACK (on_context_available), NULL);

	model = g_list_store_new (UPNP_TYPE_ITEM);
	combobox = gtk_drop_down_new (G_LIST_MODEL (model), NULL);

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (upnp_item_setup), NULL);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (upnp_item_bind), NULL);
	gtk_drop_down_set_factory (GTK_DROP_DOWN (combobox), factory);
	gtk_drop_down_set_list_factory (GTK_DROP_DOWN (combobox), factory);
	g_object_unref (factory);

	return TRUE;
}

static GtkWidget*
get_contacts_widget (NstPlugin *plugin)
{
	return combobox;
}

static gboolean
send_files (NstPlugin *plugin,
	    GtkWidget *contact_widget,
	    GList *file_list)
{
	gchar *upload_cmd, *udn, *interface;
	GPtrArray *argv;
	gboolean ret;
	GList *l;
	UpnpItem *item;
	GError *err = NULL;

	item = gtk_drop_down_get_selected_item (GTK_DROP_DOWN (combobox));
	if (item == NULL)
		return FALSE;
	item = UPNP_ITEM (item);

	udn = item->udn;
	interface = item->interface;

	upload_cmd = g_find_program_in_path ("gupnp-upload");
	if (upload_cmd == NULL) {
		g_object_unref (item);
		return FALSE;
	}

	argv = g_ptr_array_new ();
	g_ptr_array_add (argv, upload_cmd);
	g_ptr_array_add (argv, "-t");
	g_ptr_array_add (argv, "15"); /* discovery timeout (seconds) */
	g_ptr_array_add (argv, "-e");
	g_ptr_array_add (argv, interface);
	g_ptr_array_add (argv, "-u");
	g_ptr_array_add (argv, udn);
	for (l = file_list ; l; l=l->next) {
		gchar *file_path;

		file_path = g_filename_from_uri (l->data, NULL, NULL);
		g_ptr_array_add (argv, file_path);
	}
	g_ptr_array_add (argv, NULL);

	ret = g_spawn_async (NULL, (gchar **) argv->pdata,
			     NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, &err);

	if (ret == FALSE) {
		g_warning ("Could not send files to MediaServer: %s",
			   err->message);
		g_error_free (err);
	}

	g_ptr_array_free (argv, TRUE);
	g_free (upload_cmd);
	g_object_unref (item);

	return ret;
}

static gboolean
destroy (NstPlugin *plugin)
{
	gtk_widget_unparent (combobox);
	combobox = NULL;
	g_clear_object (&model);

	g_object_unref (context_manager);

	return TRUE;
}

static
NstPluginInfo plugin_info = {
	"folder-remote",
	"upnp",
	N_("UPnP Media Server"),
	NULL,
	CAJA_CAPS_NONE,
	init,
	get_contacts_widget,
	NULL,
	send_files,
	destroy
};

NST_INIT_PLUGIN (plugin_info)

