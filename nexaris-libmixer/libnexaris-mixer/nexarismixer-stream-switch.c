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
#include "nexarismixer-stream.h"
#include "nexarismixer-switch.h"
#include "nexarismixer-stream-switch.h"

/**
 * SECTION:nexarismixer-stream-switch
 * @include: libnexaris-mixer/nexarismixer.h
 */

struct _NexarisMixerStreamSwitchPrivate
{
    NexarisMixerStream           *stream;
    NexarisMixerStreamSwitchFlags flags;
    NexarisMixerStreamSwitchRole  role;
};

enum {
    PROP_0,
    PROP_FLAGS,
    PROP_ROLE,
    PROP_STREAM,
    N_PROPERTIES
};

static GParamSpec *properties[N_PROPERTIES] = { NULL, };

static void nexaris_mixer_stream_switch_get_property (GObject                    *object,
                                                   guint                       param_id,
                                                   GValue                     *value,
                                                   GParamSpec                 *pspec);
static void nexaris_mixer_stream_switch_set_property (GObject                    *object,
                                                   guint                       param_id,
                                                   const GValue               *value,
                                                   GParamSpec                 *pspec);

static void nexaris_mixer_stream_switch_dispose      (GObject                    *object);

G_DEFINE_ABSTRACT_TYPE_WITH_PRIVATE (NexarisMixerStreamSwitch, nexaris_mixer_stream_switch, Nexaris_MIXER_TYPE_SWITCH)

static void
nexaris_mixer_stream_switch_class_init (NexarisMixerStreamSwitchClass *klass)
{
    GObjectClass *object_class;

    object_class = G_OBJECT_CLASS (klass);
    object_class->dispose      = nexaris_mixer_stream_switch_dispose;
    object_class->get_property = nexaris_mixer_stream_switch_get_property;
    object_class->set_property = nexaris_mixer_stream_switch_set_property;

    properties[PROP_FLAGS] =
        g_param_spec_flags ("flags",
                            "Flags",
                            "Flags of the switch",
                            Nexaris_MIXER_TYPE_STREAM_SWITCH_FLAGS,
                            Nexaris_MIXER_STREAM_SWITCH_NO_FLAGS,
                            G_PARAM_READWRITE |
                            G_PARAM_CONSTRUCT_ONLY |
                            G_PARAM_STATIC_STRINGS);

    properties[PROP_ROLE] =
        g_param_spec_enum ("role",
                           "Role",
                           "Role of the switch",
                           Nexaris_MIXER_TYPE_STREAM_SWITCH_ROLE,
                           Nexaris_MIXER_STREAM_SWITCH_ROLE_UNKNOWN,
                           G_PARAM_READWRITE |
                           G_PARAM_CONSTRUCT_ONLY |
                           G_PARAM_STATIC_STRINGS);

    properties[PROP_STREAM] =
        g_param_spec_object ("stream",
                             "Stream",
                             "Stream owning the switch",
                             Nexaris_MIXER_TYPE_STREAM,
                             G_PARAM_READWRITE |
                             G_PARAM_CONSTRUCT_ONLY |
                             G_PARAM_STATIC_STRINGS);

    g_object_class_install_properties (object_class, N_PROPERTIES, properties);
}

static void
nexaris_mixer_stream_switch_get_property (GObject    *object,
                                       guint       param_id,
                                       GValue     *value,
                                       GParamSpec *pspec)
{
    NexarisMixerStreamSwitch *swtch;

    swtch = Nexaris_MIXER_STREAM_SWITCH (object);

    switch (param_id) {
    case PROP_FLAGS:
        g_value_set_flags (value, swtch->priv->flags);
        break;
    case PROP_ROLE:
        g_value_set_enum (value, swtch->priv->role);
        break;
    case PROP_STREAM:
        g_value_set_object (value, swtch->priv->stream);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, param_id, pspec);
        break;
    }
}

static void
nexaris_mixer_stream_switch_set_property (GObject      *object,
                                       guint         param_id,
                                       const GValue *value,
                                       GParamSpec   *pspec)
{
    NexarisMixerStreamSwitch *swtch;

    swtch = Nexaris_MIXER_STREAM_SWITCH (object);

    switch (param_id) {
    case PROP_FLAGS:
        swtch->priv->flags = g_value_get_flags (value);
        break;
    case PROP_ROLE:
        swtch->priv->role = g_value_get_enum (value);
        break;
    case PROP_STREAM:
        /* Construct-only object */
        swtch->priv->stream = g_value_get_object (value);

        if (swtch->priv->stream != NULL)
            g_object_add_weak_pointer (G_OBJECT (swtch->priv->stream),
                                       (gpointer *) &swtch->priv->stream);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, param_id, pspec);
        break;
    }
}

static void
nexaris_mixer_stream_switch_init (NexarisMixerStreamSwitch *swtch)
{
    swtch->priv = nexaris_mixer_stream_switch_get_instance_private (swtch);
}

static void
nexaris_mixer_stream_switch_dispose (GObject *object)
{
    NexarisMixerStreamSwitch *swtch;

    swtch = Nexaris_MIXER_STREAM_SWITCH (object);

    if (swtch->priv->stream != NULL)
        g_object_remove_weak_pointer(G_OBJECT (swtch->priv->stream),
                                     (gpointer *) &swtch->priv->stream);

    G_OBJECT_CLASS (nexaris_mixer_stream_switch_parent_class)->dispose (object);
}

/**
 * nexaris_mixer_stream_switch_get_flags:
 * @swtch: a #NexarisMixerStreamSwitch
 *
 * Gets the flags of the switch. See #NexarisMixerStreamSwitchFlags for information
 * about the meaning of the individual flags.
 *
 * Returns: the flags of the switch.
 */
NexarisMixerStreamSwitchFlags
nexaris_mixer_stream_switch_get_flags (NexarisMixerStreamSwitch *swtch)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_SWITCH (swtch), Nexaris_MIXER_STREAM_SWITCH_NO_FLAGS);

    return swtch->priv->flags;
}

/**
 * nexaris_mixer_stream_switch_get_role:
 * @swtch: a #NexarisMixerStreamSwitch
 *
 * Gets the role of the switch. The role identifies the purpose of the switch.
 *
 * Returns: the switch role.
 */
NexarisMixerStreamSwitchRole
nexaris_mixer_stream_switch_get_role (NexarisMixerStreamSwitch *swtch)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_SWITCH (swtch), Nexaris_MIXER_STREAM_SWITCH_ROLE_UNKNOWN);

    return swtch->priv->role;
}

/**
 * nexaris_mixer_stream_switch_get_stream:
 * @swtch: a #NexarisMixerStreamSwitch
 */
NexarisMixerStream *
nexaris_mixer_stream_switch_get_stream (NexarisMixerStreamSwitch *swtch)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_SWITCH (swtch), NULL);

    return swtch->priv->stream;
}
