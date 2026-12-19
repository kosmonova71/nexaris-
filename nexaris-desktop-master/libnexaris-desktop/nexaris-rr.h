/* nexaris-rr.h
 *
 * Copyright 2007, 2008, Red Hat, Inc.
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
 * Author: Soren Sandmann <sandmann@redhat.com>
 */
#ifndef Nexaris_RR_H
#define Nexaris_RR_H

#ifndef Nexaris_DESKTOP_USE_UNSTABLE_API
#error    NexarisRR is unstable API. You must define Nexaris_DESKTOP_USE_UNSTABLE_API before including materr.h
#endif

#include <glib.h>
#include <gdk/gdk.h>

/* GTK4 compatibility: GdkScreen was removed in GTK4. */
#ifdef GDK_TYPE_SURFACE
typedef GdkDisplay GdkScreen;
#endif

typedef struct NexarisRRScreenPrivate NexarisRRScreenPrivate;
typedef struct NexarisRROutput NexarisRROutput;
typedef struct NexarisRRCrtc NexarisRRCrtc;
typedef struct NexarisRRMode NexarisRRMode;

typedef struct {
    GObject parent;

    NexarisRRScreenPrivate* priv;
} NexarisRRScreen;

typedef struct {
    GObjectClass parent_class;

        void (* changed) (void);
} NexarisRRScreenClass;

typedef enum
{
    Nexaris_RR_ROTATION_0 =	(1 << 0),
    Nexaris_RR_ROTATION_90 =	(1 << 1),
    Nexaris_RR_ROTATION_180 =	(1 << 2),
    Nexaris_RR_ROTATION_270 =	(1 << 3),
    Nexaris_RR_REFLECT_X =	(1 << 4),
    Nexaris_RR_REFLECT_Y =	(1 << 5)
} NexarisRRRotation;

/* Error codes */

#define Nexaris_RR_ERROR (nexaris_rr_error_quark ())

GQuark nexaris_rr_error_quark (void);

typedef enum {
    Nexaris_RR_ERROR_UNKNOWN,		/* generic "fail" */
    Nexaris_RR_ERROR_NO_RANDR_EXTENSION,	/* RANDR extension is not present */
    Nexaris_RR_ERROR_RANDR_ERROR,		/* generic/undescribed error from the underlying XRR API */
    Nexaris_RR_ERROR_BOUNDS_ERROR,	/* requested bounds of a CRTC are outside the maximum size */
    Nexaris_RR_ERROR_CRTC_ASSIGNMENT,	/* could not assign CRTCs to outputs */
    Nexaris_RR_ERROR_NO_MATCHING_CONFIG,	/* none of the saved configurations matched the current configuration */
} NexarisRRError;

#define Nexaris_RR_CONNECTOR_TYPE_PANEL "Panel"  /* This is a laptop's built-in LCD */

#define Nexaris_TYPE_RR_SCREEN                  (nexaris_rr_screen_get_type())
#define Nexaris_RR_SCREEN(obj)                  (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_RR_SCREEN, NexarisRRScreen))
#define Nexaris_IS_RR_SCREEN(obj)               (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_RR_SCREEN))
#define Nexaris_RR_SCREEN_CLASS(klass)          (G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_TYPE_RR_SCREEN, NexarisRRScreenClass))
#define Nexaris_IS_RR_SCREEN_CLASS(klass)       (G_TYPE_CHECK_CLASS_TYPE ((klass), Nexaris_TYPE_RR_SCREEN))
#define Nexaris_RR_SCREEN_GET_CLASS(obj)        (G_TYPE_INSTANCE_GET_CLASS ((obj), Nexaris_TYPE_RR_SCREEN, NexarisRRScreenClass))

#define Nexaris_TYPE_RR_OUTPUT (nexaris_rr_output_get_type())
#define Nexaris_TYPE_RR_CRTC   (nexaris_rr_crtc_get_type())
#define Nexaris_TYPE_RR_MODE   (nexaris_rr_mode_get_type())

GType nexaris_rr_screen_get_type (void);
GType nexaris_rr_output_get_type (void);
GType nexaris_rr_crtc_get_type (void);
GType nexaris_rr_mode_get_type (void);

/* NexarisRRScreen */
NexarisRRScreen * nexaris_rr_screen_new                (GdkScreen             *screen,
						    GError               **error);
NexarisRROutput **nexaris_rr_screen_list_outputs       (NexarisRRScreen         *screen);
NexarisRRCrtc **  nexaris_rr_screen_list_crtcs         (NexarisRRScreen         *screen);
NexarisRRMode **  nexaris_rr_screen_list_modes         (NexarisRRScreen         *screen);
NexarisRRMode **  nexaris_rr_screen_list_clone_modes   (NexarisRRScreen	  *screen);
void            nexaris_rr_screen_set_size           (NexarisRRScreen         *screen,
						    int                    width,
						    int                    height,
						    int                    mm_width,
						    int                    mm_height);
NexarisRRCrtc *   nexaris_rr_screen_get_crtc_by_id     (NexarisRRScreen         *screen,
						    guint32                id);
gboolean        nexaris_rr_screen_refresh            (NexarisRRScreen         *screen,
						    GError               **error);
NexarisRROutput * nexaris_rr_screen_get_output_by_id   (NexarisRRScreen         *screen,
						    guint32                id);
NexarisRROutput * nexaris_rr_screen_get_output_by_name (NexarisRRScreen         *screen,
						    const char            *name);
void            nexaris_rr_screen_get_ranges         (NexarisRRScreen         *screen,
						    int                   *min_width,
						    int                   *max_width,
						    int                   *min_height,
						    int                   *max_height);
void            nexaris_rr_screen_get_timestamps     (NexarisRRScreen         *screen,
						    guint32               *change_timestamp_ret,
						    guint32               *config_timestamp_ret);

void            nexaris_rr_screen_set_primary_output (NexarisRRScreen         *screen,
                                                    NexarisRROutput         *output);

/* NexarisRROutput */
guint32         nexaris_rr_output_get_id             (NexarisRROutput         *output);
const char *    nexaris_rr_output_get_name           (NexarisRROutput         *output);
gboolean        nexaris_rr_output_is_connected       (NexarisRROutput         *output);
int             nexaris_rr_output_get_size_inches    (NexarisRROutput         *output);
int             nexaris_rr_output_get_width_mm       (NexarisRROutput         *outout);
int             nexaris_rr_output_get_height_mm      (NexarisRROutput         *output);
const guint8 *  nexaris_rr_output_get_edid_data      (NexarisRROutput         *output);
NexarisRRCrtc **  nexaris_rr_output_get_possible_crtcs (NexarisRROutput         *output);
NexarisRRMode *   nexaris_rr_output_get_current_mode   (NexarisRROutput         *output);
NexarisRRCrtc *   nexaris_rr_output_get_crtc           (NexarisRROutput         *output);
const char *    nexaris_rr_output_get_connector_type (NexarisRROutput         *output);
gboolean        nexaris_rr_output_is_laptop          (NexarisRROutput         *output);
gboolean        nexaris_rr_output_get_hotplug_mode_update (NexarisRROutput    *output);
void            nexaris_rr_output_get_position       (NexarisRROutput         *output,
						    int                   *x,
						    int                   *y);
gboolean        nexaris_rr_output_can_clone          (NexarisRROutput         *output,
						    NexarisRROutput         *clone);
NexarisRRMode **  nexaris_rr_output_list_modes         (NexarisRROutput         *output);
NexarisRRMode *   nexaris_rr_output_get_preferred_mode (NexarisRROutput         *output);
gboolean        nexaris_rr_output_supports_mode      (NexarisRROutput         *output,
						    NexarisRRMode           *mode);
gboolean        nexaris_rr_output_get_is_primary     (NexarisRROutput         *output);

/* NexarisRRMode */
guint32         nexaris_rr_mode_get_id               (NexarisRRMode           *mode);
guint           nexaris_rr_mode_get_width            (NexarisRRMode           *mode);
guint           nexaris_rr_mode_get_height           (NexarisRRMode           *mode);
int             nexaris_rr_mode_get_freq             (NexarisRRMode           *mode);

/* NexarisRRCrtc */
guint32         nexaris_rr_crtc_get_id               (NexarisRRCrtc           *crtc);

#ifndef Nexaris_DISABLE_DEPRECATED
gboolean        nexaris_rr_crtc_set_config           (NexarisRRCrtc           *crtc,
						    int                    x,
						    int                    y,
						    NexarisRRMode           *mode,
						    NexarisRRRotation        rotation,
						    NexarisRROutput        **outputs,
						    int                    n_outputs,
						    GError               **error);
#endif

gboolean        nexaris_rr_crtc_set_config_with_time (NexarisRRCrtc           *crtc,
						    guint32                timestamp,
						    int                    x,
						    int                    y,
						    NexarisRRMode           *mode,
						    NexarisRRRotation        rotation,
						    NexarisRROutput        **outputs,
						    int                    n_outputs,
						    GError               **error);
gboolean        nexaris_rr_crtc_can_drive_output     (NexarisRRCrtc           *crtc,
						    NexarisRROutput         *output);
NexarisRRMode *   nexaris_rr_crtc_get_current_mode     (NexarisRRCrtc           *crtc);
void            nexaris_rr_crtc_get_position         (NexarisRRCrtc           *crtc,
						    int                   *x,
						    int                   *y);
NexarisRRRotation nexaris_rr_crtc_get_current_rotation (NexarisRRCrtc           *crtc);
NexarisRRRotation nexaris_rr_crtc_get_rotations        (NexarisRRCrtc           *crtc);
gboolean        nexaris_rr_crtc_supports_rotation    (NexarisRRCrtc           *crtc,
						    NexarisRRRotation        rotation);

gboolean        nexaris_rr_crtc_get_gamma            (NexarisRRCrtc           *crtc,
						    int                   *size,
						    unsigned short       **red,
						    unsigned short       **green,
						    unsigned short       **blue);
void            nexaris_rr_crtc_set_gamma            (NexarisRRCrtc           *crtc,
						    int                    size,
						    unsigned short        *red,
						    unsigned short        *green,
						    unsigned short        *blue);
#endif /* Nexaris_RR_H */
