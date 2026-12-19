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
#include "nexarismixer-stream-control.h"
#include "nexarismixer-stream-control-private.h"

/**
 * SECTION:nexarismixer-stream-control
 * @include: libnexaris-mixer/nexarismixer.h
 */

struct _NexarisMixerStreamControlPrivate
{
    gchar                          *name;
    gchar                          *label;
    gboolean                        mute;
    gfloat                          balance;
    gfloat                          fade;
    NexarisMixerStream                *stream;
    NexarisMixerStreamControlFlags     flags;
    NexarisMixerStreamControlRole      role;
    NexarisMixerStreamControlMediaRole media_role;
};

enum {
    PROP_0,
    PROP_NAME,
    PROP_LABEL,
    PROP_FLAGS,
    PROP_ROLE,
    PROP_MEDIA_ROLE,
    PROP_STREAM,
    PROP_MUTE,
    PROP_VOLUME,
    PROP_BALANCE,
    PROP_FADE,
    N_PROPERTIES
};

static GParamSpec *properties[N_PROPERTIES] = { NULL, };

enum {
    MONITOR_VALUE,
    N_SIGNALS
};

static guint signals[N_SIGNALS] = { 0, };

static void nexaris_mixer_stream_control_get_property (GObject                     *object,
                                                    guint                        param_id,
                                                    GValue                      *value,
                                                    GParamSpec                  *pspec);
static void nexaris_mixer_stream_control_set_property (GObject                     *object,
                                                    guint                        param_id,
                                                    const GValue                *value,
                                                    GParamSpec                  *pspec);

static void nexaris_mixer_stream_control_dispose      (GObject                     *object);
static void nexaris_mixer_stream_control_finalize     (GObject                     *object);

G_DEFINE_ABSTRACT_TYPE_WITH_PRIVATE (NexarisMixerStreamControl, nexaris_mixer_stream_control, G_TYPE_OBJECT)

static void
nexaris_mixer_stream_control_class_init (NexarisMixerStreamControlClass *klass)
{
    GObjectClass *object_class;

    object_class = G_OBJECT_CLASS (klass);
    object_class->dispose      = nexaris_mixer_stream_control_dispose;
    object_class->finalize     = nexaris_mixer_stream_control_finalize;
    object_class->get_property = nexaris_mixer_stream_control_get_property;
    object_class->set_property = nexaris_mixer_stream_control_set_property;

    properties[PROP_NAME] =
        g_param_spec_string ("name",
                             "Name",
                             "Name of the stream control",
                             NULL,
                             G_PARAM_READWRITE |
                             G_PARAM_CONSTRUCT_ONLY |
                             G_PARAM_STATIC_STRINGS);

    properties[PROP_LABEL] =
        g_param_spec_string ("label",
                             "Label",
                             "Label of the stream control",
                             NULL,
                             G_PARAM_READWRITE |
                             G_PARAM_CONSTRUCT_ONLY |
                             G_PARAM_STATIC_STRINGS);

    properties[PROP_FLAGS] =
        g_param_spec_flags ("flags",
                            "Flags",
                            "Capability flags of the stream control",
                            Nexaris_MIXER_TYPE_STREAM_CONTROL_FLAGS,
                            Nexaris_MIXER_STREAM_CONTROL_NO_FLAGS,
                            G_PARAM_READWRITE |
                            G_PARAM_CONSTRUCT_ONLY |
                            G_PARAM_STATIC_STRINGS);

    properties[PROP_ROLE] =
        g_param_spec_enum ("role",
                           "Role",
                           "Role of the stream control",
                           Nexaris_MIXER_TYPE_STREAM_CONTROL_ROLE,
                           Nexaris_MIXER_STREAM_CONTROL_ROLE_UNKNOWN,
                           G_PARAM_READWRITE |
                           G_PARAM_CONSTRUCT_ONLY |
                           G_PARAM_STATIC_STRINGS);

    properties[PROP_MEDIA_ROLE] =
        g_param_spec_enum ("media-role",
                           "Media role",
                           "Media role of the stream control",
                           Nexaris_MIXER_TYPE_STREAM_CONTROL_MEDIA_ROLE,
                           Nexaris_MIXER_STREAM_CONTROL_MEDIA_ROLE_UNKNOWN,
                           G_PARAM_READWRITE |
                           G_PARAM_CONSTRUCT_ONLY |
                           G_PARAM_STATIC_STRINGS);

    properties[PROP_STREAM] =
        g_param_spec_object ("stream",
                             "Stream",
                             "Stream which owns the control",
                             Nexaris_MIXER_TYPE_STREAM,
                             G_PARAM_READWRITE |
                             G_PARAM_CONSTRUCT_ONLY |
                             G_PARAM_STATIC_STRINGS);

    properties[PROP_MUTE] =
        g_param_spec_boolean ("mute",
                              "Mute",
                              "Mute state of the stream control",
                              FALSE,
                              G_PARAM_READABLE |
                              G_PARAM_STATIC_STRINGS);

    properties[PROP_VOLUME] =
        g_param_spec_uint ("volume",
                           "Volume",
                           "Volume of the stream control",
                           0,
                           G_MAXUINT,
                           0,
                           G_PARAM_READABLE |
                           G_PARAM_STATIC_STRINGS);

    properties[PROP_BALANCE] =
        g_param_spec_float ("balance",
                            "Balance",
                            "Balance value of the stream control",
                            -1.0f,
                            1.0f,
                            0.0f,
                            G_PARAM_READABLE |
                            G_PARAM_STATIC_STRINGS);

    properties[PROP_FADE] =
        g_param_spec_float ("fade",
                            "Fade",
                            "Fade value of the stream control",
                            -1.0f,
                            1.0f,
                            0.0f,
                            G_PARAM_READABLE |
                            G_PARAM_STATIC_STRINGS);

    g_object_class_install_properties (object_class, N_PROPERTIES, properties);

    signals[MONITOR_VALUE] =
        g_signal_new ("monitor-value",
                      G_TYPE_FROM_CLASS (klass),
                      G_SIGNAL_RUN_FIRST,
                      G_STRUCT_OFFSET (NexarisMixerStreamControlClass, monitor_value),
                      NULL,
                      NULL,
                      g_cclosure_marshal_VOID__DOUBLE,
                      G_TYPE_NONE,
                      1,
                      G_TYPE_DOUBLE);
}

static void
nexaris_mixer_stream_control_get_property (GObject    *object,
                                        guint       param_id,
                                        GValue     *value,
                                        GParamSpec *pspec)
{
    NexarisMixerStreamControl *control;

    control = Nexaris_MIXER_STREAM_CONTROL (object);

    switch (param_id) {
    case PROP_NAME:
        g_value_set_string (value, control->priv->name);
        break;
    case PROP_LABEL:
        g_value_set_string (value, control->priv->label);
        break;
    case PROP_FLAGS:
        g_value_set_flags (value, control->priv->flags);
        break;
    case PROP_ROLE:
        g_value_set_enum (value, control->priv->role);
        break;
    case PROP_MEDIA_ROLE:
        g_value_set_enum (value, control->priv->media_role);
        break;
    case PROP_STREAM:
        g_value_set_object (value, control->priv->stream);
        break;

    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, param_id, pspec);
        break;
    }
}

static void
nexaris_mixer_stream_control_set_property (GObject      *object,
                                        guint         param_id,
                                        const GValue *value,
                                        GParamSpec   *pspec)
{
    NexarisMixerStreamControl *control;

    control = Nexaris_MIXER_STREAM_CONTROL (object);

    switch (param_id) {
    case PROP_NAME:
        /* Construct-only string */
        control->priv->name = g_value_dup_string (value);
        break;
    case PROP_LABEL:
        /* Construct-only string */
        control->priv->label = g_value_dup_string (value);
        break;
    case PROP_FLAGS:
        control->priv->flags = g_value_get_flags (value);
        break;
    case PROP_ROLE:
        control->priv->role = g_value_get_enum (value);
        break;
    case PROP_MEDIA_ROLE:
        control->priv->media_role = g_value_get_enum (value);
        break;
    case PROP_STREAM:
        /* Construct-only object */
        control->priv->stream = g_value_get_object (value);

        if (control->priv->stream != NULL)
            g_object_add_weak_pointer (G_OBJECT (control->priv->stream),
                                       (gpointer *) &control->priv->stream);
        break;

    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, param_id, pspec);
        break;
    }
}

static void
nexaris_mixer_stream_control_init (NexarisMixerStreamControl *control)
{
    control->priv = nexaris_mixer_stream_control_get_instance_private (control);
}

static void
nexaris_mixer_stream_control_dispose (GObject *object)
{
    NexarisMixerStreamControl *control;

    control = Nexaris_MIXER_STREAM_CONTROL (object);
    if (control->priv->stream != NULL)
        g_object_remove_weak_pointer(G_OBJECT (control->priv->stream),
                                     (gpointer *) &control->priv->stream);

    G_OBJECT_CLASS (nexaris_mixer_stream_control_parent_class)->dispose (object);
}

static void
nexaris_mixer_stream_control_finalize (GObject *object)
{
    NexarisMixerStreamControl *control;

    control = Nexaris_MIXER_STREAM_CONTROL (object);

    g_free (control->priv->name);
    g_free (control->priv->label);

    G_OBJECT_CLASS (nexaris_mixer_stream_control_parent_class)->finalize (object);
}

/**
 * nexaris_mixer_stream_control_get_name:
 * @control: a #NexarisMixerStreamControl
 */
const gchar *
nexaris_mixer_stream_control_get_name (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), NULL);

    return control->priv->name;
}

/**
 * nexaris_mixer_stream_control_get_label:
 * @control: a #NexarisMixerStreamControl
 */
const gchar *
nexaris_mixer_stream_control_get_label (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), NULL);

    return control->priv->label;
}

/**
 * nexaris_mixer_stream_control_get_flags:
 * @control: a #NexarisMixerStreamControl
 */
NexarisMixerStreamControlFlags
nexaris_mixer_stream_control_get_flags (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), Nexaris_MIXER_STREAM_CONTROL_NO_FLAGS);

    return control->priv->flags;
}

/**
 * nexaris_mixer_stream_control_get_role:
 * @control: a #NexarisMixerStreamControl
 */
NexarisMixerStreamControlRole
nexaris_mixer_stream_control_get_role (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), Nexaris_MIXER_STREAM_CONTROL_ROLE_UNKNOWN);

    return control->priv->role;
}

/**
 * nexaris_mixer_stream_control_get_media_role:
 * @control: a #NexarisMixerStreamControl
 */
NexarisMixerStreamControlMediaRole
nexaris_mixer_stream_control_get_media_role (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), Nexaris_MIXER_STREAM_CONTROL_MEDIA_ROLE_UNKNOWN);

    return control->priv->media_role;
}

/**
 * nexaris_mixer_stream_control_get_app_info:
 * @control: a #NexarisMixerStreamControl
 */
NexarisMixerAppInfo *
nexaris_mixer_stream_control_get_app_info (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), NULL);

    if (control->priv->role == Nexaris_MIXER_STREAM_CONTROL_ROLE_APPLICATION) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required for application role controls */
        return klass->get_app_info (control);
    }
    return NULL;
}

/**
 * nexaris_mixer_stream_control_get_stream:
 * @control: a #NexarisMixerStreamControl
 */
NexarisMixerStream *
nexaris_mixer_stream_control_get_stream (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), NULL);

    return control->priv->stream;
}

/**
 * nexaris_mixer_stream_control_set_stream:
 * @control: a #NexarisMixerStreamControl
 * @stream: a #NexarisMixerStream
 */
gboolean
nexaris_mixer_stream_control_set_stream (NexarisMixerStreamControl *control,
                                      NexarisMixerStream        *stream)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);
    g_return_val_if_fail (stream == NULL || Nexaris_MIXER_IS_STREAM (stream), FALSE);

    if ((control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_MOVABLE) == 0)
        return FALSE;

    if (control->priv->stream != stream) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flag is available */
        if (klass->set_stream (control, stream) == FALSE)
            return FALSE;

        _nexaris_mixer_stream_control_set_stream (control, stream);
    }
    return TRUE;
}

/**
 * nexaris_mixer_stream_control_get_mute:
 * @control: a #NexarisMixerStreamControl
 */
gboolean
nexaris_mixer_stream_control_get_mute (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    return control->priv->mute;
}

/**
 * nexaris_mixer_stream_control_set_mute:
 * @control: a #NexarisMixerStreamControl
 * @mute: the mute toggle state to set
 */
gboolean
nexaris_mixer_stream_control_set_mute (NexarisMixerStreamControl *control, gboolean mute)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    if ((control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_MUTE_WRITABLE) == 0)
        return FALSE;

    if (control->priv->mute != mute) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flag is available */
        if (klass->set_mute (control, mute) == FALSE)
            return FALSE;

        _nexaris_mixer_stream_control_set_mute (control, mute);
    }
    return TRUE;
}

/**
 * nexaris_mixer_stream_control_get_num_channels:
 * @control: a #NexarisMixerStreamControl
 */
guint
nexaris_mixer_stream_control_get_num_channels (NexarisMixerStreamControl *control)
{
    NexarisMixerStreamControlClass *klass;

    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0);

    klass = Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

    if (klass->get_num_channels != NULL)
        return klass->get_num_channels (control);

    return 0;
}

/**
 * nexaris_mixer_stream_control_get_volume:
 * @control: a #NexarisMixerStreamControl
 */
guint
nexaris_mixer_stream_control_get_volume (NexarisMixerStreamControl *control)
{
    NexarisMixerStreamControlClass *klass;

    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0);

    klass = Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_VOLUME_READABLE) {
        /* Implementation required when the flag is available */
        return klass->get_volume (control);
    }
    return klass->get_min_volume (control);
}

/**
 * nexaris_mixer_stream_control_set_volume:
 * @control: a #NexarisMixerStreamControl
 * @volume: the volume to set
 */
gboolean
nexaris_mixer_stream_control_set_volume (NexarisMixerStreamControl *control, guint volume)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_VOLUME_WRITABLE) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flag is available */
        return klass->set_volume (control, volume);
    }
    return FALSE;
}

/**
 * nexaris_mixer_stream_control_get_decibel:
 * @control: a #NexarisMixerStreamControl
 */
gdouble
nexaris_mixer_stream_control_get_decibel (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), -Nexaris_MIXER_INFINITY);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_HAS_DECIBEL &&
        control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_VOLUME_READABLE) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flags are available */
        return klass->get_decibel (control);
    }
    return -Nexaris_MIXER_INFINITY;
}

/**
 * nexaris_mixer_stream_control_set_decibel:
 * @control: a #NexarisMixerStreamControl
 * @decibel: the volume to set in decibels
 */
gboolean
nexaris_mixer_stream_control_set_decibel (NexarisMixerStreamControl *control, gdouble decibel)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_HAS_DECIBEL &&
        control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_VOLUME_WRITABLE) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flags are available */
        return klass->set_decibel (control, decibel);
    }
    return FALSE;
}

/**
 * nexaris_mixer_stream_control_has_channel_position:
 * @control: a #NexarisMixerStreamControl
 * @position: to channel position to check
 */
gboolean
nexaris_mixer_stream_control_has_channel_position (NexarisMixerStreamControl  *control,
                                                NexarisMixerChannelPosition position)
{
    NexarisMixerStreamControlClass *klass;

    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    klass = Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

    if (klass->has_channel_position != NULL)
        return klass->has_channel_position (control, position);

    return FALSE;
}

/**
 * nexaris_mixer_stream_control_get_channel_position:
 * @control: a #NexarisMixerStreamControl
 * @channel: a channel index
 */
NexarisMixerChannelPosition
nexaris_mixer_stream_control_get_channel_position (NexarisMixerStreamControl *control, guint channel)
{
    NexarisMixerStreamControlClass *klass;

    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), Nexaris_MIXER_CHANNEL_UNKNOWN);

    klass = Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

    if (klass->get_channel_position != NULL)
        return klass->get_channel_position (control, channel);

    return Nexaris_MIXER_CHANNEL_UNKNOWN;
}

/**
 * nexaris_mixer_stream_control_get_channel_volume:
 * @control: a #NexarisMixerStreamControl
 * @channel: a channel index
 */
guint
nexaris_mixer_stream_control_get_channel_volume (NexarisMixerStreamControl *control, guint channel)
{
    NexarisMixerStreamControlClass *klass;

    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0);

    klass = Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_VOLUME_READABLE) {
        /* Implementation required when the flag is available */
        return klass->get_channel_volume (control, channel);
    }
    return klass->get_min_volume (control);
}

/**
 * nexaris_mixer_stream_control_set_channel_volume:
 * @control: a #NexarisMixerStreamControl
 * @channel: a channel index
 * @volume: the volume to set
 */
gboolean
nexaris_mixer_stream_control_set_channel_volume (NexarisMixerStreamControl *control,
                                              guint                   channel,
                                              guint                   volume)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_VOLUME_WRITABLE) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flag is available */
        return klass->set_channel_volume (control, channel, volume);
    }
    return FALSE;
}

/**
 * nexaris_mixer_stream_control_get_channel_decibel:
 * @control: a #NexarisMixerStreamControl
 * @channel: a channel index
 */
gdouble
nexaris_mixer_stream_control_get_channel_decibel (NexarisMixerStreamControl *control, guint channel)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), -Nexaris_MIXER_INFINITY);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_HAS_DECIBEL &&
        control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_VOLUME_READABLE) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flags are available */
        return klass->get_channel_decibel (control, channel);
    }
    return -Nexaris_MIXER_INFINITY;
}

/**
 * nexaris_mixer_stream_control_set_channel_decibel:
 * @control: a #NexarisMixerStreamControl
 * @channel: a channel index
 * @decibel: the volume to set in decibels
 */
gboolean
nexaris_mixer_stream_control_set_channel_decibel (NexarisMixerStreamControl *control,
                                               guint                   channel,
                                               gdouble                 decibel)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_HAS_DECIBEL &&
        control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_VOLUME_WRITABLE) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flags are available */
        return klass->set_channel_decibel (control, channel, decibel);
    }
    return FALSE;
}

/**
 * nexaris_mixer_stream_control_get_balance:
 * @control: a #NexarisMixerStreamControl
 */
gfloat
nexaris_mixer_stream_control_get_balance (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0.0f);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_CAN_BALANCE)
        return control->priv->balance;
    else
        return 0.0f;
}

/**
 * nexaris_mixer_stream_control_set_balance:
 * @control: a #NexarisMixerStreamControl
 * @balance: the balance value
 */
gboolean
nexaris_mixer_stream_control_set_balance (NexarisMixerStreamControl *control, gfloat balance)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);
    g_return_val_if_fail (balance >= -1.0f && balance <= 1.0f, FALSE);

    if ((control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_CAN_BALANCE) == 0)
        return FALSE;

    if (control->priv->balance != balance) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flag is available */
        if (klass->set_balance (control, balance) == FALSE)
            return FALSE;

        _nexaris_mixer_stream_control_set_balance (control, balance);
    }
    return TRUE;
}

/**
 * nexaris_mixer_stream_control_get_fade:
 * @control: a #NexarisMixerStreamControl
 */
gfloat
nexaris_mixer_stream_control_get_fade (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0.0f);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_CAN_FADE)
        return control->priv->fade;
    else
        return 0.0f;
}

/**
 * nexaris_mixer_stream_control_set_fade:
 * @control: a #NexarisMixerStreamControl
 * @fade: the fade value
 */
gboolean
nexaris_mixer_stream_control_set_fade (NexarisMixerStreamControl *control, gfloat fade)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);
    g_return_val_if_fail (fade >= -1.0f && fade <= 1.0f, FALSE);

    if ((control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_CAN_FADE) == 0)
        return FALSE;

    if (control->priv->fade != fade) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flag is available */
        if (klass->set_fade (control, fade) == FALSE)
            return FALSE;

        _nexaris_mixer_stream_control_set_fade (control, fade);
    }
    return TRUE;
}

/**
 * nexaris_mixer_stream_control_get_monitor_enabled:
 * @control: a #NexarisMixerStreamControl
 */
gboolean
nexaris_mixer_stream_control_get_monitor_enabled (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    if (control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_HAS_MONITOR) {
        NexarisMixerStreamControlClass *klass =
            Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control);

        /* Implementation required when the flag is available */
        return klass->get_monitor_enabled (control);
    }
    return FALSE;
}

/**
 * nexaris_mixer_stream_control_set_monitor_enabled:
 * @control: a #NexarisMixerStreamControl
 * @enabled: a boolean value
 */
gboolean
nexaris_mixer_stream_control_set_monitor_enabled (NexarisMixerStreamControl *control, gboolean enabled)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), FALSE);

    if ((control->priv->flags & Nexaris_MIXER_STREAM_CONTROL_HAS_MONITOR) == 0)
        return FALSE;

    /* Implementation required when the flag is available */
    return Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control)->set_monitor_enabled (control, enabled);
}

/**
 * nexaris_mixer_stream_control_get_min_volume:
 * @control: a #NexarisMixerStreamControl
 */
guint
nexaris_mixer_stream_control_get_min_volume (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0);

    /* Implementation required */
    return Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control)->get_min_volume (control);
}

/**
 * nexaris_mixer_stream_control_get_max_volume:
 * @control: a #NexarisMixerStreamControl
 */
guint
nexaris_mixer_stream_control_get_max_volume (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0);

    /* Implementation required */
    return Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control)->get_max_volume (control);
}

/**
 * nexaris_mixer_stream_control_get_normal_volume:
 * @control: a #NexarisMixerStreamControl
 */
guint
nexaris_mixer_stream_control_get_normal_volume (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0);

    /* Implementation required */
    return Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control)->get_normal_volume (control);
}

/**
 * nexaris_mixer_stream_control_get_base_volume:
 * @control: a #NexarisMixerStreamControl
 */
guint
nexaris_mixer_stream_control_get_base_volume (NexarisMixerStreamControl *control)
{
    g_return_val_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control), 0);

    /* Implementation required */
    return Nexaris_MIXER_STREAM_CONTROL_GET_CLASS (control)->get_base_volume (control);
}

/* Protected functions */
void
_nexaris_mixer_stream_control_set_flags (NexarisMixerStreamControl     *control,
                                      NexarisMixerStreamControlFlags flags)
{
    g_return_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control));

    if (control->priv->flags == flags)
        return;

    control->priv->flags = flags;

    g_object_notify_by_pspec (G_OBJECT (control), properties[PROP_FLAGS]);
}

void
_nexaris_mixer_stream_control_set_stream (NexarisMixerStreamControl *control,
                                       NexarisMixerStream        *stream)
{
    g_return_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control));
    g_return_if_fail (stream == NULL || Nexaris_MIXER_IS_STREAM (stream));

    if (control->priv->stream == stream)
        return;

    if (control->priv->stream != NULL)
        g_object_remove_weak_pointer (G_OBJECT (control->priv->stream),
                                      (gpointer *) &control->priv->stream);

    if (stream != NULL) {
        control->priv->stream = stream;
        g_object_add_weak_pointer (G_OBJECT (control->priv->stream),
                                   (gpointer *) &control->priv->stream);
    } else
        control->priv->stream = NULL;

    g_object_notify_by_pspec (G_OBJECT (control), properties[PROP_STREAM]);
}

void
_nexaris_mixer_stream_control_set_mute (NexarisMixerStreamControl *control, gboolean mute)
{
    g_return_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control));

    if (control->priv->mute == mute)
        return;

    control->priv->mute = mute;

    g_object_notify_by_pspec (G_OBJECT (control), properties[PROP_MUTE]);
}

void
_nexaris_mixer_stream_control_set_balance (NexarisMixerStreamControl *control, gfloat balance)
{
    g_return_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control));

    if (control->priv->balance == balance)
        return;

    control->priv->balance = balance;

    g_object_notify_by_pspec (G_OBJECT (control), properties[PROP_BALANCE]);
}

void
_nexaris_mixer_stream_control_set_fade (NexarisMixerStreamControl *control, gfloat fade)
{
    g_return_if_fail (Nexaris_MIXER_IS_STREAM_CONTROL (control));

    if (control->priv->fade == fade)
        return;

    control->priv->fade = fade;

    g_object_notify_by_pspec (G_OBJECT (control), properties[PROP_FADE]);
}
