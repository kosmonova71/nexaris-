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

#ifndef NexarisMIXER_STREAM_H
#define NexarisMIXER_STREAM_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-enums.h>
#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_STREAM                  \
        (nexaris_mixer_stream_get_type ())
#define Nexaris_MIXER_STREAM(o)                    \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_STREAM, NexarisMixerStream))
#define Nexaris_MIXER_IS_STREAM(o)                 \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_STREAM))
#define Nexaris_MIXER_STREAM_CLASS(k)              \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_STREAM, NexarisMixerStreamClass))
#define Nexaris_MIXER_IS_STREAM_CLASS(k)           \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_STREAM))
#define Nexaris_MIXER_STREAM_GET_CLASS(o)          \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_STREAM, NexarisMixerStreamClass))

typedef struct _NexarisMixerStreamClass    NexarisMixerStreamClass;
typedef struct _NexarisMixerStreamPrivate  NexarisMixerStreamPrivate;

/**
 * NexarisMixerStream:
 *
 * The #NexarisMixerStream structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerStream
{
    GObject object;

    /*< private >*/
    NexarisMixerStreamPrivate *priv;
};

/**
 * NexarisMixerStreamClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerStream.
 */
struct _NexarisMixerStreamClass
{
    GObjectClass parent_class;

    /*< private >*/
    NexarisMixerStreamControl *(*get_control)   (NexarisMixerStream *stream,
                                              const gchar     *name);
    NexarisMixerStreamSwitch  *(*get_switch)    (NexarisMixerStream *stream,
                                              const gchar     *name);

    const GList            *(*list_controls) (NexarisMixerStream *stream);
    const GList            *(*list_switches) (NexarisMixerStream *stream);

    /* Signals */
    void (*control_added)   (NexarisMixerStream *stream,
                             const gchar     *name);
    void (*control_removed) (NexarisMixerStream *stream,
                             const gchar     *name);

    void (*switch_added)    (NexarisMixerStream *stream,
                             const gchar     *name);
    void (*switch_removed)  (NexarisMixerStream *stream,
                             const gchar     *name);
};

GType                   nexaris_mixer_stream_get_type            (void) G_GNUC_CONST;

const gchar *           nexaris_mixer_stream_get_name            (NexarisMixerStream *stream);
const gchar *           nexaris_mixer_stream_get_label           (NexarisMixerStream *stream);

NexarisMixerDirection      nexaris_mixer_stream_get_direction       (NexarisMixerStream *stream);

NexarisMixerDevice *       nexaris_mixer_stream_get_device          (NexarisMixerStream *stream);
NexarisMixerStreamControl *nexaris_mixer_stream_get_control         (NexarisMixerStream *stream,
                                                               const gchar     *name);
NexarisMixerStreamSwitch * nexaris_mixer_stream_get_switch          (NexarisMixerStream *stream,
                                                               const gchar     *name);

NexarisMixerStreamControl *nexaris_mixer_stream_get_default_control (NexarisMixerStream *stream);

const GList *           nexaris_mixer_stream_list_controls       (NexarisMixerStream *stream);
const GList *           nexaris_mixer_stream_list_switches       (NexarisMixerStream *stream);

G_END_DECLS

#endif /* NexarisMIXER_STREAM_H */
