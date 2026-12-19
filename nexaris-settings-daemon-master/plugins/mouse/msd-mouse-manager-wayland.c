/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2026 Nexaris Developers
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
 * along with this program; if not, write to the Free
 * Software Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include "config.h"

#include <gio/gio.h>

#include "nexaris-settings-profile.h"
#include "msd-mouse-manager.h"
#include "msd-mouse-wayfire.h"

#define Nexaris_MOUSE_SCHEMA "org.nexaris.peripherals-mouse"
#define Nexaris_TOUCHPAD_SCHEMA "org.nexaris.peripherals-touchpad"

struct MsdMouseManagerPrivate
{
        GSettings *settings_mouse;
        GSettings *settings_touchpad;
        guint idle_id;
};

G_DEFINE_TYPE_WITH_PRIVATE (MsdMouseManager, msd_mouse_manager, G_TYPE_OBJECT)

static gpointer manager_object = NULL;

static void
settings_changed (GSettings       *settings G_GNUC_UNUSED,
                  const gchar     *key G_GNUC_UNUSED,
                  MsdMouseManager *manager)
{
        msd_mouse_wayfire_apply_settings (manager->priv->settings_mouse,
                                         manager->priv->settings_touchpad);
}

static gboolean
msd_mouse_manager_idle_cb (gpointer user_data)
{
        MsdMouseManager *manager = MSD_MOUSE_MANAGER (user_data);

        manager->priv->idle_id = 0;
        nexaris_settings_profile_start (NULL);

        manager->priv->settings_mouse = g_settings_new (Nexaris_MOUSE_SCHEMA);
        manager->priv->settings_touchpad = g_settings_new (Nexaris_TOUCHPAD_SCHEMA);

        g_signal_connect (manager->priv->settings_mouse, "changed",
                          G_CALLBACK (settings_changed), manager);
        g_signal_connect (manager->priv->settings_touchpad, "changed",
                          G_CALLBACK (settings_changed), manager);

        msd_mouse_wayfire_apply_settings (manager->priv->settings_mouse,
                                         manager->priv->settings_touchpad);

        nexaris_settings_profile_end (NULL);
        return G_SOURCE_REMOVE;
}

static void
msd_mouse_manager_finalize (GObject *object)
{
        MsdMouseManager *manager = MSD_MOUSE_MANAGER (object);

        if (manager->priv->idle_id != 0)
                g_source_remove (manager->priv->idle_id);
        g_clear_object (&manager->priv->settings_mouse);
        g_clear_object (&manager->priv->settings_touchpad);

        G_OBJECT_CLASS (msd_mouse_manager_parent_class)->finalize (object);
}

static void
msd_mouse_manager_class_init (MsdMouseManagerClass *klass)
{
        G_OBJECT_CLASS (klass)->finalize = msd_mouse_manager_finalize;
}

static void
msd_mouse_manager_init (MsdMouseManager *manager)
{
        manager->priv = msd_mouse_manager_get_instance_private (manager);
}

gboolean
msd_mouse_manager_start (MsdMouseManager *manager,
                         GError         **error G_GNUC_UNUSED)
{
        nexaris_settings_profile_start (NULL);
        if (manager->priv->idle_id == 0 &&
            manager->priv->settings_mouse == NULL)
                manager->priv->idle_id = g_idle_add (msd_mouse_manager_idle_cb,
                                                     manager);
        nexaris_settings_profile_end (NULL);
        return TRUE;
}

void
msd_mouse_manager_stop (MsdMouseManager *manager)
{
        if (manager->priv->idle_id != 0) {
                g_source_remove (manager->priv->idle_id);
                manager->priv->idle_id = 0;
        }

        g_clear_object (&manager->priv->settings_mouse);
        g_clear_object (&manager->priv->settings_touchpad);
}

MsdMouseManager *
msd_mouse_manager_new (void)
{
        if (manager_object != NULL) {
                g_object_ref (manager_object);
        } else {
                manager_object = g_object_new (MSD_TYPE_MOUSE_MANAGER, NULL);
                g_object_add_weak_pointer (manager_object,
                                           (gpointer *) &manager_object);
        }

        return MSD_MOUSE_MANAGER (manager_object);
}
