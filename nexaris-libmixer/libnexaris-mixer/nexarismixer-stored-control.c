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

#include <glib.h>
#include <glib-object.h>

#include "nexarismixer-enums.h"
#include "nexarismixer-enum-types.h"
#include "nexarismixer-stream-control.h"
#include "nexarismixer-stored-control.h"

struct _NexarisMixerStoredControlPrivate
{
    NexarisMixerDirection direction;
};

enum {
    PROP_0,
    PROP_DIRECTION,
    N_PROPERTIES
};

static GParamSpec *properties[N_PROPERTIES] = { NULL, };

static void nexaris_mixer_stored_control_get_property (GObject                     *object,
                                                    guint                        param_id,
                                                    GValue                      *value,
                                                    GParamSpec                  *pspec);
static void nexaris_mixer_stored_control_set_property (GObject                     *object,
                                                    guint                        param_id,
                                                    const GValue                *value,
                                                    GParamSpec                  *pspec);

G_DEFINE_ABSTRACT_TYPE_WITH_PRIVATE (NexarisMixerStoredControl, nexaris_mixer_stored_control, Nexaris_MIXER_TYPE_STREAM_CONTROL)

static void
nexaris_mixer_stored_control_class_init (NexarisMixerStoredControlClass *klass)
{
    GObjectClass *object_class;

    object_class = G_OBJECT_CLASS (klass);
    object_class->get_property = nexaris_mixer_stored_control_get_property;
    object_class->set_property = nexaris_mixer_stored_control_set_property;

    properties[PROP_DIRECTION] =
        g_param_spec_enum ("direction",
                           "Direction",
                           "Direction of the stored control",
                           Nexaris_MIXER_TYPE_DIRECTION,
                           Nexaris_MIXER_DIRECTION_UNKNOWN,
                           G_PARAM_READWRITE |
                           G_PARAM_CONSTRUCT_ONLY |
                           G_PARAM_STATIC_STRINGS);

    g_object_class_install_properties (object_class, N_PROPERTIES, properties);
}

static void
nexaris_mixer_stored_control_get_property (GObject    *object,
                                        guint       param_id,
                                        GValue     *value,
                                        GParamSpec *pspec)
{
    NexarisMixerStoredControl *control;

    control = Nexaris_MIXER_STORED_CONTROL (object);

    switch (param_id) {
    case PROP_DIRECTION:
        g_value_set_enum (value, control->priv->direction);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, param_id, pspec);
        break;
    }
}

static void
nexaris_mixer_stored_control_set_property (GObject      *object,
                                        guint         param_id,
                                        const GValue *value,
                                        GParamSpec   *pspec)
{
    NexarisMixerStoredControl *control;

    control = Nexaris_MIXER_STORED_CONTROL (object);

    switch (param_id) {
    case PROP_DIRECTION:
        control->priv->direction = g_value_get_enum (value);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, param_id, pspec);
        break;
    }
}

static void
nexaris_mixer_stored_control_init (NexarisMixerStoredControl *control)
{
    control->priv = nexaris_mixer_stored_control_get_instance_private (control);
}

/**
 * nexaris_mixer_stored_control_get_direction:
 * @control: a #NexarisMixerStoredControl
 */
NexarisMixerDirection
nexaris_mixer_stored_control_get_direction (NexarisMixerStoredControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STORED_CONTROL (control), Nexaris_MIXER_DIRECTION_UNKNOWN);

    return control->priv->direction;
}
