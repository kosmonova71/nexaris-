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

#ifndef NexarisMIXER_STORED_CONTROL_H
#define NexarisMIXER_STORED_CONTROL_H

#include <glib.h>
#include <glib-object.h>

#include <libnexaris-mixer/nexarismixer-enums.h>
#include <libnexaris-mixer/nexarismixer-stream-control.h>
#include <libnexaris-mixer/nexarismixer-types.h>

G_BEGIN_DECLS

#define Nexaris_MIXER_TYPE_STORED_CONTROL          \
        (nexaris_mixer_stored_control_get_type ())
#define Nexaris_MIXER_STORED_CONTROL(o)            \
        (G_TYPE_CHECK_INSTANCE_CAST ((o), Nexaris_MIXER_TYPE_STORED_CONTROL, NexarisMixerStoredControl))
#define Nexaris_MIXER_IS_STORED_CONTROL(o)         \
        (G_TYPE_CHECK_INSTANCE_TYPE ((o), Nexaris_MIXER_TYPE_STORED_CONTROL))
#define Nexaris_MIXER_STORED_CONTROL_CLASS(k)      \
        (G_TYPE_CHECK_CLASS_CAST ((k), Nexaris_MIXER_TYPE_STORED_CONTROL, NexarisMixerStoredControlClass))
#define Nexaris_MIXER_IS_STORED_CONTROL_CLASS(k)   \
        (G_TYPE_CHECK_CLASS_TYPE ((k), Nexaris_MIXER_TYPE_STORED_CONTROL))
#define Nexaris_MIXER_STORED_CONTROL_GET_CLASS(o)  \
        (G_TYPE_INSTANCE_GET_CLASS ((o), Nexaris_MIXER_TYPE_STORED_CONTROL, NexarisMixerStoredControlClass))

typedef struct _NexarisMixerStoredControlClass    NexarisMixerStoredControlClass;
typedef struct _NexarisMixerStoredControlPrivate  NexarisMixerStoredControlPrivate;

/**
 * NexarisMixerStoredControl:
 *
 * The #NexarisMixerStoredControl structure contains only private data and should only
 * be accessed using the provided API.
 */
struct _NexarisMixerStoredControl
{
    NexarisMixerStreamControl object;

    /*< private >*/
    NexarisMixerStoredControlPrivate *priv;
};

/**
 * NexarisMixerStoredControlClass:
 * @parent_class: The parent class.
 *
 * The class structure for #NexarisMixerStoredControl.
 */
struct _NexarisMixerStoredControlClass
{
    NexarisMixerStreamControlClass parent_class;
};

GType              nexaris_mixer_stored_control_get_type      (void) G_GNUC_CONST;

NexarisMixerDirection nexaris_mixer_stored_control_get_direction (NexarisMixerStoredControl *control);

G_END_DECLS

#endif /* NexarisMIXER_STORED_CONTROL_H */
