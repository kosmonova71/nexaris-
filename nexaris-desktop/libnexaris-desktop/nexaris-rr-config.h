/* nexaris-rr-config.h
 * -*- c-basic-offset: 4 -*-
 *
 * Copyright 2007, 2008, Red Hat, Inc.
 * Copyright 2010 Giovanni Campagna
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
#ifndef Nexaris_RR_CONFIG_H
#define Nexaris_RR_CONFIG_H

#ifndef Nexaris_DESKTOP_USE_UNSTABLE_API
#error   nexaris-rr-config.h is unstable API. You must define Nexaris_DESKTOP_USE_UNSTABLE_API before including nexaris-rr-config.h
#endif

#include "nexaris-rr.h"
#include <glib.h>
#include <glib-object.h>

typedef struct NexarisRROutputInfoPrivate NexarisRROutputInfoPrivate;
typedef struct NexarisRRConfigPrivate NexarisRRConfigPrivate;

typedef struct
{
    GObject parent;

    /*< private >*/
    NexarisRROutputInfoPrivate *priv;
} NexarisRROutputInfo;

typedef struct
{
    GObjectClass parent_class;
} NexarisRROutputInfoClass;

#define Nexaris_TYPE_RR_OUTPUT_INFO                  (nexaris_rr_output_info_get_type())
#define Nexaris_RR_OUTPUT_INFO(obj)                  (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_RR_OUTPUT_INFO, NexarisRROutputInfo))
#define Nexaris_IS_RR_OUTPUT_INFO(obj)               (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_RR_OUTPUT_INFO))
#define Nexaris_RR_OUTPUT_INFO_CLASS(klass)          (G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_TYPE_RR_OUTPUT_INFO, NexarisRROutputInfoClass))
#define Nexaris_IS_RR_OUTPUT_INFO_CLASS(klass)       (G_TYPE_CHECK_CLASS_TYPE ((klass), Nexaris_TYPE_RR_OUTPUT_INFO))
#define Nexaris_RR_OUTPUT_INFO_GET_CLASS(obj)        (G_TYPE_INSTANCE_GET_CLASS ((obj), Nexaris_TYPE_RR_OUTPUT_INFO, NexarisRROutputInfoClass))

GType nexaris_rr_output_info_get_type (void);

char *nexaris_rr_output_info_get_name (NexarisRROutputInfo *self);

gboolean nexaris_rr_output_info_is_active  (NexarisRROutputInfo *self);
void     nexaris_rr_output_info_set_active (NexarisRROutputInfo *self, gboolean active);

void nexaris_rr_output_info_get_geometry (NexarisRROutputInfo *self, int *x, int *y, int *width, int *height);
void nexaris_rr_output_info_set_geometry (NexarisRROutputInfo *self, int  x, int  y, int  width, int  height);

int  nexaris_rr_output_info_get_refresh_rate (NexarisRROutputInfo *self);
void nexaris_rr_output_info_set_refresh_rate (NexarisRROutputInfo *self, int rate);

NexarisRRRotation nexaris_rr_output_info_get_rotation (NexarisRROutputInfo *self);
void            nexaris_rr_output_info_set_rotation (NexarisRROutputInfo *self, NexarisRRRotation rotation);

gboolean nexaris_rr_output_info_is_connected     (NexarisRROutputInfo *self);
void     nexaris_rr_output_info_get_vendor       (NexarisRROutputInfo *self, gchar* vendor);
guint    nexaris_rr_output_info_get_product      (NexarisRROutputInfo *self);
guint    nexaris_rr_output_info_get_serial       (NexarisRROutputInfo *self);
double   nexaris_rr_output_info_get_aspect_ratio (NexarisRROutputInfo *self);
char    *nexaris_rr_output_info_get_display_name (NexarisRROutputInfo *self);

gboolean nexaris_rr_output_info_get_primary (NexarisRROutputInfo *self);
void     nexaris_rr_output_info_set_primary (NexarisRROutputInfo *self, gboolean primary);

int nexaris_rr_output_info_get_preferred_width  (NexarisRROutputInfo *self);
int nexaris_rr_output_info_get_preferred_height (NexarisRROutputInfo *self);

typedef struct
{
    GObject parent;

    /*< private >*/
    NexarisRRConfigPrivate *priv;
} NexarisRRConfig;

typedef struct
{
    GObjectClass parent_class;
} NexarisRRConfigClass;

#define Nexaris_TYPE_RR_CONFIG                  (nexaris_rr_config_get_type())
#define Nexaris_RR_CONFIG(obj)                  (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_RR_CONFIG, NexarisRRConfig))
#define Nexaris_IS_RR_CONFIG(obj)               (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_RR_CONFIG))
#define Nexaris_RR_CONFIG_CLASS(klass)          (G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_TYPE_RR_CONFIG, NexarisRRConfigClass))
#define Nexaris_IS_RR_CONFIG_CLASS(klass)       (G_TYPE_CHECK_CLASS_TYPE ((klass), Nexaris_TYPE_RR_CONFIG))
#define Nexaris_RR_CONFIG_GET_CLASS(obj)        (G_TYPE_INSTANCE_GET_CLASS ((obj), Nexaris_TYPE_RR_CONFIG, NexarisRRConfigClass))

GType               nexaris_rr_config_get_type     (void);

NexarisRRConfig      *nexaris_rr_config_new_current  (NexarisRRScreen  *screen,
						  GError        **error);
NexarisRRConfig      *nexaris_rr_config_new_stored   (NexarisRRScreen  *screen,
						  GError        **error);
gboolean                nexaris_rr_config_load_current (NexarisRRConfig  *self,
						      GError        **error);
gboolean                nexaris_rr_config_load_filename (NexarisRRConfig  *self,
						       const gchar    *filename,
						       GError        **error);
gboolean            nexaris_rr_config_match        (NexarisRRConfig  *config1,
						  NexarisRRConfig  *config2);
gboolean            nexaris_rr_config_equal	 (NexarisRRConfig  *config1,
						  NexarisRRConfig  *config2);
gboolean            nexaris_rr_config_save         (NexarisRRConfig  *configuration,
						  GError        **error);
void                nexaris_rr_config_sanitize     (NexarisRRConfig  *configuration);
gboolean            nexaris_rr_config_ensure_primary (NexarisRRConfig  *configuration);

gboolean	    nexaris_rr_config_apply_with_time (NexarisRRConfig  *configuration,
						     NexarisRRScreen  *screen,
						     guint32         timestamp,
						     GError        **error);

gboolean            nexaris_rr_config_apply_from_filename_with_time (NexarisRRScreen  *screen,
								   const char     *filename,
								   guint32         timestamp,
								   GError        **error);

gboolean            nexaris_rr_config_applicable   (NexarisRRConfig  *configuration,
						  NexarisRRScreen  *screen,
						  GError        **error);

gboolean            nexaris_rr_config_get_clone    (NexarisRRConfig  *configuration);
void                nexaris_rr_config_set_clone    (NexarisRRConfig  *configuration, gboolean clone);
NexarisRROutputInfo **nexaris_rr_config_get_outputs  (NexarisRRConfig  *configuration);

char *nexaris_rr_config_get_backup_filename (void);
char *nexaris_rr_config_get_intended_filename (void);

#endif
