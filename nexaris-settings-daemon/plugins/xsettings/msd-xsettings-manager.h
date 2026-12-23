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

#ifndef __Nexaris_XSETTINGS_MANAGER_H
#define __Nexaris_XSETTINGS_MANAGER_H

#include <glib-object.h>

#ifdef __cplusplus
extern "C" {
#endif

#define Nexaris_TYPE_XSETTINGS_MANAGER         (nexaris_xsettings_manager_get_type ())
#define Nexaris_XSETTINGS_MANAGER(o)           (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_TYPE_XSETTINGS_MANAGER, NexarisXSettingsManager))
#define Nexaris_XSETTINGS_MANAGER_CLASS(k)     (G_TYPE_CHECK_CLASS_CAST((k), Nexaris_TYPE_XSETTINGS_MANAGER, NexarisXSettingsManagerClass))
#define Nexaris_IS_XSETTINGS_MANAGER(o)        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_TYPE_XSETTINGS_MANAGER))
#define Nexaris_IS_XSETTINGS_MANAGER_CLASS(k)  (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_TYPE_XSETTINGS_MANAGER))
#define Nexaris_XSETTINGS_MANAGER_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_TYPE_XSETTINGS_MANAGER, NexarisXSettingsManagerClass))

typedef struct NexarisXSettingsManagerPrivate NexarisXSettingsManagerPrivate;

typedef struct
{
        GObject                     parent;
        NexarisXSettingsManagerPrivate *priv;
} NexarisXSettingsManager;

typedef struct
{
        GObjectClass   parent_class;
} NexarisXSettingsManagerClass;

GType                   nexaris_xsettings_manager_get_type            (void);

NexarisXSettingsManager * nexaris_xsettings_manager_new                 (void);
gboolean                nexaris_xsettings_manager_start               (NexarisXSettingsManager *manager,
                                                                     GError               **error);
void                    nexaris_xsettings_manager_stop                (NexarisXSettingsManager *manager);

#ifdef __cplusplus
}
#endif

#endif /* __Nexaris_XSETTINGS_MANAGER_H */
