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

#ifndef NexarisMIXER_STREAM_TOGGLE_H
#define NexarisMIXER_STREAM_TOGGLE_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-stream-switch.h>
#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_STREAM_TOGGLE           \
        (nexaris_mixer_stream_toggle_get_type ())
#define Nexaris_MIXER_STREAM_TOGGLE(o)             \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_STREAM_TOGGLE, NexarisMixerStreamToggle))
#define Nexaris_MIXER_IS_STREAM_TOGGLE(o)          \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_STREAM_TOGGLE))
#define Nexaris_MIXER_STREAM_TOGGLE_CLASS(k)       \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_STREAM_TOGGLE, NexarisMixerStreamToggleClass))
#define Nexaris_MIXER_IS_STREAM_TOGGLE_CLASS(k)    \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_STREAM_TOGGLE))
#define Nexaris_MIXER_STREAM_TOGGLE_GET_CLASS(o)   \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_STREAM_TOGGLE, NexarisMixerStreamToggleClass))

typedef struct _NexarisMixerStreamToggleClass    NexarisMixerStreamToggleClass;
typedef struct _NexarisMixerStreamTogglePrivate  NexarisMixerStreamTogglePrivate;

/**
 * NexarisMixerStreamToggle:
 *
 * The #NexarisMixerStreamToggle structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerStreamToggle
{
    NexarisMixerStreamSwitch object;

    /*< private >*/
    NexarisMixerStreamTogglePrivate *priv;
};

/**
 * NexarisMixerStreamToggleClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerStreamToggle.
 */
struct _NexarisMixerStreamToggleClass
{
    NexarisMixerStreamSwitchClass parent_class;
};

GType                  nexaris_mixer_stream_toggle_get_type         (void) G_GNUC_CONST;

gboolean               nexaris_mixer_stream_toggle_get_state        (NexarisMixerStreamToggle *toggle);
gboolean               nexaris_mixer_stream_toggle_set_state        (NexarisMixerStreamToggle *toggle,
                                                                  gboolean               state);

NexarisMixerSwitchOption *nexaris_mixer_stream_toggle_get_state_option (NexarisMixerStreamToggle *toggle,
                                                                  gboolean               state);

G_END_DECLS

#endif /* NexarisMIXER_STREAM_TOGGLE_H */
