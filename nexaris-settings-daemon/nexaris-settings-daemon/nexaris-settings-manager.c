/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2007 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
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
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"

#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>

#include <glib/gi18n.h>
#include <gio/gio.h>
#include <gtk/gtk.h>

#include "nexaris-settings-plugin-info.h"
#include "nexaris-settings-manager.h"
#include "nexaris-settings-profile.h"

#define MSD_MANAGER_DBUS_PATH "/org/nexaris/SettingsDaemon"
#define MSD_MANAGER_DBUS_NAME "org.nexaris.SettingsDaemon"

#define DEFAULT_SETTINGS_PREFIX "org.nexaris.SettingsDaemon"

#define PLUGIN_EXT ".nexaris-settings-plugin"

static void
nexaris_settings_manager_finalize (GObject *object);

static const gchar introspection_xml[] =
"<node name='/org/nexaris/SettingsDaemon'>"
"  <interface name='org.nexaris.SettingsDaemon'>"
"    <method name='Awake'/>"
"    <method name='Start'/>"
"    <signal name='PluginActivated'>"
"      <arg name='name' type='s'/>"
"    </signal>"
"    <signal name='PluginDeactivated'>"
"      <arg name='name' type='s'/>"
"    </signal>"
"  </interface>"
"</node>";

struct NexarisSettingsManagerPrivate
{
        GDBusNodeInfo              *introspection_data;
        GDBusConnection            *connection;
        guint                       dbus_register_object_id;
        GCancellable               *cancellable;

        GSList                     *plugins;
        gint                        init_load_priority;
        gint                        load_init_flag;
};

enum {
        PLUGIN_ACTIVATED,
        PLUGIN_DEACTIVATED,
        LAST_SIGNAL
};

static guint signals [LAST_SIGNAL] = { 0, };

G_DEFINE_TYPE_WITH_PRIVATE (NexarisSettingsManager, nexaris_settings_manager, G_TYPE_OBJECT)

static gpointer manager_object = NULL;

GQuark
nexaris_settings_manager_error_quark (void)
{
        static GQuark ret = 0;
        if (ret == 0) {
                ret = g_quark_from_static_string ("nexaris_settings_manager_error");
        }

        return ret;
}

static void
maybe_activate_plugin (NexarisSettingsPluginInfo *info,
                       NexarisSettingsManager    *manager)
{
        if (nexaris_settings_plugin_info_get_enabled (info)) {
                int plugin_priority;
                plugin_priority = nexaris_settings_plugin_info_get_priority (info);

                if (manager->priv->load_init_flag == PLUGIN_LOAD_ALL ||
                   (manager->priv->load_init_flag == PLUGIN_LOAD_INIT && plugin_priority <= manager->priv->init_load_priority) ||
                   (manager->priv->load_init_flag == PLUGIN_LOAD_DEFER && plugin_priority > manager->priv->init_load_priority)) {
                        gboolean res;
                        res = nexaris_settings_plugin_info_activate (info);
                        if (res) {
                                g_debug ("Plugin %s: active", nexaris_settings_plugin_info_get_location (info));
                        } else {
                                g_debug ("Plugin %s: activation failed", nexaris_settings_plugin_info_get_location (info));
                        }
                } else {
                        g_debug ("Plugin %s: loading deferred or previously loaded", nexaris_settings_plugin_info_get_location (info));
                }
        } else {
                g_debug ("Plugin %s: inactive", nexaris_settings_plugin_info_get_location (info));
        }
}

static gint
compare_location (NexarisSettingsPluginInfo *a,
                  NexarisSettingsPluginInfo *b)
{
        const char *loc_a;
        const char *loc_b;

        loc_a = nexaris_settings_plugin_info_get_location (a);
        loc_b = nexaris_settings_plugin_info_get_location (b);

        if (loc_a == NULL || loc_b == NULL) {
                return -1;
        }

        return strcmp (loc_a, loc_b);
}

static int
compare_priority (NexarisSettingsPluginInfo *a,
                  NexarisSettingsPluginInfo *b)
{
        return nexaris_settings_plugin_info_get_priority (a) - nexaris_settings_plugin_info_get_priority (b);
}

static void
on_plugin_activated (NexarisSettingsPluginInfo *info,
                     NexarisSettingsManager    *manager)
{
        const char *name;
        name = nexaris_settings_plugin_info_get_location (info);
        g_debug ("NexarisSettingsManager: emitting plugin-activated %s", name);
        g_signal_emit (manager, signals [PLUGIN_ACTIVATED], 0, name);
}

static void
on_plugin_deactivated (NexarisSettingsPluginInfo *info,
                       NexarisSettingsManager    *manager)
{
        const char *name;
        name = nexaris_settings_plugin_info_get_location (info);
        g_debug ("NexarisSettingsManager: emitting plugin-deactivated %s", name);
        g_signal_emit (manager, signals [PLUGIN_DEACTIVATED], 0, name);
}

static gboolean
is_item_in_schema (char       **items,
                   const char  *item)
{
	while (*items) {
	       if (g_strcmp0 (*items++, item) == 0)
		       return TRUE;
	}
	return FALSE;
}

static gboolean
is_schema (const char *schema)
{
        GSettingsSchemaSource *source = NULL;
        gchar **non_relocatable = NULL;
        gchar **relocatable = NULL;
        gboolean in_schema;

        source = g_settings_schema_source_get_default ();
        if (!source)
                return FALSE;

        g_settings_schema_source_list_schemas (source, TRUE, &non_relocatable, &relocatable);

        in_schema = (is_item_in_schema (non_relocatable, schema) ||
                is_item_in_schema (relocatable, schema));

        g_strfreev (non_relocatable);
        g_strfreev (relocatable);

        return in_schema;
}

static void
_load_file (NexarisSettingsManager *manager,
            const char           *filename)
{
        NexarisSettingsPluginInfo  *info;
        char                    *schema;
        GSList                  *l;

        g_debug ("Loading plugin: %s", filename);
        nexaris_settings_profile_start ("%s", filename);

        info = nexaris_settings_plugin_info_new_from_file (filename);
        if (info == NULL) {
                goto out;
        }

        l = g_slist_find_custom (manager->priv->plugins,
                                 info,
                                 (GCompareFunc) compare_location);
        if (l != NULL) {
                goto out;
        }

        schema = g_strdup_printf ("%s.plugins.%s",
                                  DEFAULT_SETTINGS_PREFIX,
                                  nexaris_settings_plugin_info_get_location (info));

	/* Ignore unknown schemas or else we'll assert */
	if (is_schema (schema)) {
	       manager->priv->plugins = g_slist_prepend (manager->priv->plugins,
		                                         g_object_ref (info));

	       g_signal_connect (info, "activated",
		                 G_CALLBACK (on_plugin_activated), manager);
	       g_signal_connect (info, "deactivated",
		                 G_CALLBACK (on_plugin_deactivated), manager);

	       /* Also sets priority for plugins */
	       nexaris_settings_plugin_info_set_schema (info, schema);
	} else {
	       g_warning ("Ignoring unknown module '%s'", schema);
	}

        g_free (schema);

 out:
        if (info != NULL) {
                g_object_unref (info);
        }

        nexaris_settings_profile_end ("%s", filename);
}

static void
_load_dir (NexarisSettingsManager *manager,
           const char           *path)
{
        GError     *error;
        GDir       *d;
        const char *name;

        g_debug ("Loading settings plugins from dir: %s", path);
        nexaris_settings_profile_start (NULL);

        error = NULL;
        d = g_dir_open (path, 0, &error);
        if (d == NULL) {
                g_warning ("%s", error->message);
                g_error_free (error);
                return;
        }

        while ((name = g_dir_read_name (d))) {
                char *filename;

                if (!g_str_has_suffix (name, PLUGIN_EXT)) {
                        continue;
                }

                filename = g_build_filename (path, name, NULL);
                if (g_file_test (filename, G_FILE_TEST_IS_REGULAR)) {
                        _load_file (manager, filename);
                }
                g_free (filename);
        }

        g_dir_close (d);

        nexaris_settings_profile_end (NULL);
}

static void
_load_all (NexarisSettingsManager *manager)
{
        nexaris_settings_profile_start (NULL);

        /* load system plugins */
        _load_dir (manager, Nexaris_SETTINGS_PLUGINDIR G_DIR_SEPARATOR_S);

        manager->priv->plugins = g_slist_sort (manager->priv->plugins, (GCompareFunc) compare_priority);
        g_slist_foreach (manager->priv->plugins, (GFunc) maybe_activate_plugin, manager);
        nexaris_settings_profile_end (NULL);
}

static void
_unload_plugin (NexarisSettingsPluginInfo *info, gpointer user_data)
{
        if (nexaris_settings_plugin_info_get_enabled (info)) {
                nexaris_settings_plugin_info_deactivate (info);
        }
        g_object_unref (info);
}

static void
_unload_all (NexarisSettingsManager *manager)
{
         g_slist_foreach (manager->priv->plugins, (GFunc) _unload_plugin, NULL);
         g_slist_free (manager->priv->plugins);
         manager->priv->plugins = NULL;
}

/*
  Example:
  dbus-send --session --dest=org.nexaris.SettingsDaemon \
  --type=method_call --print-reply --reply-timeout=2000 \
  /org/nexaris/SettingsDaemon \
  org.nexaris.SettingsDaemon.Awake
*/
gboolean
nexaris_settings_manager_awake (NexarisSettingsManager *manager,
                              GError              **error)
{
        g_debug ("Awake called");
        return nexaris_settings_manager_start (manager, PLUGIN_LOAD_ALL, error);
}

static void
handle_method_call (GDBusConnection       *connection,
                    const gchar           *sender,
                    const gchar           *object_path,
                    const gchar           *interface_name,
                    const gchar           *method_name,
                    GVariant              *parameters,
                    GDBusMethodInvocation *invocation,
                    gpointer               user_data)
{
        NexarisSettingsManager *manager = (NexarisSettingsManager *) user_data;
        GError *error = NULL;

        g_debug ("Calling method '%s' for settings daemon", method_name);

        if (g_strcmp0 (method_name, "Awake") == 0) {
                if (nexaris_settings_manager_awake (manager, &error) == FALSE)
                        g_dbus_method_invocation_return_gerror (invocation, error);
                else
                        g_dbus_method_invocation_return_value (invocation, NULL);
        } else if (g_strcmp0 (method_name, "Start") == 0) {
                if (nexaris_settings_manager_start (manager, PLUGIN_LOAD_INIT, &error) == FALSE)
                        g_dbus_method_invocation_return_gerror (invocation, error);
                else
                        g_dbus_method_invocation_return_value (invocation, NULL);
        }
}

static const GDBusInterfaceVTable interface_vtable =
{
  .method_call = handle_method_call
};

static void
on_bus_gotten (GObject             *source_object,
               GAsyncResult        *res,
               NexarisSettingsManager *manager)
{
        GDBusConnection *connection;
        GError *error = NULL;

        connection = g_bus_get_finish (res, &error);
        if (connection == NULL) {
                if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
                        g_warning ("Could not get session bus: %s", error->message);
                g_error_free (error);
                return;
        }
        manager->priv->connection = connection;

        manager->priv->dbus_register_object_id = g_dbus_connection_register_object (connection,
                                                                                    MSD_MANAGER_DBUS_PATH,
                                                                                    manager->priv->introspection_data->interfaces[0],
										    &interface_vtable,
                                                                                    manager,
                                                                                    NULL,
                                                                                    NULL);
        g_assert (manager->priv->dbus_register_object_id > 0);
}

static void
register_manager (NexarisSettingsManager *manager)
{
        manager->priv->introspection_data = g_dbus_node_info_new_for_xml (introspection_xml, NULL);
        g_assert (manager->priv->introspection_data != NULL);

        manager->priv->cancellable = g_cancellable_new ();

        g_bus_get (G_BUS_TYPE_SESSION,
                   manager->priv->cancellable,
                   (GAsyncReadyCallback) on_bus_gotten,
                   manager);
}

gboolean
nexaris_settings_manager_start (NexarisSettingsManager *manager,
                              gint               load_init_flag,
                              GError             **error)
{
        gboolean ret;

        g_debug ("Starting settings manager");

        ret = FALSE;

        nexaris_settings_profile_start (NULL);

        if (!g_module_supported ()) {
                g_warning ("nexaris-settings-daemon is not able to initialize the plugins.");
                g_set_error (error,
                             Nexaris_SETTINGS_MANAGER_ERROR,
                             Nexaris_SETTINGS_MANAGER_ERROR_GENERAL,
                             "Plugins not supported");

                goto out;
        }

        manager->priv->load_init_flag = load_init_flag;
        _load_all (manager);
        nexaris_settings_profile_end ("initializing plugins");

        ret = TRUE;
 out:
        nexaris_settings_profile_end (NULL);

        return ret;
}

void
nexaris_settings_manager_stop (NexarisSettingsManager *manager)
{
        g_debug ("Stopping settings manager");

        _unload_all (manager);
}

static void
nexaris_settings_manager_dispose (GObject *object)
{
        NexarisSettingsManager *manager;

        manager = Nexaris_SETTINGS_MANAGER (object);

        nexaris_settings_manager_stop (manager);

        G_OBJECT_CLASS (nexaris_settings_manager_parent_class)->dispose (object);
}

static void
nexaris_settings_manager_class_init (NexarisSettingsManagerClass *klass)
{
        GObjectClass   *object_class = G_OBJECT_CLASS (klass);

        object_class->dispose = nexaris_settings_manager_dispose;
        object_class->finalize = nexaris_settings_manager_finalize;

        signals [PLUGIN_ACTIVATED] =
                g_signal_new ("plugin-activated",
                              G_TYPE_FROM_CLASS (object_class),
                              G_SIGNAL_RUN_LAST,
                              G_STRUCT_OFFSET (NexarisSettingsManagerClass, plugin_activated),
                              NULL,
                              NULL,
                              g_cclosure_marshal_VOID__STRING,
                              G_TYPE_NONE,
                              1, G_TYPE_STRING);
        signals [PLUGIN_DEACTIVATED] =
                g_signal_new ("plugin-deactivated",
                              G_TYPE_FROM_CLASS (object_class),
                              G_SIGNAL_RUN_LAST,
                              G_STRUCT_OFFSET (NexarisSettingsManagerClass, plugin_deactivated),
                              NULL,
                              NULL,
                              g_cclosure_marshal_VOID__STRING,
                              G_TYPE_NONE,
                              1, G_TYPE_STRING);
}

static void
nexaris_settings_manager_init (NexarisSettingsManager *manager)
{
        char      *schema;

        manager->priv = nexaris_settings_manager_get_instance_private (manager);

        schema = g_strdup_printf ("%s.plugins", DEFAULT_SETTINGS_PREFIX);
        if (is_schema (schema)) {
                GSettings *settings;

                settings = g_settings_new (schema);
                manager->priv->init_load_priority = g_settings_get_int (settings, "init-load-priority");
                g_object_unref (settings);
        }
        g_free (schema);
}

static void
nexaris_settings_manager_finalize (GObject *object)
{
        NexarisSettingsManager *manager;

        g_return_if_fail (object != NULL);
        g_return_if_fail (Nexaris_IS_SETTINGS_MANAGER (object));

        manager = Nexaris_SETTINGS_MANAGER (object);

        g_return_if_fail (manager->priv != NULL);

        G_OBJECT_CLASS (nexaris_settings_manager_parent_class)->finalize (object);
}

NexarisSettingsManager *
nexaris_settings_manager_new (void)
{
        if (manager_object != NULL) {
                g_object_ref (manager_object);
        } else {
                manager_object = g_object_new (Nexaris_TYPE_SETTINGS_MANAGER,
                                               NULL);
                g_object_add_weak_pointer (manager_object,
                                           (gpointer *) &manager_object);
                register_manager (manager_object);
        }

        return Nexaris_SETTINGS_MANAGER (manager_object);
}
