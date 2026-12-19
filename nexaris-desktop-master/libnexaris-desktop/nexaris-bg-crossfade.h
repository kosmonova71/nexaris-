/* nexaris-bg-crossfade.h - fade window background between two pixmaps

   Copyright 2008, Red Hat, Inc.

   This file is part of the Nexaris Library.

   The Nexaris Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   The Nexaris Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with the Nexaris Library; see the file COPYING.LIB.  If not,
   write to the Free Software Foundation, Inc., 51 Franklin Street, Fifth
   Floor, Boston, MA 02110-1301 US.

   Author: Ray Strode <rstrode@redhat.com>
*/

#ifndef __Nexaris_BG_CROSSFADE_H__
#define __Nexaris_BG_CROSSFADE_H__

#ifndef Nexaris_DESKTOP_USE_UNSTABLE_API
#error    NexarisBGCrossfade is unstable API. You must define Nexaris_DESKTOP_USE_UNSTABLE_API before including nexaris-bg-crossfade.h
#endif

#include <glib.h>
#include <gdk/gdk.h>
#include <gtk/gtk.h>

/* GTK4 compatibility: GdkWindow was removed in GTK4. */
#ifdef GDK_TYPE_SURFACE
typedef GdkSurface GdkWindow;
#endif

G_BEGIN_DECLS

#define Nexaris_TYPE_BG_CROSSFADE            (nexaris_bg_crossfade_get_type ())
#define Nexaris_BG_CROSSFADE(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_BG_CROSSFADE, NexarisBGCrossfade))
#define Nexaris_BG_CROSSFADE_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass),  Nexaris_TYPE_BG_CROSSFADE, NexarisBGCrossfadeClass))
#define Nexaris_IS_BG_CROSSFADE(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_BG_CROSSFADE))
#define Nexaris_IS_BG_CROSSFADE_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass),  Nexaris_TYPE_BG_CROSSFADE))
#define Nexaris_BG_CROSSFADE_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj),  Nexaris_TYPE_BG_CROSSFADE, NexarisBGCrossfadeClass))

typedef struct _NexarisBGCrossfadePrivate NexarisBGCrossfadePrivate;
typedef struct _NexarisBGCrossfade NexarisBGCrossfade;
typedef struct _NexarisBGCrossfadeClass NexarisBGCrossfadeClass;

struct _NexarisBGCrossfade
{
    GObject parent_object;

    NexarisBGCrossfadePrivate *priv;
};

struct _NexarisBGCrossfadeClass
{
    GObjectClass parent_class;

    void (* finished) (NexarisBGCrossfade *fade, GdkWindow *window);
};

GType             nexaris_bg_crossfade_get_type (void);
NexarisBGCrossfade   *nexaris_bg_crossfade_new (int width, int height);

gboolean          nexaris_bg_crossfade_set_start_surface (NexarisBGCrossfade *fade,
                                                       cairo_surface_t *surface);
gboolean          nexaris_bg_crossfade_set_end_surface (NexarisBGCrossfade *fade,
                                                     cairo_surface_t *surface);

void              nexaris_bg_crossfade_start (NexarisBGCrossfade *fade,
                                           GdkWindow        *window);
void              nexaris_bg_crossfade_start_widget (NexarisBGCrossfade *fade,
                                                  GtkWidget       *widget);
gboolean          nexaris_bg_crossfade_is_started (NexarisBGCrossfade *fade);
void              nexaris_bg_crossfade_stop (NexarisBGCrossfade *fade);

G_END_DECLS

#endif
