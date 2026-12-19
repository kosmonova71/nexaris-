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

#ifndef NexarisMIXER_SWITCH_H
#define NexarisMIXER_SWITCH_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-enums.h>
#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_SWITCH                  \
        (nexaris_mixer_switch_get_type ())
#define Nexaris_MIXER_SWITCH(o)                    \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_SWITCH, NexarisMixerSwitch))
#define Nexaris_MIXER_IS_SWITCH(o)                 \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_SWITCH))
#define Nexaris_MIXER_SWITCH_CLASS(k)              \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_SWITCH, NexarisMixerSwitchClass))
#define Nexaris_MIXER_IS_SWITCH_CLASS(k)           \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_SWITCH))
#define Nexaris_MIXER_SWITCH_GET_CLASS(o)          \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_SWITCH, NexarisMixerSwitchClass))

typedef struct _NexarisMixerSwitchClass    NexarisMixerSwitchClass;
typedef struct _NexarisMixerSwitchPrivate  NexarisMixerSwitchPrivate;

/**
 * NexarisMixerSwitch:
 *
 * The #NexarisMixerSwitch structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerSwitch
{
    GObject object;

    /*< private >*/
    NexarisMixerSwitchPrivate *priv;
};

/**
 * NexarisMixerSwitchClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerSwitch.
 */
struct _NexarisMixerSwitchClass
{
    GObjectClass parent_class;

    /*< private >*/
    NexarisMixerSwitchOption *(*get_option)        (NexarisMixerSwitch       *swtch,
                                                 const gchar           *name);

    const GList           *(*list_options)      (NexarisMixerSwitch       *swtch);

    gboolean               (*set_active_option) (NexarisMixerSwitch       *swtch,
                                                 NexarisMixerSwitchOption *option);
};

GType                  nexaris_mixer_switch_get_type          (void) G_GNUC_CONST;

const gchar *          nexaris_mixer_switch_get_name          (NexarisMixerSwitch       *swtch);
const gchar *          nexaris_mixer_switch_get_label         (NexarisMixerSwitch       *swtch);

NexarisMixerSwitchOption *nexaris_mixer_switch_get_option        (NexarisMixerSwitch       *swtch,
                                                            const gchar           *name);

const GList *          nexaris_mixer_switch_list_options      (NexarisMixerSwitch       *swtch);

NexarisMixerSwitchOption *nexaris_mixer_switch_get_active_option (NexarisMixerSwitch       *swtch);
gboolean               nexaris_mixer_switch_set_active_option (NexarisMixerSwitch       *swtch,
                                                            NexarisMixerSwitchOption *option);

G_END_DECLS

#endif /* NexarisMIXER_SWITCH_H */
