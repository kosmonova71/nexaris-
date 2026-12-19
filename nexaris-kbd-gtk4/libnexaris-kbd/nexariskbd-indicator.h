/*
 * Copyright (C) 2006 Sergey V. Udaltsov <svu@gnome.org>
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

#ifndef __NexarisKBD_INDICATOR_H__
#define __NexarisKBD_INDICATOR_H__

#include <gtk/gtk.h>

#include <libxklavier/xklavier.h>

#ifdef __cplusplus
extern "C" {
#endif

	typedef struct _NexariskbdIndicator NexariskbdIndicator;
	typedef struct _NexariskbdIndicatorPrivate NexariskbdIndicatorPrivate;
	typedef struct _NexariskbdIndicatorClass NexariskbdIndicatorClass;

#define NexarisKBD_TYPE_INDICATOR             (nexariskbd_indicator_get_type ())
#define NexarisKBD_INDICATOR(obj)             (G_TYPE_CHECK_INSTANCE_CAST ((obj), NexarisKBD_TYPE_INDICATOR, NexariskbdIndicator))
#define NexarisKBD_INDICATOR_CLASS(obj)       (G_TYPE_CHECK_CLASS_CAST ((obj), NexarisKBD_TYPE_INDICATOR,  NexariskbdIndicatorClass))
#define NexarisKBD_IS_INDICATOR(obj)          (G_TYPE_CHECK_INSTANCE_TYPE ((obj), NexarisKBD_TYPE_INDICATOR))
#define NexarisKBD_IS_INDICATOR_CLASS(obj)    (G_TYPE_CHECK_CLASS_TYPE ((obj), NexarisKBD_TYPE_INDICATOR))
#define NexarisKBD_INDICATOR_GET_CLASS(obj)   (G_TYPE_INSTANCE_GET_CLASS ((obj), NexarisKBD_TYPE_INDICATOR, NexariskbdIndicatorClass))

	struct _NexariskbdIndicator {
		GtkWidget parent;
		NexariskbdIndicatorPrivate *priv;
	};

	struct _NexariskbdIndicatorClass {
		GtkWidgetClass parent_class;

		void (*reinit_ui) (NexariskbdIndicator * gki);
	};

	extern GType nexariskbd_indicator_get_type (void);

	extern GtkWidget *nexariskbd_indicator_new (void);

	extern void nexariskbd_indicator_reinit_ui (NexariskbdIndicator * gki);

	extern void nexariskbd_indicator_set_angle (NexariskbdIndicator * gki,
					      gdouble angle);

	extern XklEngine *nexariskbd_indicator_get_xkl_engine (void);

	extern gchar **nexariskbd_indicator_get_group_names (void);

	extern gchar *nexariskbd_indicator_get_image_filename (guint group);

	extern gdouble nexariskbd_indicator_get_max_width_height_ratio (void);

	extern void
	 nexariskbd_indicator_set_parent_tooltips (NexariskbdIndicator *
					     gki, gboolean ifset);

	extern void
	 nexariskbd_indicator_set_tooltips_format (const gchar str[]);

#ifdef __cplusplus
}
#endif
#endif
