/*
 * panel-applet-container.c: a container for applets.
 *
 * Copyright (C) 2010 Carlos Garcia Campos <carlosgc@gnome.org>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#include <config.h>
#include <string.h>

#include <gtk/gtk.h>

#include <panel-applets-manager.h>
#include "panel-applet-container.h"
#include "panel-marshal.h"

struct _NexarisPanelAppletContainerPrivate {
	GDBusProxy *applet_proxy;

	guint       name_watcher_id;
	gchar      *bus_name;

	gchar      *iid;
	gboolean    out_of_process;
	guint32     uid;

	GHashTable *pending_ops;
};

enum {
	APPLET_BROKEN,
	APPLET_MOVE,
	APPLET_REMOVE,
	APPLET_LOCK,
	CHILD_PROPERTY_CHANGED,
	LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

typedef struct {
	const gchar *name;
	const gchar *dbus_name;
} AppletPropertyInfo;

static const AppletPropertyInfo applet_properties [] = {
	{ "prefs-path",   "PrefsPath" },
	{ "orient",      "Orient" },
	{ "size",        "Size" },
	{ "size-hints",  "SizeHints" },
	{ "background",  "Background" },
	{ "flags",       "Flags" },
	{ "locked",      "Locked" },
	{ "locked-down", "LockedDown" }
};

#define Nexaris_PANEL_APPLET_BUS_NAME            "org.nexaris.panel.applet.%s"
#define Nexaris_PANEL_APPLET_FACTORY_INTERFACE   "org.nexaris.panel.applet.AppletFactory"
#define Nexaris_PANEL_APPLET_FACTORY_OBJECT_PATH "/org/nexaris/panel/applet/%s"
#define Nexaris_PANEL_APPLET_INTERFACE           "org.nexaris.panel.applet.Applet"

G_DEFINE_TYPE_WITH_PRIVATE (NexarisPanelAppletContainer, nexaris_panel_applet_container, GTK_TYPE_BOX);

GQuark nexaris_panel_applet_container_error_quark (void)
{
	return g_quark_from_static_string ("nexaris-panel-applet-container-error-quark");
}

static void nexaris_panel_applet_container_init(NexarisPanelAppletContainer* container)
{
	container->priv = nexaris_panel_applet_container_get_instance_private (container);

	container->priv->pending_ops = g_hash_table_new_full (g_direct_hash,
							      g_direct_equal,
							      NULL,
							      (GDestroyNotify) g_object_unref);
}

static void
panel_applet_container_setup (NexarisPanelAppletContainer *container)
{
	if (container->priv->out_of_process) {
		/* GTK4 has no XEmbed/GtkSocket, so out-of-process applets
		 * cannot be embedded */
		g_warning("%s requested out-of-process container, which is not supported on GTK4",
			  container->priv->iid);
	} else {
		GtkWidget *applet;

		applet = nexaris_panel_applets_manager_get_applet_widget (container->priv->iid, container->priv->uid);

		gtk_box_append (GTK_BOX (container), applet);
	}
 }

static void
nexaris_panel_applet_container_cancel_pending_operations (NexarisPanelAppletContainer *container)
{
	GList *keys, *l;

	if (!container->priv->pending_ops)
		return;

	keys = g_hash_table_get_keys (container->priv->pending_ops);
	for (l = keys; l; l = g_list_next (l)) {
		GCancellable *cancellable;

		cancellable = G_CANCELLABLE (g_hash_table_lookup (container->priv->pending_ops, l->data));
		g_cancellable_cancel (cancellable);
	}
	g_list_free (keys);
}

static void
nexaris_panel_applet_container_dispose (GObject *object)
{
	NexarisPanelAppletContainer *container = Nexaris_PANEL_APPLET_CONTAINER (object);

	if (container->priv->pending_ops) {
		nexaris_panel_applet_container_cancel_pending_operations (container);
		g_hash_table_destroy (container->priv->pending_ops);
		container->priv->pending_ops = NULL;
	}

	g_clear_pointer (&container->priv->bus_name, g_free);
	g_clear_pointer (&container->priv->iid, g_free);

	if (container->priv->name_watcher_id > 0) {
		g_bus_unwatch_name (container->priv->name_watcher_id);
		container->priv->name_watcher_id = 0;
	}

	g_clear_object (&container->priv->applet_proxy);

	G_OBJECT_CLASS (nexaris_panel_applet_container_parent_class)->dispose (object);
}

static void
nexaris_panel_applet_container_class_init (NexarisPanelAppletContainerClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	gobject_class->dispose = nexaris_panel_applet_container_dispose;

	signals[APPLET_BROKEN] =
		g_signal_new ("applet-broken",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      G_STRUCT_OFFSET (NexarisPanelAppletContainerClass, applet_broken),
			      NULL,
			      NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE,
			      0);
	signals[APPLET_MOVE] =
		g_signal_new ("applet-move",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      G_STRUCT_OFFSET (NexarisPanelAppletContainerClass, applet_move),
			      NULL,
			      NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE,
			      0);
	signals[APPLET_REMOVE] =
		g_signal_new ("applet-remove",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      G_STRUCT_OFFSET (NexarisPanelAppletContainerClass, applet_remove),
			      NULL,
			      NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE,
			      0);
	signals[APPLET_LOCK] =
		g_signal_new ("applet-lock",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      G_STRUCT_OFFSET (NexarisPanelAppletContainerClass, applet_lock),
			      NULL,
			      NULL,
			      g_cclosure_marshal_VOID__BOOLEAN,
			      G_TYPE_NONE,
			      1, G_TYPE_BOOLEAN);
	signals[CHILD_PROPERTY_CHANGED] =
		g_signal_new ("child-property-changed",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_FIRST | G_SIGNAL_NO_RECURSE |
		              G_SIGNAL_DETAILED | G_SIGNAL_NO_HOOKS,
			      G_STRUCT_OFFSET (NexarisPanelAppletContainerClass, child_property_changed),
			      NULL,
			      NULL,
			      panel_marshal_VOID__STRING_POINTER,
			      G_TYPE_NONE, 2,
			      G_TYPE_STRING,
			      G_TYPE_POINTER);
}

static const AppletPropertyInfo *
nexaris_panel_applet_container_child_property_get_info (const gchar *property_name)
{
	gsize i;

	g_assert (property_name != NULL);

	for (i = 0; i < G_N_ELEMENTS (applet_properties); i++) {
		if (g_ascii_strcasecmp (applet_properties[i].name, property_name) == 0)
			return &applet_properties[i];
	}

	return NULL;
}

GtkWidget *
nexaris_panel_applet_container_new (void)
{
	GtkWidget *container;

	container = GTK_WIDGET (g_object_new (PANEL_TYPE_APPLET_CONTAINER, NULL));

	return container;
}

static void
nexaris_panel_applet_container_child_signal (GDBusProxy           *proxy,
				     gchar                *sender_name,
				     gchar                *signal_name,
				     GVariant             *parameters,
				     NexarisPanelAppletContainer *container)
{
	if (g_strcmp0 (signal_name, "Move") == 0) {
		g_signal_emit (container, signals[APPLET_MOVE], 0);
	} else if (g_strcmp0 (signal_name, "RemoveFromPanel") == 0) {
		g_signal_emit (container, signals[APPLET_REMOVE], 0);
	} else if (g_strcmp0 (signal_name, "Lock") == 0) {
		g_signal_emit (container, signals[APPLET_LOCK], 0, TRUE);
	} else if (g_strcmp0 (signal_name, "Unlock") == 0) {
		g_signal_emit (container, signals[APPLET_LOCK], 0, FALSE);
	}
}

static void
on_property_changed (GDBusConnection      *connection,
		     const gchar          *sender_name,
		     const gchar          *object_path,
		     const gchar          *interface_name,
		     const gchar          *signal_name,
		     GVariant             *parameters,
		     NexarisPanelAppletContainer *container)
{
	GVariant    *props;
	GVariantIter iter;
	GVariant    *value;
	gchar       *key;

	g_variant_get (parameters, "(s@a{sv}*)", NULL, &props, NULL);

	g_variant_iter_init (&iter, props);
	while (g_variant_iter_loop (&iter, "{sv}", &key, &value)) {
		if (g_strcmp0 (key, "Flags") == 0) {
			g_signal_emit (container, signals[CHILD_PROPERTY_CHANGED],
				       g_quark_from_string ("flags"),
				       "flags", value);
		} else if (g_strcmp0 (key, "SizeHints") == 0) {
			g_signal_emit (container, signals[CHILD_PROPERTY_CHANGED],
				       g_quark_from_string ("size-hints"),
				       "size-hints", value);
		}
	}

	g_variant_unref (props);
}

static void
on_proxy_appeared (GObject      *source_object,
		   GAsyncResult *res,
		   gpointer      user_data)
{
	GTask   *task = G_TASK (user_data);
	NexarisPanelAppletContainer *container;
	GDBusProxy           *proxy;
	GError               *error = NULL;

	proxy = g_dbus_proxy_new_finish (res, &error);
	if (!proxy) {
		g_task_return_error (task, error);
		g_object_unref (task);

		return;
	}

	container = Nexaris_PANEL_APPLET_CONTAINER (g_async_result_get_source_object (G_ASYNC_RESULT (task)));
	container->priv->applet_proxy = proxy;
	g_signal_connect (container->priv->applet_proxy, "g-signal",
			  G_CALLBACK (nexaris_panel_applet_container_child_signal),
			  container);
	g_dbus_connection_signal_subscribe (g_dbus_proxy_get_connection (proxy),
					    g_dbus_proxy_get_name (proxy),
					    "org.freedesktop.DBus.Properties",
					    "PropertiesChanged",
					    g_dbus_proxy_get_object_path (proxy),
					    Nexaris_PANEL_APPLET_INTERFACE,
					    G_DBUS_SIGNAL_FLAGS_NONE,
					    (GDBusSignalCallback) on_property_changed,
					    container, NULL);

	g_task_return_boolean (task,TRUE);
	g_object_unref (task);

	panel_applet_container_setup (container);

	/* g_async_result_get_source_object returns new ref */
	g_object_unref (container);
}

static void
get_applet_cb (GObject      *source_object,
	       GAsyncResult *res,
	       gpointer      user_data)
{
	GDBusConnection      *connection = G_DBUS_CONNECTION (source_object);
	GTask   *task = G_TASK (user_data);
	NexarisPanelAppletContainer *container;
	GVariant             *retvals;
	const gchar          *applet_path;
	guint32              xid;
	GError               *error = NULL;

	retvals = g_dbus_connection_call_finish (connection, res, &error);
	if (!retvals) {
		g_task_return_error (task, error);
		g_object_unref (task);

		return;
	}

	container = Nexaris_PANEL_APPLET_CONTAINER (g_async_result_get_source_object (G_ASYNC_RESULT (task)));
	g_variant_get (retvals,
	               "(&obuu)",
	               &applet_path,
	               &container->priv->out_of_process,
	               &xid,
	               &container->priv->uid);

	g_dbus_proxy_new (connection,
			  G_DBUS_PROXY_FLAGS_DO_NOT_LOAD_PROPERTIES,
			  NULL,
			  container->priv->bus_name,
			  applet_path,
			  Nexaris_PANEL_APPLET_INTERFACE,
			  NULL,
			  (GAsyncReadyCallback) on_proxy_appeared,
			  task);

	g_variant_unref (retvals);

	/* g_async_result_get_source_object returns new ref */
	g_object_unref (container);
}

typedef struct {
	gchar              *factory_id;
	GVariant           *parameters;
	GCancellable       *cancellable;
} AppletFactoryData;

static void
applet_factory_data_free (AppletFactoryData *data)
{
	g_free (data->factory_id);
	if (data->cancellable)
		g_object_unref (data->cancellable);

	g_free (data);
}

static void
on_factory_appeared (GDBusConnection   *connection,
		     const gchar       *name,
		     const gchar       *name_owner,
		     GTask             *task)
{
	NexarisPanelAppletContainer *container;
	gchar                *object_path;
	AppletFactoryData    *data;

	data = g_task_get_task_data (task);
	container = Nexaris_PANEL_APPLET_CONTAINER (g_async_result_get_source_object (G_ASYNC_RESULT (task)));
	container->priv->bus_name = g_strdup (name_owner);
	object_path = g_strdup_printf (Nexaris_PANEL_APPLET_FACTORY_OBJECT_PATH, data->factory_id);
	g_dbus_connection_call (connection,
				name_owner,
				object_path,
				Nexaris_PANEL_APPLET_FACTORY_INTERFACE,
				"GetApplet",
				data->parameters,
				G_VARIANT_TYPE ("(obuu)"),
				G_DBUS_CALL_FLAGS_NONE,
				-1,
				data->cancellable,
				get_applet_cb,
				task);
	g_free (object_path);
}

static void
nexaris_panel_applet_container_get_applet (NexarisPanelAppletContainer *container,
				   GdkDisplay            *display,
				   const gchar          *iid,
				   GVariant             *props,
				   GCancellable         *cancellable,
				   GAsyncReadyCallback   callback,
				   gpointer              user_data)
{
	GTask              *task;
	AppletFactoryData  *data;
	gchar              *bus_name;
	gchar              *factory_id;
	gchar              *applet_id;

	task = g_task_new (G_OBJECT (container),
			   cancellable,
			   callback,
			   user_data);
	g_task_set_source_tag (task,nexaris_panel_applet_container_get_applet);
	applet_id = g_strrstr (iid, "::");
	if (!applet_id)  {
		g_task_return_new_error (task,
					 Nexaris_PANEL_APPLET_CONTAINER_ERROR,
					 Nexaris_PANEL_APPLET_CONTAINER_INVALID_APPLET,
					 "Invalid applet iid: %s", iid);
		g_object_unref (task);
		return;
	}

	factory_id = g_strndup (iid, strlen (iid) - strlen (applet_id));
	applet_id += 2;

	/* GTK4 has no multi-screen support; always report screen 0 */
	data = g_new (AppletFactoryData, 1);
	data->factory_id = factory_id;
	data->parameters = g_variant_new ("(si*)", applet_id, 0, props);
	data->cancellable = cancellable ? g_object_ref (cancellable) : NULL;
	g_task_set_task_data (task,data,(GDestroyNotify) applet_factory_data_free);
	bus_name = g_strdup_printf (Nexaris_PANEL_APPLET_BUS_NAME, factory_id);

	container->priv->iid = g_strdup (iid);
	container->priv->name_watcher_id =
		g_bus_watch_name (G_BUS_TYPE_SESSION,
				  bus_name,
				  G_BUS_NAME_WATCHER_FLAGS_AUTO_START,
				  (GBusNameAppearedCallback) on_factory_appeared,
				  NULL,
				  task,
				  NULL);

	g_free (bus_name);
}

void
nexaris_panel_applet_container_add (NexarisPanelAppletContainer *container,
			    GdkDisplay            *display,
			    const gchar          *iid,
			    GCancellable         *cancellable,
			    GAsyncReadyCallback   callback,
			    gpointer              user_data,
			    GVariant             *properties)
{
	g_return_if_fail (PANEL_IS_APPLET_CONTAINER (container));
	g_return_if_fail (iid != NULL);

	nexaris_panel_applet_container_cancel_pending_operations (container);

	nexaris_panel_applet_container_get_applet (container, display, iid, properties,
					   cancellable, callback, user_data);
}

gboolean
nexaris_panel_applet_container_add_finish (NexarisPanelAppletContainer *container,
				   GAsyncResult         *result,
				   GError              **error)
{
	g_return_val_if_fail (g_task_is_valid (result, container), FALSE);
	g_warn_if_fail (g_task_get_source_tag (G_TASK (result)) == nexaris_panel_applet_container_get_applet);
	return g_task_propagate_boolean (G_TASK (result), error);
}

/* Child Properties */
static void
set_applet_property_cb (GObject      *source_object,
			GAsyncResult *res,
			gpointer      user_data)
{
	GDBusConnection      *connection = G_DBUS_CONNECTION (source_object);
	GTask                *task = G_TASK (user_data);
	NexarisPanelAppletContainer *container;
	GVariant             *retvals;
	GError               *error = NULL;

	retvals = g_dbus_connection_call_finish (connection, res, &error);
	if (!retvals) {
		if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
			g_warning ("Error setting property: %s\n", error->message);
		g_task_return_error (task, error);
		return;
	} else {
		g_variant_unref (retvals);
	}

	container = Nexaris_PANEL_APPLET_CONTAINER (g_async_result_get_source_object (G_ASYNC_RESULT (task)));
	g_hash_table_remove (container->priv->pending_ops, task);
	g_task_return_boolean (task,TRUE);
	g_object_unref (task);

	/* g_async_result_get_source_object returns new ref */
	g_object_unref (container);
}

gconstpointer
nexaris_panel_applet_container_child_set (NexarisPanelAppletContainer *container,
				  const gchar          *property_name,
				  const GVariant       *value,
				  GCancellable         *cancellable,
				  GAsyncReadyCallback   callback,
				  gpointer              user_data)
{
	GDBusProxy               *proxy = container->priv->applet_proxy;
	const AppletPropertyInfo *info;
	GTask                    *task;
	if (!proxy)
		return NULL;

	info = nexaris_panel_applet_container_child_property_get_info (property_name);
	if (!info) {
		g_task_report_new_error (G_OBJECT (container),
					 callback, user_data,
					 NULL,
					 Nexaris_PANEL_APPLET_CONTAINER_ERROR,
					 Nexaris_PANEL_APPLET_CONTAINER_INVALID_CHILD_PROPERTY,
					 "%s: Applet has no child property named `%s'",
					 G_STRLOC, property_name);
		return NULL;
	}

	task = g_task_new (G_OBJECT (container),
			   cancellable,
			   callback,
			   user_data);
	g_task_set_source_tag (task,nexaris_panel_applet_container_child_set);

	if (cancellable)
		g_object_ref (cancellable);
	else
		cancellable = g_cancellable_new ();
	g_hash_table_insert (container->priv->pending_ops, task, cancellable);

	g_dbus_connection_call (g_dbus_proxy_get_connection (proxy),
				g_dbus_proxy_get_name (proxy),
				g_dbus_proxy_get_object_path (proxy),
				"org.freedesktop.DBus.Properties",
				"Set",
				g_variant_new ("(ssv)",
					       g_dbus_proxy_get_interface_name (proxy),
					       info->dbus_name,
					       value),
				NULL,
				G_DBUS_CALL_FLAGS_NO_AUTO_START,
				-1, cancellable,
				set_applet_property_cb,
				task);

	return task;
}

gboolean
nexaris_panel_applet_container_child_set_finish (NexarisPanelAppletContainer *container,
					 GAsyncResult         *result,
					 GError              **error)
{
	g_return_val_if_fail (g_task_is_valid (result, container), FALSE);
	g_warn_if_fail (g_task_get_source_tag (G_TASK (result)) == nexaris_panel_applet_container_child_set);
	return g_task_propagate_boolean (G_TASK (result), error);
}

static void
get_applet_property_cb (GObject      *source_object,
			GAsyncResult *res,
			gpointer      user_data)
{
	GDBusConnection      *connection = G_DBUS_CONNECTION (source_object);
	GTask   *task = G_TASK (user_data);
	NexarisPanelAppletContainer *container;
	GVariant             *retvals;
	GVariant             *value, *item;
	GError               *error = NULL;

	retvals = g_dbus_connection_call_finish (connection, res, &error);
	if (!retvals) {
		if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
			g_warning ("Error getting property: %s\n", error->message);
		g_task_return_error (task, error);
		return;
	}

	item = g_variant_get_child_value (retvals, 0);
	value = g_variant_get_variant (item);
	g_variant_unref (item);
	g_variant_unref (retvals);

	container = Nexaris_PANEL_APPLET_CONTAINER (g_async_result_get_source_object (G_ASYNC_RESULT (task)));
	g_hash_table_remove (container->priv->pending_ops, task);
	g_task_return_pointer (task,value,(GDestroyNotify) g_variant_unref);
	g_object_unref (task);

	g_object_unref (container);
}

gconstpointer
nexaris_panel_applet_container_child_get (NexarisPanelAppletContainer *container,
				  const gchar          *property_name,
				  GCancellable         *cancellable,
				  GAsyncReadyCallback   callback,
				  gpointer              user_data)
{
	GDBusProxy               *proxy = container->priv->applet_proxy;
	const AppletPropertyInfo *info;
	GTask                    *task;

	if (!proxy)
		return NULL;

	info = nexaris_panel_applet_container_child_property_get_info (property_name);
	if (!info) {
		g_warning ("nexaris_panel_applet_container_child_get error");
		return NULL;
	}

	task = g_task_new (G_OBJECT (container),
			   cancellable,
			   callback,
			   user_data);
	g_task_set_source_tag (task,nexaris_panel_applet_container_child_get);
	if (cancellable)
		g_object_ref (cancellable);
	else
		cancellable = g_cancellable_new ();
	g_hash_table_insert (container->priv->pending_ops, task, cancellable);

	g_dbus_connection_call (g_dbus_proxy_get_connection (proxy),
				g_dbus_proxy_get_name (proxy),
				g_dbus_proxy_get_object_path (proxy),
				"org.freedesktop.DBus.Properties",
				"Get",
				g_variant_new ("(ss)",
					       g_dbus_proxy_get_interface_name (proxy),
					       info->dbus_name),
				G_VARIANT_TYPE ("(v)"),
				G_DBUS_CALL_FLAGS_NO_AUTO_START,
				-1, cancellable,
				get_applet_property_cb,
				task);

	return task;
}

GVariant *
nexaris_panel_applet_container_child_get_finish (NexarisPanelAppletContainer *container,
					 GAsyncResult         *result,
					 GError              **error)
{
	g_return_val_if_fail (g_task_is_valid (result, container), NULL);
	g_warn_if_fail (g_task_get_source_tag (G_TASK (result)) == nexaris_panel_applet_container_child_get);

	return g_variant_ref (g_task_propagate_pointer (G_TASK (result), error));
}

static void
child_popup_menu_cb (GObject      *source_object,
		     GAsyncResult *res,
		     gpointer      user_data)
{
	GDBusConnection    *connection = G_DBUS_CONNECTION (source_object);
	GTask              *task = G_TASK (user_data);
	GVariant           *retvals;
	GError             *error = NULL;

	retvals = g_dbus_connection_call_finish (connection, res, &error);
	if (!retvals) {
		g_task_return_error (task, error);
		return;
	} else {
		g_variant_unref (retvals);
		g_task_return_boolean (task,TRUE);
	}

	g_object_unref (task);
}

void
nexaris_panel_applet_container_child_popup_menu (NexarisPanelAppletContainer *container,
					 guint                 button,
					 guint32               timestamp,
					 GCancellable         *cancellable,
					 GAsyncReadyCallback   callback,
					 gpointer              user_data)
{
	GTask              *task;
	GDBusProxy         *proxy = container->priv->applet_proxy;

	if (!proxy)
		return;
	task = g_task_new (G_OBJECT (container),
			   cancellable,
			   callback,
			   user_data);
	g_task_set_source_tag (task,nexaris_panel_applet_container_child_popup_menu);

	g_dbus_connection_call (g_dbus_proxy_get_connection (proxy),
				g_dbus_proxy_get_name (proxy),
				g_dbus_proxy_get_object_path (proxy),
				Nexaris_PANEL_APPLET_INTERFACE,
				"PopupMenu",
				g_variant_new ("(uu)", button, timestamp),
				NULL,
				G_DBUS_CALL_FLAGS_NO_AUTO_START,
				-1, cancellable,
				child_popup_menu_cb,
				task);
}

gboolean
nexaris_panel_applet_container_child_popup_menu_finish (NexarisPanelAppletContainer *container,
						GAsyncResult         *result,
						GError              **error)
{
	g_return_val_if_fail (g_task_is_valid (result, container), FALSE);
	g_warn_if_fail (g_task_get_source_tag (G_TASK (result)) == nexaris_panel_applet_container_child_popup_menu);
	return g_task_propagate_boolean (G_TASK (result), error);
}

void
nexaris_panel_applet_container_cancel_operation (NexarisPanelAppletContainer *container,
                                              gconstpointer             operation)
{
	gpointer value = g_hash_table_lookup (container->priv->pending_ops, operation);
	if (value == NULL)
		return;

	g_cancellable_cancel (G_CANCELLABLE (value));
}
