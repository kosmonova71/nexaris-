/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2005 - Paolo Maggi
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

#ifndef Nexaris_SETTINGS_MODULE_H
#define Nexaris_SETTINGS_MODULE_H

#include <glib-object.h>

#ifdef __cplusplus
extern "C" {
#endif

#define Nexaris_TYPE_SETTINGS_MODULE               (nexaris_settings_module_get_type ())
#define Nexaris_SETTINGS_MODULE(obj)               (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_SETTINGS_MODULE, NexarisSettingsModule))
#define Nexaris_SETTINGS_MODULE_CLASS(klass)       (G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_TYPE_SETTINGS_MODULE, NexarisSettingsModuleClass))
#define Nexaris_IS_SETTINGS_MODULE(obj)            (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_SETTINGS_MODULE))
#define Nexaris_IS_SETTINGS_MODULE_CLASS(klass)    (G_TYPE_CHECK_CLASS_TYPE ((obj), Nexaris_TYPE_SETTINGS_MODULE))
#define Nexaris_SETTINGS_MODULE_GET_CLASS(obj)     (G_TYPE_INSTANCE_GET_CLASS((obj), Nexaris_TYPE_SETTINGS_MODULE, NexarisSettingsModuleClass))

typedef struct _NexarisSettingsModule NexarisSettingsModule;

GType                    nexaris_settings_module_get_type          (void) G_GNUC_CONST;

NexarisSettingsModule     *nexaris_settings_module_new               (const gchar *path);

const char              *nexaris_settings_module_get_path          (NexarisSettingsModule *module);

GObject                 *nexaris_settings_module_new_object        (NexarisSettingsModule *module);

#ifdef __cplusplus
}
#endif

#endif
