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

#ifndef NexarisMIXER_BACKEND_H
#define NexarisMIXER_BACKEND_H

#include <glib.h>
#include <glib-object.h>

#include "nexarismixer-enums.h"
#include "nexarismixer-types.h"

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_BACKEND                 \
        (nexaris_mixer_backend_get_type ())
#define Nexaris_MIXER_BACKEND(o)                   \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_BACKEND, NexarisMixerBackend))
#define Nexaris_MIXER_IS_BACKEND(o)                \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_BACKEND))
#define Nexaris_MIXER_BACKEND_CLASS(k)             \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_BACKEND, NexarisMixerBackendClass))
#define Nexaris_MIXER_IS_BACKEND_CLASS(k)          \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_BACKEND))
#define Nexaris_MIXER_BACKEND_GET_CLASS(o)         \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_BACKEND, NexarisMixerBackendClass))

typedef struct _NexarisMixerBackend         NexarisMixerBackend;
typedef struct _NexarisMixerBackendClass    NexarisMixerBackendClass;
typedef struct _NexarisMixerBackendPrivate  NexarisMixerBackendPrivate;

struct _NexarisMixerBackend
{
    GObject object;

    /*< private >*/
    NexarisMixerBackendPrivate *priv;
};

struct _NexarisMixerBackendClass
{
    GObjectClass parent_class;

    /*< private >*/
    void         (*set_app_info)              (NexarisMixerBackend *backend,
                                               NexarisMixerAppInfo *info);
    void         (*set_server_address)        (NexarisMixerBackend *backend,
                                               const gchar      *address);

    gboolean     (*open)                      (NexarisMixerBackend *backend);
    void         (*close)                     (NexarisMixerBackend *backend);

    const GList *(*list_devices)              (NexarisMixerBackend *backend);
    const GList *(*list_streams)              (NexarisMixerBackend *backend);
    const GList *(*list_stored_controls)      (NexarisMixerBackend *backend);

    gboolean     (*set_default_input_stream)  (NexarisMixerBackend *backend,
                                               NexarisMixerStream  *stream);
    gboolean     (*set_default_output_stream) (NexarisMixerBackend *backend,
                                               NexarisMixerStream  *stream);

    /* Signals */
    void         (*device_added)              (NexarisMixerBackend *backend,
                                               const gchar      *name);
    void         (*device_removed)            (NexarisMixerBackend *backend,
                                               const gchar      *name);
    void         (*stream_added)              (NexarisMixerBackend *backend,
                                               const gchar      *name);
    void         (*stream_removed)            (NexarisMixerBackend *backend,
                                               const gchar      *name);
    void         (*stored_control_added)      (NexarisMixerBackend *backend,
                                               const gchar      *name);
    void         (*stored_control_removed)    (NexarisMixerBackend *backend,
                                               const gchar      *name);
};

GType                   nexaris_mixer_backend_get_type                  (void) G_GNUC_CONST;

void                    nexaris_mixer_backend_set_app_info              (NexarisMixerBackend *backend,
                                                                      NexarisMixerAppInfo *info);
void                    nexaris_mixer_backend_set_server_address        (NexarisMixerBackend *backend,
                                                                      const gchar      *address);

gboolean                nexaris_mixer_backend_open                      (NexarisMixerBackend *backend);
void                    nexaris_mixer_backend_close                     (NexarisMixerBackend *backend);

NexarisMixerState          nexaris_mixer_backend_get_state                 (NexarisMixerBackend *backend);

NexarisMixerDevice *       nexaris_mixer_backend_get_device                (NexarisMixerBackend *backend,
                                                                      const gchar      *name);
NexarisMixerStream *       nexaris_mixer_backend_get_stream                (NexarisMixerBackend *backend,
                                                                      const gchar      *name);
NexarisMixerStoredControl *nexaris_mixer_backend_get_stored_control        (NexarisMixerBackend *backend,
                                                                      const gchar      *name);

const GList *           nexaris_mixer_backend_list_devices              (NexarisMixerBackend *backend);
const GList *           nexaris_mixer_backend_list_streams              (NexarisMixerBackend *backend);
const GList *           nexaris_mixer_backend_list_stored_controls      (NexarisMixerBackend *backend);

NexarisMixerStream *       nexaris_mixer_backend_get_default_input_stream  (NexarisMixerBackend *backend);
gboolean                nexaris_mixer_backend_set_default_input_stream  (NexarisMixerBackend *backend,
                                                                      NexarisMixerStream  *stream);

NexarisMixerStream *       nexaris_mixer_backend_get_default_output_stream (NexarisMixerBackend *backend);
gboolean                nexaris_mixer_backend_set_default_output_stream (NexarisMixerBackend *backend,
                                                                      NexarisMixerStream  *stream);

/* Protected functions */
void                   _nexaris_mixer_backend_set_state                 (NexarisMixerBackend *backend,
                                                                      NexarisMixerState    state);

void                   _nexaris_mixer_backend_set_default_input_stream  (NexarisMixerBackend *backend,
                                                                      NexarisMixerStream  *stream);

void                   _nexaris_mixer_backend_set_default_output_stream (NexarisMixerBackend *backend,
                                                                      NexarisMixerStream  *stream);

G_END_DECLS

#endif /* NexarisMIXER_BACKEND_H */
