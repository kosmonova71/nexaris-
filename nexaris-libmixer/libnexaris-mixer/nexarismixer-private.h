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

#ifndef NexarisMIXER_PRIVATE_H
#define NexarisMIXER_PRIVATE_H

#include <glib.h>

#include "nexarismixer-enums.h"

#include "nexarismixer-app-info-private.h"
#include "nexarismixer-backend.h"
#include "nexarismixer-backend-module.h"
#include "nexarismixer-stream-private.h"
#include "nexarismixer-stream-control-private.h"
#include "nexarismixer-switch-private.h"
#include "nexarismixer-switch-option-private.h"

G_BEGIN_DECLS

#define Nexaris_MIXER_IS_LEFT_CHANNEL(c)                   \
    ((c) == Nexaris_MIXER_CHANNEL_FRONT_LEFT ||            \
     (c) == Nexaris_MIXER_CHANNEL_BACK_LEFT ||             \
     (c) == Nexaris_MIXER_CHANNEL_FRONT_LEFT_CENTER ||     \
     (c) == Nexaris_MIXER_CHANNEL_SIDE_LEFT ||             \
     (c) == Nexaris_MIXER_CHANNEL_TOP_FRONT_LEFT ||        \
     (c) == Nexaris_MIXER_CHANNEL_TOP_BACK_LEFT)

#define Nexaris_MIXER_IS_RIGHT_CHANNEL(c)                  \
    ((c) == Nexaris_MIXER_CHANNEL_FRONT_RIGHT ||           \
     (c) == Nexaris_MIXER_CHANNEL_BACK_RIGHT ||            \
     (c) == Nexaris_MIXER_CHANNEL_FRONT_RIGHT_CENTER ||    \
     (c) == Nexaris_MIXER_CHANNEL_SIDE_RIGHT ||            \
     (c) == Nexaris_MIXER_CHANNEL_TOP_FRONT_RIGHT ||       \
     (c) == Nexaris_MIXER_CHANNEL_TOP_BACK_RIGHT)

#define Nexaris_MIXER_IS_FRONT_CHANNEL(c)                  \
    ((c) == Nexaris_MIXER_CHANNEL_FRONT_LEFT ||            \
     (c) == Nexaris_MIXER_CHANNEL_FRONT_RIGHT ||           \
     (c) == Nexaris_MIXER_CHANNEL_FRONT_CENTER ||          \
     (c) == Nexaris_MIXER_CHANNEL_FRONT_LEFT_CENTER ||     \
     (c) == Nexaris_MIXER_CHANNEL_FRONT_RIGHT_CENTER ||    \
     (c) == Nexaris_MIXER_CHANNEL_TOP_FRONT_LEFT ||        \
     (c) == Nexaris_MIXER_CHANNEL_TOP_FRONT_RIGHT ||       \
     (c) == Nexaris_MIXER_CHANNEL_TOP_FRONT_CENTER)

#define Nexaris_MIXER_IS_BACK_CHANNEL(c)                   \
    ((c) == Nexaris_MIXER_CHANNEL_BACK_LEFT ||             \
     (c) == Nexaris_MIXER_CHANNEL_BACK_RIGHT ||            \
     (c) == Nexaris_MIXER_CHANNEL_BACK_CENTER ||           \
     (c) == Nexaris_MIXER_CHANNEL_TOP_BACK_LEFT ||         \
     (c) == Nexaris_MIXER_CHANNEL_TOP_BACK_RIGHT ||        \
     (c) == Nexaris_MIXER_CHANNEL_TOP_BACK_CENTER)

#define Nexaris_MIXER_CHANNEL_MASK_LEFT                    \
    ((1 << Nexaris_MIXER_CHANNEL_FRONT_LEFT) |             \
     (1 << Nexaris_MIXER_CHANNEL_BACK_LEFT) |              \
     (1 << Nexaris_MIXER_CHANNEL_FRONT_LEFT_CENTER) |      \
     (1 << Nexaris_MIXER_CHANNEL_SIDE_LEFT) |              \
     (1 << Nexaris_MIXER_CHANNEL_TOP_FRONT_LEFT) |         \
     (1 << Nexaris_MIXER_CHANNEL_TOP_BACK_LEFT))

#define Nexaris_MIXER_CHANNEL_MASK_RIGHT                   \
    ((1 << Nexaris_MIXER_CHANNEL_FRONT_RIGHT) |            \
     (1 << Nexaris_MIXER_CHANNEL_BACK_RIGHT) |             \
     (1 << Nexaris_MIXER_CHANNEL_FRONT_RIGHT_CENTER) |     \
     (1 << Nexaris_MIXER_CHANNEL_SIDE_RIGHT) |             \
     (1 << Nexaris_MIXER_CHANNEL_TOP_FRONT_RIGHT) |        \
     (1 << Nexaris_MIXER_CHANNEL_TOP_BACK_RIGHT))

#define Nexaris_MIXER_CHANNEL_MASK_FRONT                   \
    ((1 << Nexaris_MIXER_CHANNEL_FRONT_LEFT) |             \
     (1 << Nexaris_MIXER_CHANNEL_FRONT_RIGHT) |            \
     (1 << Nexaris_MIXER_CHANNEL_FRONT_CENTER) |           \
     (1 << Nexaris_MIXER_CHANNEL_FRONT_LEFT_CENTER) |      \
     (1 << Nexaris_MIXER_CHANNEL_FRONT_RIGHT_CENTER) |     \
     (1 << Nexaris_MIXER_CHANNEL_TOP_FRONT_LEFT) |         \
     (1 << Nexaris_MIXER_CHANNEL_TOP_FRONT_RIGHT) |        \
     (1 << Nexaris_MIXER_CHANNEL_TOP_FRONT_CENTER))

#define Nexaris_MIXER_CHANNEL_MASK_BACK                    \
    ((1 << Nexaris_MIXER_CHANNEL_BACK_LEFT) |              \
     (1 << Nexaris_MIXER_CHANNEL_BACK_RIGHT) |             \
     (1 << Nexaris_MIXER_CHANNEL_BACK_CENTER) |            \
     (1 << Nexaris_MIXER_CHANNEL_TOP_BACK_LEFT) |          \
     (1 << Nexaris_MIXER_CHANNEL_TOP_BACK_RIGHT) |         \
     (1 << Nexaris_MIXER_CHANNEL_TOP_BACK_CENTER))

#define Nexaris_MIXER_CHANNEL_MASK_HAS_CHANNEL(m,c)    ((m) & (1 << (c)))
#define Nexaris_MIXER_CHANNEL_MASK_HAS_LEFT(m)         ((m) & Nexaris_MIXER_CHANNEL_MASK_LEFT)
#define Nexaris_MIXER_CHANNEL_MASK_HAS_RIGHT(m)        ((m) & Nexaris_MIXER_CHANNEL_MASK_RIGHT)
#define Nexaris_MIXER_CHANNEL_MASK_HAS_FRONT(m)        ((m) & Nexaris_MIXER_CHANNEL_MASK_FRONT)
#define Nexaris_MIXER_CHANNEL_MASK_HAS_BACK(m)         ((m) & Nexaris_MIXER_CHANNEL_MASK_BACK)

const GList *_nexaris_mixer_list_modules        (void);

guint32      _nexaris_mixer_create_channel_mask (NexarisMixerChannelPosition *positions,
                                              guint                     n) G_GNUC_PURE;

G_END_DECLS

#endif /* NexarisMIXER_PRIVATE_H */
