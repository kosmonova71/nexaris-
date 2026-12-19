/*
 * Copyright (C) 2009 Sergey V. Udaltsov <svu@gnome.org>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#ifndef __NexarisKBD_STATUS_H__
#define __NexarisKBD_STATUS_H__

#include <gtk/gtk.h>
#include <libxklavier/xklavier.h>

#include <libnexaris-kbd/nexariskbd-status-icon.h>

#ifdef __cplusplus
extern "C" {
#endif

	typedef struct _NexariskbdStatus NexariskbdStatus;
	typedef struct _NexariskbdStatusPrivate NexariskbdStatusPrivate;
	typedef struct _NexariskbdStatusClass NexariskbdStatusClass;

	#define NexarisKBD_TYPE_STATUS             (nexariskbd_status_get_type ())
	#define NexarisKBD_STATUS(obj)             (G_TYPE_CHECK_INSTANCE_CAST ((obj), NexarisKBD_TYPE_STATUS, NexariskbdStatus))
	#define NexarisKBD_STATUS_CLASS(obj)       (G_TYPE_CHECK_CLASS_CAST ((obj), NexarisKBD_TYPE_STATUS,  NexariskbdStatusClass))
	#define NexarisKBD_IS_STATUS(obj)          (G_TYPE_CHECK_INSTANCE_TYPE ((obj), NexarisKBD_TYPE_STATUS))
	#define NexarisKBD_IS_STATUS_CLASS(obj)    (G_TYPE_CHECK_CLASS_TYPE ((obj), NexarisKBD_TYPE_STATUS))
	#define NexarisKBD_STATUS_GET_CLASS(obj)   (G_TYPE_INSTANCE_GET_CLASS ((obj), NexarisKBD_TYPE_STATUS, NexariskbdStatusClass))

	struct _NexariskbdStatus {
		GObject parent;
		NexariskbdStatusPrivate *priv;
	};

	struct _NexariskbdStatusClass {
		GObjectClass parent_class;
	};

	extern GType nexariskbd_status_get_type (void);

	extern NexariskbdStatus *nexariskbd_status_new (void);

	extern NexariskbdStatusIcon *nexariskbd_status_get_icon (NexariskbdStatus *gki);

	extern void nexariskbd_status_reinit_ui (NexariskbdStatus * gki);

	extern void nexariskbd_status_set_angle (NexariskbdStatus * gki,
					   gdouble angle);

	extern XklEngine *nexariskbd_status_get_xkl_engine (void);

	extern gchar **nexariskbd_status_get_group_names (void);

	extern gchar *nexariskbd_status_get_image_filename (guint group);

	extern void
	 nexariskbd_status_set_tooltips_format (const gchar str[]);

#ifdef __cplusplus
}
#endif
#endif
