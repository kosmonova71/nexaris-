/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2008 Red Hat, Inc.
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

#ifndef __Nexaris_SETTINGS_PLUGIN_INFO_H__
#define __Nexaris_SETTINGS_PLUGIN_INFO_H__

#include <glib-object.h>
#include <gmodule.h>

#ifdef __cplusplus
extern "C" {
#endif
#define Nexaris_TYPE_SETTINGS_PLUGIN_INFO              (nexaris_settings_plugin_info_get_type())
#define Nexaris_SETTINGS_PLUGIN_INFO(obj)              (G_TYPE_CHECK_INSTANCE_CAST((obj), Nexaris_TYPE_SETTINGS_PLUGIN_INFO, NexarisSettingsPluginInfo))
#define Nexaris_SETTINGS_PLUGIN_INFO_CLASS(klass)      (G_TYPE_CHECK_CLASS_CAST((klass),  Nexaris_TYPE_SETTINGS_PLUGIN_INFO, NexarisSettingsPluginInfoClass))
#define Nexaris_IS_SETTINGS_PLUGIN_INFO(obj)           (G_TYPE_CHECK_INSTANCE_TYPE((obj), Nexaris_TYPE_SETTINGS_PLUGIN_INFO))
#define Nexaris_IS_SETTINGS_PLUGIN_INFO_CLASS(klass)   (G_TYPE_CHECK_CLASS_TYPE ((klass), Nexaris_TYPE_SETTINGS_PLUGIN_INFO))
#define Nexaris_SETTINGS_PLUGIN_INFO_GET_CLASS(obj)    (G_TYPE_INSTANCE_GET_CLASS((obj),  Nexaris_TYPE_SETTINGS_PLUGIN_INFO, NexarisSettingsPluginInfoClass))

typedef struct NexarisSettingsPluginInfoPrivate NexarisSettingsPluginInfoPrivate;

typedef struct
{
        GObject                         parent;
        NexarisSettingsPluginInfoPrivate *priv;
} NexarisSettingsPluginInfo;

typedef struct
{
        GObjectClass parent_class;

        void          (* activated)         (NexarisSettingsPluginInfo *info);
        void          (* deactivated)       (NexarisSettingsPluginInfo *info);
} NexarisSettingsPluginInfoClass;

GType            nexaris_settings_plugin_info_get_type           (void) G_GNUC_CONST;

NexarisSettingsPluginInfo *nexaris_settings_plugin_info_new_from_file (const char *filename);

gboolean         nexaris_settings_plugin_info_activate        (NexarisSettingsPluginInfo *info);
gboolean         nexaris_settings_plugin_info_deactivate      (NexarisSettingsPluginInfo *info);

gboolean         nexaris_settings_plugin_info_is_active       (NexarisSettingsPluginInfo *info);
gboolean         nexaris_settings_plugin_info_get_enabled     (NexarisSettingsPluginInfo *info);
gboolean         nexaris_settings_plugin_info_is_available    (NexarisSettingsPluginInfo *info);
gboolean         nexaris_settings_plugin_info_get_x11_only    (NexarisSettingsPluginInfo *info);
gboolean         nexaris_settings_plugin_info_get_wayland_only (NexarisSettingsPluginInfo *info);

const char      *nexaris_settings_plugin_info_get_name        (NexarisSettingsPluginInfo *info);
const char      *nexaris_settings_plugin_info_get_description (NexarisSettingsPluginInfo *info);
const char     **nexaris_settings_plugin_info_get_authors     (NexarisSettingsPluginInfo *info);
const char      *nexaris_settings_plugin_info_get_website     (NexarisSettingsPluginInfo *info);
const char      *nexaris_settings_plugin_info_get_copyright   (NexarisSettingsPluginInfo *info);
const char      *nexaris_settings_plugin_info_get_location    (NexarisSettingsPluginInfo *info);
int              nexaris_settings_plugin_info_get_priority    (NexarisSettingsPluginInfo *info);

void             nexaris_settings_plugin_info_set_priority    (NexarisSettingsPluginInfo *info,
                                                            int                     priority);
void             nexaris_settings_plugin_info_set_schema      (NexarisSettingsPluginInfo *info,
                                                            gchar                  *schema);
#ifdef __cplusplus
}
#endif

#endif  /* __Nexaris_SETTINGS_PLUGIN_INFO_H__ */
