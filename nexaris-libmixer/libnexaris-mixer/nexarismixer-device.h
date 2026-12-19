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

#ifndef NexarisMIXER_DEVICE_H
#define NexarisMIXER_DEVICE_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_DEVICE                  \
        (nexaris_mixer_device_get_type ())
#define Nexaris_MIXER_DEVICE(o)                    \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_DEVICE, NexarisMixerDevice))
#define Nexaris_MIXER_IS_DEVICE(o)                 \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_DEVICE))
#define Nexaris_MIXER_DEVICE_CLASS(k)              \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_DEVICE, NexarisMixerDeviceClass))
#define Nexaris_MIXER_IS_DEVICE_CLASS(k)           \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_DEVICE))
#define Nexaris_MIXER_DEVICE_GET_CLASS(o)          \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_DEVICE, NexarisMixerDeviceClass))

typedef struct _NexarisMixerDeviceClass    NexarisMixerDeviceClass;
typedef struct _NexarisMixerDevicePrivate  NexarisMixerDevicePrivate;

/**
 * NexarisMixerDevice:
 *
 * The #NexarisMixerDevice structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerDevice
{
    GObject object;

    /*< private >*/
    NexarisMixerDevicePrivate *priv;
};

/**
 * NexarisMixerDeviceClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerDevice.
 */
struct _NexarisMixerDeviceClass
{
    GObjectClass parent_class;

    /*< private >*/
    NexarisMixerStream       *(*get_stream)    (NexarisMixerDevice *device,
                                             const gchar     *name);
    NexarisMixerDeviceSwitch *(*get_switch)    (NexarisMixerDevice *device,
                                             const gchar     *name);

    const GList           *(*list_streams)  (NexarisMixerDevice *device);
    const GList           *(*list_switches) (NexarisMixerDevice *device);

    /* Signals */
    void (*stream_added)   (NexarisMixerDevice *device,
                            const gchar     *name);
    void (*stream_removed) (NexarisMixerDevice *device,
                            const gchar     *name);
    void (*switch_added)   (NexarisMixerDevice *device,
                            const gchar     *name);
    void (*switch_removed) (NexarisMixerDevice *device,
                            const gchar     *name);
};

GType                  nexaris_mixer_device_get_type      (void) G_GNUC_CONST;

const gchar *          nexaris_mixer_device_get_name      (NexarisMixerDevice *device);
const gchar *          nexaris_mixer_device_get_label     (NexarisMixerDevice *device);
const gchar *          nexaris_mixer_device_get_icon      (NexarisMixerDevice *device);

NexarisMixerStream *      nexaris_mixer_device_get_stream    (NexarisMixerDevice *device,
                                                        const gchar     *name);

NexarisMixerDeviceSwitch *nexaris_mixer_device_get_switch    (NexarisMixerDevice *device,
                                                        const gchar     *name);

const GList *          nexaris_mixer_device_list_streams  (NexarisMixerDevice *device);
const GList *          nexaris_mixer_device_list_switches (NexarisMixerDevice *device);

G_END_DECLS

#endif /* NexarisMIXER_DEVICE_H */
