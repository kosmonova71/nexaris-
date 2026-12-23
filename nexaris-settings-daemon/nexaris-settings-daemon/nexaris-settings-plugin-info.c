/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2007      William Jon McCann <mccann@jhu.edu>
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
 * Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"

#include <string.h>

#include <glib.h>
#include <glib/gi18n.h>
#include <gmodule.h>
#include <gio/gio.h>
#include <gdk/gdk.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#endif /* GDK_WINDOWING_X11 */
#ifdef GDK_WINDOWING_WAYLAND
#include <gdk/wayland/gdkwayland.h>
#endif /* GDK_WINDOWING_WAYLAND */

#include "nexaris-settings-plugin-info.h"
#include "nexaris-settings-module.h"
#include "nexaris-settings-plugin.h"
#include "nexaris-settings-profile.h"

#define PLUGIN_GROUP "Nexaris Settings Plugin"

#define PLUGIN_PRIORITY_MAX 1
#define PLUGIN_PRIORITY_DEFAULT 100

struct NexarisSettingsPluginInfoPrivate
{
        char                    *file;
        GSettings               *settings;

        char                    *location;
        GTypeModule             *module;

        char                    *name;
        char                    *desc;
        char                   **authors;
        char                    *copyright;
        char                    *website;

        NexarisSettingsPlugin      *plugin;

        guint                    enabled : 1;
        guint                    active : 1;
        guint                    x11_only : 1;
        guint                    wayland_only : 1;

        /* A plugin is unavailable if it is not possible to activate it
           due to an error loading the plugin module */
        guint                    available : 1;

        guint                    enabled_notification_id;

        /* Priority determines the order in which plugins are started and
         * stopped. A lower number means higher priority. */
        int                      priority;
};

enum {
        ACTIVATED,
        DEACTIVATED,
        LAST_SIGNAL
};

static guint signals [LAST_SIGNAL] = { 0, };

G_DEFINE_TYPE_WITH_PRIVATE (NexarisSettingsPluginInfo, nexaris_settings_plugin_info, G_TYPE_OBJECT)

static void
nexaris_settings_plugin_info_finalize (GObject *object)
{
        NexarisSettingsPluginInfo *info;

        g_return_if_fail (object != NULL);
        g_return_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (object));

        info = Nexaris_SETTINGS_PLUGIN_INFO (object);

        g_return_if_fail (info->priv != NULL);

        if (info->priv->plugin != NULL) {
                g_debug ("Unref plugin %s", info->priv->name);

                g_object_unref (info->priv->plugin);

                /* info->priv->module must not be unref since it is not possible to finalize
                 * a type module */
        }

        g_free (info->priv->file);
        g_free (info->priv->location);
        g_free (info->priv->name);
        g_free (info->priv->desc);
        g_free (info->priv->website);
        g_free (info->priv->copyright);
        g_strfreev (info->priv->authors);

	if (info->priv->settings != NULL) {
		g_object_unref (info->priv->settings);
	}

        G_OBJECT_CLASS (nexaris_settings_plugin_info_parent_class)->finalize (object);
}

static void
nexaris_settings_plugin_info_class_init (NexarisSettingsPluginInfoClass *klass)
{
        GObjectClass   *object_class = G_OBJECT_CLASS (klass);

        object_class->finalize = nexaris_settings_plugin_info_finalize;

        signals [ACTIVATED] =
                g_signal_new ("activated",
                              G_TYPE_FROM_CLASS (object_class),
                              G_SIGNAL_RUN_LAST,
                              G_STRUCT_OFFSET (NexarisSettingsPluginInfoClass, activated),
                              NULL,
                              NULL,
                              g_cclosure_marshal_VOID__VOID,
                              G_TYPE_NONE,
                              0);
        signals [DEACTIVATED] =
                g_signal_new ("deactivated",
                              G_TYPE_FROM_CLASS (object_class),
                              G_SIGNAL_RUN_LAST,
                              G_STRUCT_OFFSET (NexarisSettingsPluginInfoClass, deactivated),
                              NULL,
                              NULL,
                              g_cclosure_marshal_VOID__VOID,
                              G_TYPE_NONE,
                              0);
}

static void
nexaris_settings_plugin_info_init (NexarisSettingsPluginInfo *info)
{
        info->priv = nexaris_settings_plugin_info_get_instance_private (info);
}

static void
debug_info (NexarisSettingsPluginInfo *info)
{
        g_debug ("NexarisSettingsPluginInfo: name='%s' file='%s' location='%s'",
                 info->priv->name,
                 info->priv->file,
                 info->priv->location);
}

static gboolean
nexaris_settings_plugin_info_fill_from_file (NexarisSettingsPluginInfo *info,
                                           const char              *filename)
{
        GKeyFile *plugin_file = NULL;
        char     *str;
        int       priority;
        gboolean  ret;

        nexaris_settings_profile_start ("%s", filename);

        ret = FALSE;

        info->priv->file = g_strdup (filename);

        plugin_file = g_key_file_new ();
        if (! g_key_file_load_from_file (plugin_file, filename, G_KEY_FILE_NONE, NULL)) {
                g_warning ("Bad plugin file: %s", filename);
                goto out;
        }

        if (! g_key_file_has_key (plugin_file, PLUGIN_GROUP, "IAge", NULL)) {
                g_debug ("IAge key does not exist in file: %s", filename);
                goto out;
        }

        /* Check IAge=2 */
        if (g_key_file_get_integer (plugin_file, PLUGIN_GROUP, "IAge", NULL) != 0) {
                g_debug ("Wrong IAge in file: %s", filename);
                goto out;
        }

        /* Get Location */
        str = g_key_file_get_string (plugin_file, PLUGIN_GROUP, "Module", NULL);

        if ((str != NULL) && (*str != '\0')) {
                info->priv->location = str;
        } else {
                g_free (str);
                g_warning ("Could not find 'Module' in %s", filename);
                goto out;
        }

        /* Get Name */
        str = g_key_file_get_locale_string (plugin_file, PLUGIN_GROUP, "Name", NULL, NULL);
        if (str != NULL) {
                info->priv->name = str;
        } else {
                g_warning ("Could not find 'Name' in %s", filename);
                goto out;
        }

        /* Get Description */
        str = g_key_file_get_locale_string (plugin_file, PLUGIN_GROUP, "Description", NULL, NULL);
        if (str != NULL) {
                info->priv->desc = str;
        } else {
                g_debug ("Could not find 'Description' in %s", filename);
        }

        /* Get Authors */
        info->priv->authors = g_key_file_get_string_list (plugin_file, PLUGIN_GROUP, "Authors", NULL, NULL);
        if (info->priv->authors == NULL) {
                g_debug ("Could not find 'Authors' in %s", filename);
        }

        /* Get Copyright */
        str = g_key_file_get_string (plugin_file, PLUGIN_GROUP, "Copyright", NULL);
        if (str != NULL) {
                info->priv->copyright = str;
        } else {
                g_debug ("Could not find 'Copyright' in %s", filename);
        }

        /* Get Website */
        str = g_key_file_get_string (plugin_file, PLUGIN_GROUP, "Website", NULL);
        if (str != NULL) {
                info->priv->website = str;
        } else {
                g_debug ("Could not find 'Website' in %s", filename);
        }

        /* Get Priority */
        priority = g_key_file_get_integer (plugin_file, PLUGIN_GROUP, "Priority", NULL);
        if (priority >= PLUGIN_PRIORITY_MAX) {
                info->priv->priority = priority;
        } else {
                info->priv->priority = PLUGIN_PRIORITY_DEFAULT;
        }

        /* Get X11Only */
        info->priv->x11_only =
                g_key_file_get_boolean (plugin_file, PLUGIN_GROUP, "X11Only", NULL);

        /* Get WaylandOnly */
        info->priv->wayland_only =
                g_key_file_get_boolean (plugin_file, PLUGIN_GROUP, "WaylandOnly", NULL);

        g_key_file_free (plugin_file);

        debug_info (info);

        /* If we know nothing about the availability of the plugin,
           set it as available */
        info->priv->available = TRUE;

        ret = TRUE;
 out:
        nexaris_settings_profile_end ("%s", filename);

        return ret;
}

static void
plugin_enabled_cb (GSettings              *settings,
                   gchar                  *key,
                   NexarisSettingsPluginInfo *info)
{
        if (g_settings_get_boolean (settings, key)) {
                nexaris_settings_plugin_info_activate (info);
        } else {
                nexaris_settings_plugin_info_deactivate (info);
        }
}

NexarisSettingsPluginInfo *
nexaris_settings_plugin_info_new_from_file (const char *filename)
{
        NexarisSettingsPluginInfo *info;
        gboolean                 res;

        info = g_object_new (Nexaris_TYPE_SETTINGS_PLUGIN_INFO, NULL);

        res = nexaris_settings_plugin_info_fill_from_file (info, filename);
        if (! res) {
                g_object_unref (info);
                info = NULL;
        }

        return info;
}

static void
_deactivate_plugin (NexarisSettingsPluginInfo *info)
{
        nexaris_settings_plugin_deactivate (info->priv->plugin);
        g_signal_emit (info, signals [DEACTIVATED], 0);
}

gboolean
nexaris_settings_plugin_info_deactivate (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), FALSE);

        if (!info->priv->active || !info->priv->available) {
                return TRUE;
        }

        _deactivate_plugin (info);

        /* Update plugin state */
        info->priv->active = FALSE;

        return TRUE;
}

static gboolean
load_plugin_module (NexarisSettingsPluginInfo *info)
{
        char    *path;
        char    *dirname;
        gboolean ret;

        ret = FALSE;

        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), FALSE);
        g_return_val_if_fail (info->priv->file != NULL, FALSE);
        g_return_val_if_fail (info->priv->location != NULL, FALSE);
        g_return_val_if_fail (info->priv->plugin == NULL, FALSE);
        g_return_val_if_fail (info->priv->available, FALSE);

        nexaris_settings_profile_start ("%s", info->priv->location);

        dirname = g_path_get_dirname (info->priv->file);
        g_return_val_if_fail (dirname != NULL, FALSE);

        path = g_module_build_path (dirname, info->priv->location);
        g_free (dirname);
        g_return_val_if_fail (path != NULL, FALSE);

        info->priv->module = G_TYPE_MODULE (nexaris_settings_module_new (path));
        g_free (path);

        if (!g_type_module_use (info->priv->module)) {
                g_warning ("Cannot load plugin '%s' since file '%s' cannot be read.",
                           info->priv->name,
                           nexaris_settings_module_get_path (Nexaris_SETTINGS_MODULE (info->priv->module)));

                g_object_unref (G_OBJECT (info->priv->module));
                info->priv->module = NULL;

                /* Mark plugin as unavailable and fails */
                info->priv->available = FALSE;

                goto out;
        }

        info->priv->plugin =
                Nexaris_SETTINGS_PLUGIN (nexaris_settings_module_new_object (Nexaris_SETTINGS_MODULE (info->priv->module)));

        g_type_module_unuse (info->priv->module);
        ret = TRUE;
out:
        nexaris_settings_profile_end ("%s", info->priv->location);
        return ret;
}

static gboolean
_activate_plugin (NexarisSettingsPluginInfo *info)
{
        gboolean res = TRUE;

        if (!info->priv->available) {
                /* Plugin is not available, don't try to activate/load it */
                return FALSE;
        }

        if (info->priv->plugin == NULL) {
                res = load_plugin_module (info);
        }

        if (res) {
                nexaris_settings_plugin_activate (info->priv->plugin);
                g_signal_emit (info, signals [ACTIVATED], 0);
        } else {
                g_warning ("Error activating plugin '%s'", info->priv->name);
        }

        return res;
}

gboolean
nexaris_settings_plugin_info_activate (NexarisSettingsPluginInfo *info)
{

        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), FALSE);

        if (! info->priv->available) {
                return FALSE;
        }

        if (info->priv->active) {
                return TRUE;
        }

        if (info->priv->x11_only) {
#ifdef GDK_WINDOWING_X11
                gboolean x11 = GDK_IS_X11_DISPLAY (gdk_display_get_default ());
#else
                gboolean x11 = FALSE;
#endif
                if (!x11) {
                        g_debug ("Plugin '%s' requires X11; not loading on this display",
                                 info->priv->name);
                        return FALSE;
                }
        }

        if (info->priv->wayland_only) {
#ifdef GDK_WINDOWING_WAYLAND
                gboolean wayland = GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ());
#else
                gboolean wayland = FALSE;
#endif
                if (!wayland) {
                        g_debug ("Plugin '%s' requires Wayland; not loading on this display",
                                 info->priv->name);
                        return FALSE;
                }
        }

        if (_activate_plugin (info)) {
                info->priv->active = TRUE;
                return TRUE;
        }

        return FALSE;
}

gboolean
nexaris_settings_plugin_info_is_active (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), FALSE);

        return (info->priv->available && info->priv->active);
}

gboolean
nexaris_settings_plugin_info_get_enabled (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), FALSE);

        return (info->priv->enabled);
}

gboolean
nexaris_settings_plugin_info_get_x11_only (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), FALSE);

        return (info->priv->x11_only);
}

gboolean
nexaris_settings_plugin_info_get_wayland_only (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), FALSE);

        return (info->priv->wayland_only);
}

gboolean
nexaris_settings_plugin_info_is_available (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), FALSE);

        return (info->priv->available != FALSE);
}

const char *
nexaris_settings_plugin_info_get_name (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), NULL);

        return info->priv->name;
}

const char *
nexaris_settings_plugin_info_get_description (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), NULL);

        return info->priv->desc;
}

const char **
nexaris_settings_plugin_info_get_authors (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), (const char **)NULL);

        return (const char **)info->priv->authors;
}

const char *
nexaris_settings_plugin_info_get_website (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), NULL);

        return info->priv->website;
}

const char *
nexaris_settings_plugin_info_get_copyright (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), NULL);

        return info->priv->copyright;
}

const char *
nexaris_settings_plugin_info_get_location (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), NULL);

        return info->priv->location;
}

int
nexaris_settings_plugin_info_get_priority (NexarisSettingsPluginInfo *info)
{
        g_return_val_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info), PLUGIN_PRIORITY_DEFAULT);

        return info->priv->priority;
}

void
nexaris_settings_plugin_info_set_priority (NexarisSettingsPluginInfo *info,
                                         int                      priority)
{
        g_return_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info));

        info->priv->priority = priority;
}

void
nexaris_settings_plugin_info_set_schema (NexarisSettingsPluginInfo *info,
                                      gchar                  *schema)
{
	int priority;

	g_return_if_fail (Nexaris_IS_SETTINGS_PLUGIN_INFO (info));

	info->priv->settings = g_settings_new (schema);
	info->priv->enabled = g_settings_get_boolean (info->priv->settings, "active") != FALSE;

	priority = g_settings_get_int (info->priv->settings, "priority");
	if (priority > 0)
		info->priv->priority = priority;

	g_signal_connect (G_OBJECT (info->priv->settings), "changed::active",
			  G_CALLBACK (plugin_enabled_cb), info);
}
