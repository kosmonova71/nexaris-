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

#include "nexarismixer-app-info.h"
#include "nexarismixer-app-info-private.h"

/**
 * SECTION:nexarismixer-app-info
 * @short_description: Application information
 * @include: libnexaris-mixer/nexarismixer.h
 * @see_also: #NexarisMixerStreamControl
 *
 * The #NexarisMixerAppInfo structure describes application properties.
 *
 * See #NexarisMixerStreamControl and the nexaris_mixer_stream_control_get_app_info()
 * function for more information.
 */

/**
 * NexarisMixerAppInfo:
 *
 * The #NexarisMixerAppInfo structure contains only private data and should only
 * be accessed using the provided API.
 */
G_DEFINE_BOXED_TYPE (NexarisMixerAppInfo, nexaris_mixer_app_info,
                     _nexaris_mixer_app_info_copy,
                     _nexaris_mixer_app_info_free)

/**
 * nexaris_mixer_app_info_get_name:
 * @info: a #NexarisMixerAppInfo
 *
 * Gets the name of the application described by @info.
 *
 * Returns: name of the application or %NULL if it is unknown.
 */
const gchar *
nexaris_mixer_app_info_get_name (NexarisMixerAppInfo *info)
{
    g_return_val_if_fail (info != NULL, NULL);

    return info->name;
}

/**
 * nexaris_mixer_app_info_get_id:
 * @info: a #NexarisMixerAppInfo
 *
 * Gets the identifier of the application described by @info
 * (e.g. org.example.app).
 *
 * Returns: identifier of the application or %NULL if it is unknown.
 */
const gchar *
nexaris_mixer_app_info_get_id (NexarisMixerAppInfo *info)
{
    g_return_val_if_fail (info != NULL, NULL);

    return info->id;
}

/**
 * nexaris_mixer_app_info_get_version:
 * @info: a #NexarisMixerAppInfo
 *
 * Gets the version of the application described by @info.
 *
 * Returns: version of the application or %NULL if it is unknown.
 */
const gchar *
nexaris_mixer_app_info_get_version (NexarisMixerAppInfo *info)
{
    g_return_val_if_fail (info != NULL, NULL);

    return info->version;
}

/**
 * nexaris_mixer_app_info_get_icon:
 * @info: a #NexarisMixerAppInfo
 *
 * Gets the XDG icon name of the application described by @info.
 *
 * Returns: icon name of the application or %NULL if it is unknown.
 */
const gchar *
nexaris_mixer_app_info_get_icon (NexarisMixerAppInfo *info)
{
    g_return_val_if_fail (info != NULL, NULL);

    return info->icon;
}

/**
 * _nexaris_mixer_app_info_new:
 *
 * Creates a new empty #NexarisMixerAppInfo structure.
 *
 * Returns: a new #NexarisMixerAppInfo.
 */
NexarisMixerAppInfo *
_nexaris_mixer_app_info_new (void)
{
    return g_slice_new0 (NexarisMixerAppInfo);
}

/**
 * _nexaris_mixer_app_info_set_name:
 * @info: a #NexarisMixerAppInfo
 * @name: the application name to set
 *
 * Sets the name of the application described by @info.
 */
void
_nexaris_mixer_app_info_set_name (NexarisMixerAppInfo *info, const gchar *name)
{
    g_return_if_fail (info != NULL);

    g_free (info->name);

    info->name = g_strdup (name);
}

/**
 * _nexaris_mixer_app_info_set_id:
 * @info: a #NexarisMixerAppInfo
 * @id: the application identifier to set
 *
 * Sets the identifier of the application described by @info.
 */
void
_nexaris_mixer_app_info_set_id (NexarisMixerAppInfo *info, const gchar *id)
{
    g_return_if_fail (info != NULL);

    g_free (info->id);

    info->id = g_strdup (id);
}

/**
 * _nexaris_mixer_app_info_set_version:
 * @info: a #NexarisMixerAppInfo
 * @version: the application version to set
 *
 * Sets the version of the application described by @info.
 */
void
_nexaris_mixer_app_info_set_version (NexarisMixerAppInfo *info, const gchar *version)
{
    g_return_if_fail (info != NULL);

    g_free (info->version);

    info->version = g_strdup (version);
}

/**
 * _nexaris_mixer_app_info_set_version:
 * @info: a #NexarisMixerAppInfo
 * @icon: the application icon name to set
 *
 * Sets the XDG icon name of the application described by @info.
 */
void
_nexaris_mixer_app_info_set_icon (NexarisMixerAppInfo *info, const gchar *icon)
{
    g_return_if_fail (info != NULL);

    g_free (info->icon);

    info->icon = g_strdup (icon);
}

/**
 * _nexaris_mixer_app_info_copy:
 * @info: a #NexarisMixerAppInfo
 *
 * Creates a copy of the #NexarisMixerAppInfo.
 *
 * Returns: a copy of the given @info.
 */
NexarisMixerAppInfo *
_nexaris_mixer_app_info_copy (NexarisMixerAppInfo *info)
{
    NexarisMixerAppInfo *info2;

    g_return_val_if_fail (info != NULL, NULL);

    info2 = _nexaris_mixer_app_info_new ();
    info2->name     = g_strdup (info->name);
    info2->id       = g_strdup (info->id);
    info2->version  = g_strdup (info->version);
    info2->icon     = g_strdup (info->icon);

    return info2;
}

/**
 * _nexaris_mixer_app_info_free:
 * @info: a #NexarisMixerAppInfo
 *
 * Frees the #NexarisMixerAppInfo.
 */
void
_nexaris_mixer_app_info_free (NexarisMixerAppInfo *info)
{
    g_return_if_fail (info != NULL);

    g_free (info->name);
    g_free (info->id);
    g_free (info->version);
    g_free (info->icon);

    g_slice_free (NexarisMixerAppInfo, info);
}
