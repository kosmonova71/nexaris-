/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2007 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2012-2021 Nexaris Developers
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

#define Nexaris_TYPE_SETTINGS_MANAGER         (mate_settings_manager_get_type ())
#define Nexaris_SETTINGS_MANAGER(o)           (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_TYPE_SETTINGS_MANAGER, MateSettingsManager))
#define Nexaris_SETTINGS_MANAGER_CLASS(k)     (G_TYPE_CHECK_CLASS_CAST((k), Nexaris_TYPE_SETTINGS_MANAGER, MateSettingsManagerClass))
#define Nexaris_IS_SETTINGS_MANAGER(o)        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_TYPE_SETTINGS_MANAGER))
#define Nexaris_IS_SETTINGS_MANAGER_CLASS(k)  (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_TYPE_SETTINGS_MANAGER))
#define Nexaris_SETTINGS_MANAGER_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_TYPE_SETTINGS_MANAGER, MateSettingsManagerClass))

typedef struct MateSettingsManagerPrivate MateSettingsManagerPrivate;

typedef struct
{
        GObject                      parent;
        MateSettingsManagerPrivate  *priv;
} MateSettingsManager;

typedef struct
{
        GObjectClass   parent_class;

        void          (* plugin_activated)         (MateSettingsManager *manager,
                                                    const char           *name);
        void          (* plugin_deactivated)       (MateSettingsManager *manager,
                                                    const char           *name);
} MateSettingsManagerClass;

typedef enum
{
        Nexaris_SETTINGS_MANAGER_ERROR_GENERAL
} MateSettingsManagerError;

enum
{
        PLUGIN_LOAD_ALL,
        PLUGIN_LOAD_INIT,
        PLUGIN_LOAD_DEFER
};

#define Nexaris_SETTINGS_MANAGER_ERROR mate_settings_manager_error_quark ()

GQuark                 mate_settings_manager_error_quark   (void);
GType                  mate_settings_manager_get_type      (void);

MateSettingsManager * mate_settings_manager_new        (void);

gboolean              mate_settings_manager_start      (MateSettingsManager *manager,
                                                        gint                 load_init_flag,
                                                        GError             **error);
void                  mate_settings_manager_stop       (MateSettingsManager *manager);
gboolean              mate_settings_manager_awake      (MateSettingsManager *manager,
                                                        GError              **error);

G_END_DECLS

#endif /* __Nexaris_SETTINGS_MANAGER_H */
