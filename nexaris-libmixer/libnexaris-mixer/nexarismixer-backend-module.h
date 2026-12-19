/*
 * Copyright (C) 2014 Michal Ratajsky <michal.ratajsky@gmail.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the licence, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see <http://www.gnu.org/licenses/>.
 */

#ifndef NexarisMIXER_BACKEND_MODULE_H
#define NexarisMIXER_BACKEND_MODULE_H

#include <glib.h>
#include <glib-object.h>

#include "nexarismixer-enums.h"

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_BACKEND_MODULE          \
        (nexaris_mixer_backend_module_get_type ())
#define Nexaris_MIXER_BACKEND_MODULE(o)            \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_BACKEND_MODULE, NexarisMixerBackendModule))
#define Nexaris_MIXER_IS_BACKEND_MODULE(o)         \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_BACKEND_MODULE))
#define Nexaris_MIXER_BACKEND_MODULE_CLASS(k)      \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_BACKEND_MODULE, NexarisMixerBackendModuleClass))
#define Nexaris_MIXER_IS_BACKEND_MODULE_CLASS(k)   \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_BACKEND_MODULE))
#define Nexaris_MIXER_BACKEND_MODULE_GET_CLASS(o)  \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_BACKEND_MODULE, NexarisMixerBackendModuleClass))

typedef struct _NexarisMixerBackendInfo           NexarisMixerBackendInfo;
typedef struct _NexarisMixerBackendModule         NexarisMixerBackendModule;
typedef struct _NexarisMixerBackendModuleClass    NexarisMixerBackendModuleClass;
typedef struct _NexarisMixerBackendModulePrivate  NexarisMixerBackendModulePrivate;

struct _NexarisMixerBackendModule
{
    GTypeModule parent;

    /*< private >*/
    NexarisMixerBackendModulePrivate *priv;
};

struct _NexarisMixerBackendModuleClass
{
    GTypeModuleClass parent_class;
};

struct _NexarisMixerBackendInfo
{
    gchar                *name;
    guint                 priority;
    GType                 g_type;
    NexarisMixerBackendFlags backend_flags;
    NexarisMixerBackendType  backend_type;
};

GType                       nexaris_mixer_backend_module_get_type (void) G_GNUC_CONST;

NexarisMixerBackendModule *    nexaris_mixer_backend_module_new      (const gchar            *path);

const NexarisMixerBackendInfo *nexaris_mixer_backend_module_get_info (NexarisMixerBackendModule *module);
const gchar *               nexaris_mixer_backend_module_get_path (NexarisMixerBackendModule *module);

G_END_DECLS

#endif /* NexarisMIXER_BACKEND_MODULE_H */
