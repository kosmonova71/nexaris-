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

#ifndef __Nexaris_SETTINGS_MANAGER_H
#define __Nexaris_SETTINGS_MANAGER_H

#include <glib-object.h>

G_BEGIN_DECLS

#define Nexaris_TYPE_SETTINGS_MANAGER         (nexaris_settings_manager_get_type ())
#define Nexaris_SETTINGS_MANAGER(o)           (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_TYPE_SETTINGS_MANAGER, NexarisSettingsManager))
#define Nexaris_SETTINGS_MANAGER_CLASS(k)     (G_TYPE_CHECK_CLASS_CAST((k), Nexaris_TYPE_SETTINGS_MANAGER, NexarisSettingsManagerClass))
#define Nexaris_IS_SETTINGS_MANAGER(o)        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_TYPE_SETTINGS_MANAGER))
#define Nexaris_IS_SETTINGS_MANAGER_CLASS(k)  (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_TYPE_SETTINGS_MANAGER))
#define Nexaris_SETTINGS_MANAGER_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_TYPE_SETTINGS_MANAGER, NexarisSettingsManagerClass))

typedef struct NexarisSettingsManagerPrivate NexarisSettingsManagerPrivate;

typedef struct
{
        GObject                      parent;
        NexarisSettingsManagerPrivate  *priv;
} NexarisSettingsManager;

typedef struct
{
        GObjectClass   parent_class;

        void          (* plugin_activated)         (NexarisSettingsManager *manager,
                                                    const char           *name);
        void          (* plugin_deactivated)       (NexarisSettingsManager *manager,
                                                    const char           *name);
} NexarisSettingsManagerClass;

typedef enum
{
        Nexaris_SETTINGS_MANAGER_ERROR_GENERAL
} NexarisSettingsManagerError;

enum
{
        PLUGIN_LOAD_ALL,
        PLUGIN_LOAD_INIT,
        PLUGIN_LOAD_DEFER
};

#define Nexaris_SETTINGS_MANAGER_ERROR nexaris_settings_manager_error_quark ()

GQuark                 nexaris_settings_manager_error_quark   (void);
GType                  nexaris_settings_manager_get_type      (void);

NexarisSettingsManager * nexaris_settings_manager_new        (void);

gboolean              nexaris_settings_manager_start      (NexarisSettingsManager *manager,
                                                        gint                 load_init_flag,
                                                        GError             **error);
void                  nexaris_settings_manager_stop       (NexarisSettingsManager *manager);
gboolean              nexaris_settings_manager_awake      (NexarisSettingsManager *manager,
                                                        GError              **error);

G_END_DECLS

#endif /* __Nexaris_SETTINGS_MANAGER_H */
