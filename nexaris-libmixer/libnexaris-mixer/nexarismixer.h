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

#ifndef NexarisMIXER_H
#define NexarisMIXER_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-types.h>

#include <libnexaris-mixer/nexarismixer-app-info.h>
#include <libnexaris-mixer/nexarismixer-context.h>
#include <libnexaris-mixer/nexarismixer-device.h>
#include <libnexaris-mixer/nexarismixer-device-switch.h>
#include <libnexaris-mixer/nexarismixer-enums.h>
#include <libnexaris-mixer/nexarismixer-enum-types.h>
#include <libnexaris-mixer/nexarismixer-stored-control.h>
#include <libnexaris-mixer/nexarismixer-stream.h>
#include <libnexaris-mixer/nexarismixer-stream-control.h>
#include <libnexaris-mixer/nexarismixer-stream-switch.h>
#include <libnexaris-mixer/nexarismixer-stream-toggle.h>
#include <libnexaris-mixer/nexarismixer-switch.h>
#include <libnexaris-mixer/nexarismixer-switch-option.h>
#include <libnexaris-mixer/nexarismixer-version.h>

G_BEGIN_DECLS

gboolean nexaris_mixer_init           (void);
gboolean nexaris_mixer_is_initialized (void);

G_END_DECLS

#endif /* NexarisMIXER_H */
