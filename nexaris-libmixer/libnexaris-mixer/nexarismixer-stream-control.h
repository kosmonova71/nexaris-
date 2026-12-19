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

#ifndef NexarisMIXER_STREAM_CONTROL_H
#define NexarisMIXER_STREAM_CONTROL_H

#include <math.h>
#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-enums.h>
#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#ifdef INFINITY
#  define Nexaris_MIXER_INFINITY INFINITY
#else
#  define Nexaris_MIXER_INFINITY G_MAXDOUBLE
#endif

#define Nexaris_MIXER_TYPE_STREAM_CONTROL          \
        (nexaris_mixer_stream_control_get_type ())
#define Nexaris_MIXER_STREAM_CONTROL(o)            \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_STREAM_CONTROL, NexarisMixerStreamControl))
#define Nexaris_MIXER_IS_STREAM_CONTROL(o)         \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_STREAM_CONTROL))
#define Nexaris_MIXER_STREAM_CONTROL_CLASS(k)      \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_STREAM_CONTROL, NexarisMixerStreamControlClass))
#define Nexaris_MIXER_IS_STREAM_CONTROL_CLASS(k)   \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_STREAM_CONTROL))
#define Nexaris_MIXER_STREAM_CONTROL_GET_CLASS(o)  \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_STREAM_CONTROL, NexarisMixerStreamControlClass))

typedef struct _NexarisMixerStreamControlClass    NexarisMixerStreamControlClass;
typedef struct _NexarisMixerStreamControlPrivate  NexarisMixerStreamControlPrivate;

/**
 * NexarisMixerStreamControl:
 *
 * The #NexarisMixerStreamControl structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerStreamControl
{
    GObject object;

    /*< private >*/
    NexarisMixerStreamControlPrivate *priv;
};

/**
 * NexarisMixerStreamControlClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerStreamControl.
 */
struct _NexarisMixerStreamControlClass
{
    GObjectClass parent_class;

    /*< private >*/
    NexarisMixerAppInfo *       (*get_app_info)         (NexarisMixerStreamControl  *control);

    gboolean                 (*set_stream)           (NexarisMixerStreamControl  *control,
                                                      NexarisMixerStream         *stream);

    gboolean                 (*set_mute)             (NexarisMixerStreamControl  *control,
                                                      gboolean                 mute);

    guint                    (*get_num_channels)     (NexarisMixerStreamControl  *control);

    guint                    (*get_volume)           (NexarisMixerStreamControl  *control);
    gboolean                 (*set_volume)           (NexarisMixerStreamControl  *control,
                                                      guint                    volume);

    gdouble                  (*get_decibel)          (NexarisMixerStreamControl  *control);
    gboolean                 (*set_decibel)          (NexarisMixerStreamControl  *control,
                                                      gdouble                  decibel);

    gboolean                 (*has_channel_position) (NexarisMixerStreamControl  *control,
                                                      NexarisMixerChannelPosition position);
    NexarisMixerChannelPosition (*get_channel_position) (NexarisMixerStreamControl  *control,
                                                      guint                    channel);

    guint                    (*get_channel_volume)   (NexarisMixerStreamControl  *control,
                                                      guint                    channel);
    gboolean                 (*set_channel_volume)   (NexarisMixerStreamControl  *control,
                                                      guint                    channel,
                                                      guint                    volume);

    gdouble                  (*get_channel_decibel)  (NexarisMixerStreamControl  *control,
                                                      guint                    channel);
    gboolean                 (*set_channel_decibel)  (NexarisMixerStreamControl  *control,
                                                      guint                    channel,
                                                      gdouble                  decibel);

    gboolean                 (*set_balance)          (NexarisMixerStreamControl  *control,
                                                      gfloat                   balance);

    gboolean                 (*set_fade)             (NexarisMixerStreamControl  *control,
                                                      gfloat                   fade);

    gboolean                 (*get_monitor_enabled)  (NexarisMixerStreamControl  *control);
    gboolean                 (*set_monitor_enabled)  (NexarisMixerStreamControl  *control,
                                                      gboolean                 enabled);

    guint                    (*get_min_volume)       (NexarisMixerStreamControl  *control);
    guint                    (*get_max_volume)       (NexarisMixerStreamControl  *control);
    guint                    (*get_normal_volume)    (NexarisMixerStreamControl  *control);
    guint                    (*get_base_volume)      (NexarisMixerStreamControl  *control);

    /* Signals */
    void (*monitor_value) (NexarisMixerStreamControl *control, gdouble value);
};

GType                           nexaris_mixer_stream_control_get_type             (void) G_GNUC_CONST;

const gchar *                   nexaris_mixer_stream_control_get_name             (NexarisMixerStreamControl  *control);
const gchar *                   nexaris_mixer_stream_control_get_label            (NexarisMixerStreamControl  *control);
NexarisMixerStreamControlFlags     nexaris_mixer_stream_control_get_flags            (NexarisMixerStreamControl  *control);
NexarisMixerStreamControlRole      nexaris_mixer_stream_control_get_role             (NexarisMixerStreamControl  *control);
NexarisMixerStreamControlMediaRole nexaris_mixer_stream_control_get_media_role       (NexarisMixerStreamControl  *control);

NexarisMixerAppInfo *              nexaris_mixer_stream_control_get_app_info         (NexarisMixerStreamControl  *control);

NexarisMixerStream *               nexaris_mixer_stream_control_get_stream           (NexarisMixerStreamControl  *control);
gboolean                        nexaris_mixer_stream_control_set_stream           (NexarisMixerStreamControl  *control,
                                                                                NexarisMixerStream         *stream);

gboolean                        nexaris_mixer_stream_control_get_mute             (NexarisMixerStreamControl  *control);
gboolean                        nexaris_mixer_stream_control_set_mute             (NexarisMixerStreamControl  *control,
                                                                                gboolean                 mute);

guint                           nexaris_mixer_stream_control_get_num_channels     (NexarisMixerStreamControl  *control);

guint                           nexaris_mixer_stream_control_get_volume           (NexarisMixerStreamControl  *control);
gboolean                        nexaris_mixer_stream_control_set_volume           (NexarisMixerStreamControl  *control,
                                                                                guint                    volume);

gdouble                         nexaris_mixer_stream_control_get_decibel          (NexarisMixerStreamControl  *control);
gboolean                        nexaris_mixer_stream_control_set_decibel          (NexarisMixerStreamControl  *control,
                                                                                gdouble                  decibel);

gboolean                        nexaris_mixer_stream_control_has_channel_position (NexarisMixerStreamControl  *control,
                                                                                NexarisMixerChannelPosition position);
NexarisMixerChannelPosition        nexaris_mixer_stream_control_get_channel_position (NexarisMixerStreamControl  *control,
                                                                                guint                    channel);

guint                           nexaris_mixer_stream_control_get_channel_volume   (NexarisMixerStreamControl  *control,
                                                                                guint                    channel);
gboolean                        nexaris_mixer_stream_control_set_channel_volume   (NexarisMixerStreamControl  *control,
                                                                                guint                    channel,
                                                                                guint                    volume);

gdouble                         nexaris_mixer_stream_control_get_channel_decibel  (NexarisMixerStreamControl  *control,
                                                                                guint                    channel);
gboolean                        nexaris_mixer_stream_control_set_channel_decibel  (NexarisMixerStreamControl  *control,
                                                                                guint                    channel,
                                                                                gdouble                  decibel);

gfloat                          nexaris_mixer_stream_control_get_balance          (NexarisMixerStreamControl  *control);
gboolean                        nexaris_mixer_stream_control_set_balance          (NexarisMixerStreamControl  *control,
                                                                                gfloat                   balance);

gfloat                          nexaris_mixer_stream_control_get_fade             (NexarisMixerStreamControl  *control);
gboolean                        nexaris_mixer_stream_control_set_fade             (NexarisMixerStreamControl  *control,
                                                                                gfloat                   fade);

gboolean                        nexaris_mixer_stream_control_get_monitor_enabled  (NexarisMixerStreamControl  *control);
gboolean                        nexaris_mixer_stream_control_set_monitor_enabled  (NexarisMixerStreamControl  *control,
                                                                                gboolean                 enabled);

guint                           nexaris_mixer_stream_control_get_min_volume       (NexarisMixerStreamControl  *control);
guint                           nexaris_mixer_stream_control_get_max_volume       (NexarisMixerStreamControl  *control);
guint                           nexaris_mixer_stream_control_get_normal_volume    (NexarisMixerStreamControl  *control);
guint                           nexaris_mixer_stream_control_get_base_volume      (NexarisMixerStreamControl  *control);

G_END_DECLS

#endif /* NexarisMIXER_STREAM_CONTROL_H */
