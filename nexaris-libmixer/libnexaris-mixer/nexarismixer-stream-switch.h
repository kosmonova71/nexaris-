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

#ifndef NexarisMIXER_STREAM_SWITCH_H
#define NexarisMIXER_STREAM_SWITCH_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-switch.h>
#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_STREAM_SWITCH           \
        (nexaris_mixer_stream_switch_get_type ())
#define Nexaris_MIXER_STREAM_SWITCH(o)             \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_STREAM_SWITCH, NexarisMixerStreamSwitch))
#define Nexaris_MIXER_IS_STREAM_SWITCH(o)          \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_STREAM_SWITCH))
#define Nexaris_MIXER_STREAM_SWITCH_CLASS(k)      \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_STREAM_SWITCH, NexarisMixerStreamSwitchClass))
#define Nexaris_MIXER_IS_STREAM_SWITCH_CLASS(k)   \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_STREAM_SWITCH))
#define Nexaris_MIXER_STREAM_SWITCH_GET_CLASS(o)  \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_STREAM_SWITCH, NexarisMixerStreamSwitchClass))

typedef struct _NexarisMixerStreamSwitchClass    NexarisMixerStreamSwitchClass;
typedef struct _NexarisMixerStreamSwitchPrivate  NexarisMixerStreamSwitchPrivate;

/**
 * NexarisMixerStreamSwitch:
 *
 * The #NexarisMixerStreamSwitch structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerStreamSwitch
{
    NexarisMixerSwitch object;

    /*< private >*/
    NexarisMixerStreamSwitchPrivate *priv;
};

/**
 * NexarisMixerStreamSwitchClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerStreamSwitch.
 */
struct _NexarisMixerStreamSwitchClass
{
    NexarisMixerSwitchClass parent_class;
};

GType                      nexaris_mixer_stream_switch_get_type   (void) G_GNUC_CONST;

NexarisMixerStreamSwitchFlags nexaris_mixer_stream_switch_get_flags  (NexarisMixerStreamSwitch *swtch);
NexarisMixerStreamSwitchRole  nexaris_mixer_stream_switch_get_role   (NexarisMixerStreamSwitch *swtch);
NexarisMixerStream *          nexaris_mixer_stream_switch_get_stream (NexarisMixerStreamSwitch *swtch);

G_END_DECLS

#endif /* NexarisMIXER_STREAM_SWITCH_H */
