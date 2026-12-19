/* nexaris-bg.h -

   Copyright (C) 2007 Red Hat, Inc.
   Copyright (C) 2012 Jasmine Hassan <jasmine.aura@gmail.com>
   Copyright (C) 2012-2021 nexaris  Developers

   This file is part of the nexaris  Library.

   The nexaris  Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   The nexaris  Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with the nexaris  Library; see the file COPYING.LIB.  If not,
   write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA  02110-1301, USA.

   Authors: Soren Sandmann <sandmann@redhat.com>
	    Jasmine Hassan <jasmine.aura@gmail.com>
*/

#ifndef __nexaris_BG_H__
#define __nexaris_BG_H__

#ifndef Nexaris_DESKTOP_USE_UNSTABLE_API
#error    NexarisBG is unstable API. You must define Nexaris_DESKTOP_USE_UNSTABLE_API before including nexaris-bg.h
#endif

#include <glib.h>
#include <gdk/gdk.h>
#include <gio/gio.h>
#include "nexaris-desktop-thumbnail.h"
#include "nexaris-bg-crossfade.h"

/* GTK4 compatibility: GdkScreen/GdkWindow were removed in GTK4.
 * Alias them so the (stubbed) API still compiles. */
#ifdef GDK_TYPE_SURFACE
typedef GdkDisplay GdkScreen;
typedef GdkSurface GdkWindow;
#endif

G_BEGIN_DECLS

#define Nexaris_TYPE_BG            (nexaris_bg_get_type ())
#define Nexaris_BG(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_BG, NexarisBG))
#define Nexaris_BG_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass),  Nexaris_TYPE_BG, NexarisBGClass))
#define Nexaris_IS_BG(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_BG))
#define Nexaris_IS_BG_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass),  Nexaris_TYPE_BG))
#define Nexaris_BG_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj),  Nexaris_TYPE_BG, NexarisBGClass))

#define Nexaris_BG_SCHEMA "org.nexaris.background"

/* whether to draw the desktop bg */
#define Nexaris_BG_KEY_DRAW_BACKGROUND	"draw-background"

/* whether Caja or nexaris-settings-daemon draw the desktop */
#define Nexaris_BG_KEY_SHOW_DESKTOP	"show-desktop-icons"

/* whether to fade when changing background (By Caja/m-s-d) */
#define Nexaris_BG_KEY_BACKGROUND_FADE	"background-fade"

#define Nexaris_BG_KEY_PRIMARY_COLOR	"primary-color"
#define Nexaris_BG_KEY_SECONDARY_COLOR	"secondary-color"
#define Nexaris_BG_KEY_COLOR_TYPE		"color-shading-type"
#define Nexaris_BG_KEY_PICTURE_PLACEMENT	"picture-options"
#define Nexaris_BG_KEY_PICTURE_OPACITY	"picture-opacity"
#define Nexaris_BG_KEY_PICTURE_FILENAME	"picture-filename"

typedef struct _NexarisBG NexarisBG;
typedef struct _NexarisBGClass NexarisBGClass;

typedef enum {
	Nexaris_BG_COLOR_SOLID,
	Nexaris_BG_COLOR_H_GRADIENT,
	Nexaris_BG_COLOR_V_GRADIENT
} NexarisBGColorType;

typedef enum {
	Nexaris_BG_PLACEMENT_TILED,
	Nexaris_BG_PLACEMENT_ZOOMED,
	Nexaris_BG_PLACEMENT_CENTERED,
	Nexaris_BG_PLACEMENT_SCALED,
	Nexaris_BG_PLACEMENT_FILL_SCREEN,
	Nexaris_BG_PLACEMENT_SPANNED
} NexarisBGPlacement;

GType            nexaris_bg_get_type              (void);
NexarisBG *         nexaris_bg_new                   (void);
void             nexaris_bg_load_from_preferences (NexarisBG               *bg);
void             nexaris_bg_load_from_system_preferences  (NexarisBG       *bg);
void             nexaris_bg_load_from_system_gsettings    (NexarisBG       *bg,
							GSettings    *settings,
							gboolean      reset_apply);
void             nexaris_bg_load_from_gsettings   (NexarisBG               *bg,
						GSettings            *settings);
void             nexaris_bg_save_to_preferences   (NexarisBG               *bg);
void             nexaris_bg_save_to_gsettings     (NexarisBG               *bg,
						GSettings            *settings);

/* Setters */
void             nexaris_bg_set_filename          (NexarisBG               *bg,
						 const char            *filename);
void             nexaris_bg_set_placement         (NexarisBG               *bg,
						 NexarisBGPlacement       placement);
void             nexaris_bg_set_color             (NexarisBG               *bg,
						 NexarisBGColorType       type,
						 GdkRGBA              *primary,
						 GdkRGBA              *secondary);
void		 nexaris_bg_set_draw_background   (NexarisBG		     *bg,
						gboolean	      draw_background);
/* Getters */
gboolean	 nexaris_bg_get_draw_background   (NexarisBG		     *bg);
NexarisBGPlacement  nexaris_bg_get_placement         (NexarisBG               *bg);
void		 nexaris_bg_get_color             (NexarisBG               *bg,
						 NexarisBGColorType      *type,
						 GdkRGBA              *primary,
						 GdkRGBA              *secondary);
const gchar *    nexaris_bg_get_filename          (NexarisBG               *bg);

/* Drawing and thumbnailing */
void             nexaris_bg_draw                  (NexarisBG               *bg,
						 GdkPixbuf             *dest,
						 GdkScreen	       *screen,
                                                 gboolean               is_root);

cairo_surface_t *nexaris_bg_create_surface        (NexarisBG               *bg,
						GdkWindow            *window,
						int                   width,
						int                   height,
						gboolean              root);

cairo_surface_t *nexaris_bg_create_surface_scale  (NexarisBG               *bg,
						GdkWindow            *window,
						int                   width,
						int                   height,
						int                   scale,
						gboolean              root);

gboolean         nexaris_bg_get_image_size        (NexarisBG               *bg,
						 NexarisDesktopThumbnailFactory *factory,
                                                 int                    best_width,
                                                 int                    best_height,
						 int                   *width,
						 int                   *height);
GdkPixbuf *      nexaris_bg_create_thumbnail      (NexarisBG               *bg,
						 NexarisDesktopThumbnailFactory *factory,
						 GdkScreen             *screen,
						 int                    dest_width,
						 int                    dest_height);
gboolean         nexaris_bg_is_dark               (NexarisBG               *bg,
                                                 int                    dest_width,
						 int                    dest_height);
gboolean         nexaris_bg_has_multiple_sizes    (NexarisBG               *bg);
gboolean         nexaris_bg_changes_with_time     (NexarisBG               *bg);
GdkPixbuf *      nexaris_bg_create_frame_thumbnail (NexarisBG              *bg,
						 NexarisDesktopThumbnailFactory *factory,
						 GdkScreen             *screen,
						 int                    dest_width,
						 int                    dest_height,
						 int                    frame_num);

/* Set a surface as root - not a NexarisBG method. At some point
 * if we decide to stabilize the API then we may want to make
 * these object methods, drop nexaris_bg_create_surface, etc.
 */
void             nexaris_bg_set_surface_as_root   (GdkScreen            *screen,
						cairo_surface_t    *surface);
NexarisBGCrossfade *nexaris_bg_set_surface_as_root_with_crossfade (GdkScreen       *screen,
							     cairo_surface_t *surface);
cairo_surface_t *nexaris_bg_get_surface_from_root (GdkScreen *screen);

G_END_DECLS

#endif
