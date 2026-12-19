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

#ifndef __NexarisKBD_INDICATOR_CONFIG_H__
#define __NexarisKBD_INDICATOR_CONFIG_H__

#include <gtk/gtk.h>

#include "libnexaris-kbd/nexariskbd-keyboard-config.h"

/*
 * Indicator configuration
 */
typedef struct _NexariskbdIndicatorConfig NexariskbdIndicatorConfig;
struct _NexariskbdIndicatorConfig {
	int secondary_groups_mask;
	gboolean show_flags;

	gchar *font_family;
	gchar *foreground_color;
	gchar *background_color;

	/* private, transient */
	GSettings *settings;
	GSList *image_filenames;
	GtkIconTheme *icon_theme;
	gulong config_listener_id;
	XklEngine *engine;
};

/*
 * NexariskbdIndicatorConfig functions -
 * some of them require NexariskbdKeyboardConfig as well -
 * for loading approptiate images
 */
extern void nexariskbd_indicator_config_init (NexariskbdIndicatorConfig *
					applet_config,
					XklEngine * engine);
extern void nexariskbd_indicator_config_term (NexariskbdIndicatorConfig *
					applet_config);

extern void nexariskbd_indicator_config_load_from_gsettings (NexariskbdIndicatorConfig
						   * applet_config);
extern void nexariskbd_indicator_config_save_to_gsettings (NexariskbdIndicatorConfig *
						 applet_config);

extern void nexariskbd_indicator_config_refresh_style (NexariskbdIndicatorConfig *
						 applet_config);

extern gchar
    * nexariskbd_indicator_config_get_images_file (NexariskbdIndicatorConfig *
					     applet_config,
					     NexariskbdKeyboardConfig *
					     kbd_config, int group);

extern void nexariskbd_indicator_config_load_image_filenames (NexariskbdIndicatorConfig
							* applet_config,
							NexariskbdKeyboardConfig
							* kbd_config);
extern void nexariskbd_indicator_config_free_image_filenames (NexariskbdIndicatorConfig
							* applet_config);

/* Should be updated on Indicator/GSettings configuration change */
extern void nexariskbd_indicator_config_activate (NexariskbdIndicatorConfig *
					    applet_config);

extern void nexariskbd_indicator_config_start_listen (NexariskbdIndicatorConfig *
						applet_config,
						GCallback
						func, gpointer user_data);

extern void nexariskbd_indicator_config_stop_listen (NexariskbdIndicatorConfig *
					       applet_config);

#endif
