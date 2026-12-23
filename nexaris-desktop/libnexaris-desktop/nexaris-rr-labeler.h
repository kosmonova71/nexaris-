/* nexaris-rr-labeler.h - Utility to label monitors to identify them
 * while they are being configured.
 *
 * Copyright 2008, Novell, Inc.
 *
 * This file is part of the Nexaris Library.
 *
 * The Nexaris Library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * The Nexaris Library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with the Nexaris Library; see the file COPYING.LIB.  If not,
 * write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA  02110-1301, USA.
 *
 * Author: Federico Mena-Quintero <federico@novell.com>
 */

#ifndef Nexaris_RR_LABELER_H
#define Nexaris_RR_LABELER_H

#ifndef Nexaris_DESKTOP_USE_UNSTABLE_API
#error    NexarisRR is unstable API. You must define Nexaris_DESKTOP_USE_UNSTABLE_API before including materr.h
#endif

#include "nexaris-rr-config.h"

#define Nexaris_TYPE_RR_LABELER            (nexaris_rr_labeler_get_type ())
#define Nexaris_RR_LABELER(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_RR_LABELER, NexarisRRLabeler))
#define Nexaris_RR_LABELER_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass),  Nexaris_TYPE_RR_LABELER, NexarisRRLabelerClass))
#define Nexaris_IS_RR_LABELER(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_RR_LABELER))
#define Nexaris_IS_RR_LABELER_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass),  Nexaris_TYPE_RR_LABELER))
#define Nexaris_RR_LABELER_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj),  Nexaris_TYPE_RR_LABELER, NexarisRRLabelerClass))

typedef struct _NexarisRRLabeler NexarisRRLabeler;
typedef struct _NexarisRRLabelerClass NexarisRRLabelerClass;
typedef struct _NexarisRRLabelerPrivate NexarisRRLabelerPrivate;

struct _NexarisRRLabeler {
	GObject parent;

	/*< private >*/
	NexarisRRLabelerPrivate *priv;
};

struct _NexarisRRLabelerClass {
	GObjectClass parent_class;
};

GType nexaris_rr_labeler_get_type (void);

NexarisRRLabeler *nexaris_rr_labeler_new (NexarisRRConfig *config);

void nexaris_rr_labeler_hide (NexarisRRLabeler *labeler);

void nexaris_rr_labeler_get_rgba_for_output (NexarisRRLabeler *labeler, NexarisRROutputInfo *output, GdkRGBA *color_out);

#endif
