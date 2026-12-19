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

#ifndef NexarisMIXER_CONTEXT_H
#define NexarisMIXER_CONTEXT_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-enums.h>
#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_CONTEXT                 \
        (nexaris_mixer_context_get_type ())
#define Nexaris_MIXER_CONTEXT(o)                   \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_CONTEXT, NexarisMixerContext))
#define Nexaris_MIXER_IS_CONTEXT(o)                \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_CONTEXT))
#define Nexaris_MIXER_CONTEXT_CLASS(k)             \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_CONTEXT, NexarisMixerContextClass))
#define Nexaris_MIXER_IS_CONTEXT_CLASS(k)          \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_CONTEXT))
#define Nexaris_MIXER_CONTEXT_GET_CLASS(o)         \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_CONTEXT, NexarisMixerContextClass))

typedef struct _NexarisMixerContextClass    NexarisMixerContextClass;
typedef struct _NexarisMixerContextPrivate  NexarisMixerContextPrivate;

/**
 * NexarisMixerContext:
 *
 * The #NexarisMixerContext structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerContext
{
    GObject parent;

    /*< private >*/
    NexarisMixerContextPrivate *priv;
};

/**
 * NexarisMixerContextClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerContext.
 */
struct _NexarisMixerContextClass
{
    GObjectClass parent_class;

    /*< private >*/
    void (*device_added)           (NexarisMixerContext *context,
                                    const gchar      *name);
    void (*device_removed)         (NexarisMixerContext *context,
                                    const gchar      *name);
    void (*stream_added)           (NexarisMixerContext *context,
                                    const gchar      *name);
    void (*stream_removed)         (NexarisMixerContext *context,
                                    const gchar      *name);
    void (*stored_control_added)   (NexarisMixerContext *context,
                                    const gchar      *name);
    void (*stored_control_removed) (NexarisMixerContext *context,
                                    const gchar      *name);
};

GType                   nexaris_mixer_context_get_type                  (void) G_GNUC_CONST;

NexarisMixerContext *      nexaris_mixer_context_new                       (void);

gboolean                nexaris_mixer_context_set_backend_type          (NexarisMixerContext     *context,
                                                                      NexarisMixerBackendType  backend_type);
gboolean                nexaris_mixer_context_set_app_name              (NexarisMixerContext     *context,
                                                                      const gchar          *app_name);
gboolean                nexaris_mixer_context_set_app_id                (NexarisMixerContext     *context,
                                                                      const gchar          *app_id);
gboolean                nexaris_mixer_context_set_app_version           (NexarisMixerContext     *context,
                                                                      const gchar          *app_version);
gboolean                nexaris_mixer_context_set_app_icon              (NexarisMixerContext     *context,
                                                                      const gchar          *app_icon);
gboolean                nexaris_mixer_context_set_server_address        (NexarisMixerContext     *context,
                                                                      const gchar          *address);

gboolean                nexaris_mixer_context_open                      (NexarisMixerContext     *context);
void                    nexaris_mixer_context_close                     (NexarisMixerContext     *context);

NexarisMixerState          nexaris_mixer_context_get_state                 (NexarisMixerContext     *context);

NexarisMixerDevice *       nexaris_mixer_context_get_device                (NexarisMixerContext     *context,
                                                                      const gchar          *name);
NexarisMixerStream *       nexaris_mixer_context_get_stream                (NexarisMixerContext     *context,
                                                                      const gchar          *name);
NexarisMixerStoredControl *nexaris_mixer_context_get_stored_control        (NexarisMixerContext     *context,
                                                                      const gchar          *name);

const GList *           nexaris_mixer_context_list_devices              (NexarisMixerContext     *context);
const GList *           nexaris_mixer_context_list_streams              (NexarisMixerContext     *context);
const GList *           nexaris_mixer_context_list_stored_controls      (NexarisMixerContext     *context);

NexarisMixerStream *       nexaris_mixer_context_get_default_input_stream  (NexarisMixerContext     *context);
gboolean                nexaris_mixer_context_set_default_input_stream  (NexarisMixerContext     *context,
                                                                      NexarisMixerStream      *stream);

NexarisMixerStream *       nexaris_mixer_context_get_default_output_stream (NexarisMixerContext     *context);
gboolean                nexaris_mixer_context_set_default_output_stream (NexarisMixerContext     *context,
                                                                      NexarisMixerStream      *stream);

const gchar *           nexaris_mixer_context_get_backend_name          (NexarisMixerContext     *context);
NexarisMixerBackendType    nexaris_mixer_context_get_backend_type          (NexarisMixerContext     *context);
NexarisMixerBackendFlags   nexaris_mixer_context_get_backend_flags         (NexarisMixerContext     *context);

G_END_DECLS

#endif /* NexarisMIXER_CONTEXT_H */
