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

#ifndef NexarisMIXER_SWITCH_OPTION_H
#define NexarisMIXER_SWITCH_OPTION_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_SWITCH_OPTION           \
        (nexaris_mixer_switch_option_get_type ())
#define Nexaris_MIXER_SWITCH_OPTION(o)             \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_SWITCH_OPTION, NexarisMixerSwitchOption))
#define Nexaris_MIXER_IS_SWITCH_OPTION(o)          \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_SWITCH_OPTION))
#define Nexaris_MIXER_SWITCH_OPTION_CLASS(k)       \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_SWITCH_OPTION, NexarisMixerSwitchOptionClass))
#define Nexaris_MIXER_IS_SWITCH_OPTION_CLASS(k)    \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_SWITCH_OPTION))
#define Nexaris_MIXER_SWITCH_OPTION_GET_CLASS(o)   \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_SWITCH_OPTION, NexarisMixerSwitchOptionClass))

typedef struct _NexarisMixerSwitchOptionClass    NexarisMixerSwitchOptionClass;
typedef struct _NexarisMixerSwitchOptionPrivate  NexarisMixerSwitchOptionPrivate;

/**
 * NexarisMixerSwitchOption:
 *
 * The #NexarisMixerSwitchOption structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerSwitchOption
{
    GObject parent;

    /*< private >*/
    NexarisMixerSwitchOptionPrivate *priv;
};

/**
 * NexarisMixerSwitchOptionClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerSwitchOption.
 */
struct _NexarisMixerSwitchOptionClass
{
    GObjectClass parent_class;
};

GType        nexaris_mixer_switch_option_get_type  (void) G_GNUC_CONST;

const gchar *nexaris_mixer_switch_option_get_name  (NexarisMixerSwitchOption *option);
const gchar *nexaris_mixer_switch_option_get_label (NexarisMixerSwitchOption *option);
const gchar *nexaris_mixer_switch_option_get_icon  (NexarisMixerSwitchOption *option);

G_END_DECLS

#endif /* NexarisMIXER_SWITCH_OPTION_H */
