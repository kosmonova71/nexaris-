/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2007 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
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

#include <glib/gi18n-lib.h>
#include <gmodule.h>

#include "nexaris-settings-plugin.h"
#include "msd-xsettings-plugin.h"
#include "msd-xsettings-manager.h"

struct NexarisXSettingsPluginPrivate {
        NexarisXSettingsManager *manager;
};

Nexaris_SETTINGS_PLUGIN_REGISTER_WITH_PRIVATE (NexarisXSettingsPlugin, nexaris_xsettings_plugin)

static void
nexaris_xsettings_plugin_init (NexarisXSettingsPlugin *plugin)
{
        plugin->priv = nexaris_xsettings_plugin_get_instance_private (plugin);

        g_debug ("NexarisXSettingsPlugin initializing");

        plugin->priv->manager = nexaris_xsettings_manager_new ();
}

static void
nexaris_xsettings_plugin_finalize (GObject *object)
{
        NexarisXSettingsPlugin *plugin;

        g_return_if_fail (object != NULL);
        g_return_if_fail (Nexaris_IS_XSETTINGS_PLUGIN (object));

        g_debug ("NexarisXSettingsPlugin finalizing");

        plugin = Nexaris_XSETTINGS_PLUGIN (object);

        g_return_if_fail (plugin->priv != NULL);

        if (plugin->priv->manager != NULL) {
                g_object_unref (plugin->priv->manager);
        }

        G_OBJECT_CLASS (nexaris_xsettings_plugin_parent_class)->finalize (object);
}

static void
impl_activate (NexarisSettingsPlugin *plugin)
{
        gboolean res;
        GError  *error;

        g_debug ("Activating xsettings plugin");

        error = NULL;
        res = nexaris_xsettings_manager_start (Nexaris_XSETTINGS_PLUGIN (plugin)->priv->manager, &error);
        if (! res) {
                g_warning ("Unable to start xsettings manager: %s", error->message);
                g_error_free (error);
        }
}

static void
impl_deactivate (NexarisSettingsPlugin *plugin)
{
        g_debug ("Deactivating xsettings plugin");
        nexaris_xsettings_manager_stop (Nexaris_XSETTINGS_PLUGIN (plugin)->priv->manager);
}

static void
nexaris_xsettings_plugin_class_init (NexarisXSettingsPluginClass *klass)
{
        GObjectClass             *object_class = G_OBJECT_CLASS (klass);
        NexarisSettingsPluginClass *plugin_class = Nexaris_SETTINGS_PLUGIN_CLASS (klass);

        object_class->finalize = nexaris_xsettings_plugin_finalize;

        plugin_class->activate = impl_activate;
        plugin_class->deactivate = impl_deactivate;
}

static void
nexaris_xsettings_plugin_class_finalize (NexarisXSettingsPluginClass *klass)
{
}
