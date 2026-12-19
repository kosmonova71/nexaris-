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

#ifndef NexarisMIXER_APP_INFO_PRIVATE_H
#define NexarisMIXER_APP_INFO_PRIVATE_H

#include <glib.h>

#include "nexarismixer-types.h"

G_BEGIN_DECLS

struct _NexarisMixerAppInfo
{
    gchar *name;
    gchar *id;
    gchar *version;
    gchar *icon;
};

NexarisMixerAppInfo *_nexaris_mixer_app_info_new         (void);

void              _nexaris_mixer_app_info_set_name    (NexarisMixerAppInfo *info,
                                                    const gchar      *name);
void              _nexaris_mixer_app_info_set_id      (NexarisMixerAppInfo *info,
                                                    const gchar      *id);
void              _nexaris_mixer_app_info_set_version (NexarisMixerAppInfo *info,
                                                    const gchar      *version);
void              _nexaris_mixer_app_info_set_icon    (NexarisMixerAppInfo *info,
                                                    const gchar      *icon);

NexarisMixerAppInfo *_nexaris_mixer_app_info_copy        (NexarisMixerAppInfo *info);
void              _nexaris_mixer_app_info_free        (NexarisMixerAppInfo *info);

G_END_DECLS

#endif /* NexarisMIXER_APP_INFO_PRIVATE_H */
