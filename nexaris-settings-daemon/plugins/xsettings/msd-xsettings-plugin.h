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

#ifndef __Nexaris_XSETTINGS_PLUGIN_H__
#define __Nexaris_XSETTINGS_PLUGIN_H__

#include <glib.h>
#include <glib-object.h>
#include <gmodule.h>

#include "nexaris-settings-plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define Nexaris_TYPE_XSETTINGS_PLUGIN                (nexaris_xsettings_plugin_get_type ())
#define Nexaris_XSETTINGS_PLUGIN(o)                  (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_TYPE_XSETTINGS_PLUGIN, NexarisXSettingsPlugin))
#define Nexaris_XSETTINGS_PLUGIN_CLASS(k)            (G_TYPE_CHECK_CLASS_CAST((k), Nexaris_TYPE_XSETTINGS_PLUGIN, NexarisXSettingsPluginClass))
#define Nexaris_IS_XSETTINGS_PLUGIN(o)               (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_TYPE_XSETTINGS_PLUGIN))
#define Nexaris_IS_XSETTINGS_PLUGIN_CLASS(k)         (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_TYPE_XSETTINGS_PLUGIN))
#define Nexaris_XSETTINGS_PLUGIN_GET_CLASS(o)        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_TYPE_XSETTINGS_PLUGIN, NexarisXSettingsPluginClass))

typedef struct NexarisXSettingsPluginPrivate NexarisXSettingsPluginPrivate;

typedef struct
{
        NexarisSettingsPlugin          parent;
        NexarisXSettingsPluginPrivate *priv;
} NexarisXSettingsPlugin;

typedef struct
{
        NexarisSettingsPluginClass parent_class;
} NexarisXSettingsPluginClass;

GType   nexaris_xsettings_plugin_get_type            (void) G_GNUC_CONST;

/* All the plugins must implement this function */
G_MODULE_EXPORT GType register_nexaris_settings_plugin (GTypeModule *module);

#ifdef __cplusplus
}
#endif

#endif /* __Nexaris_XSETTINGS_PLUGIN_H__ */
