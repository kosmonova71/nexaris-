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

#ifndef __NexarisKBD_KEYBOARD_CONFIG_H__
#define __NexarisKBD_KEYBOARD_CONFIG_H__

#include <X11/Xlib.h>
#include <glib.h>
#include <gio/gio.h>
#include <libxklavier/xklavier.h>

extern const gchar NexarisKBD_KEYBOARD_CONFIG_KEY_MODEL[];
extern const gchar NexarisKBD_KEYBOARD_CONFIG_KEY_LAYOUTS[];
extern const gchar NexarisKBD_KEYBOARD_CONFIG_KEY_OPTIONS[];

/*
 * Keyboard Configuration
 */
typedef struct _NexariskbdKeyboardConfig NexariskbdKeyboardConfig;
struct _NexariskbdKeyboardConfig {
	gchar *model;
	gchar **layouts_variants;
	gchar **options;

	/* private, transient */
	GSettings *settings;
	gulong config_listener_id;
	XklEngine *engine;
};

/*
 * NexariskbdKeyboardConfig functions
 */
extern void nexariskbd_keyboard_config_init (NexariskbdKeyboardConfig * kbd_config,
				       XklEngine * engine);
extern void nexariskbd_keyboard_config_term (NexariskbdKeyboardConfig * kbd_config);

extern void nexariskbd_keyboard_config_load_from_gsettings (NexariskbdKeyboardConfig *
						  kbd_config,
						  NexariskbdKeyboardConfig *
						  kbd_config_default);

extern void nexariskbd_keyboard_config_save_to_gsettings (NexariskbdKeyboardConfig *
						kbd_config);

extern void nexariskbd_keyboard_config_load_from_x_initial (NexariskbdKeyboardConfig *
						      kbd_config,
						      XklConfigRec * buf);

extern void nexariskbd_keyboard_config_load_from_x_current (NexariskbdKeyboardConfig *
						      kbd_config,
						      XklConfigRec * buf);

extern void nexariskbd_keyboard_config_start_listen (NexariskbdKeyboardConfig *
					       kbd_config,
					       GCallback func,
					       gpointer user_data);

extern void nexariskbd_keyboard_config_stop_listen (NexariskbdKeyboardConfig *
					      kbd_config);

extern gboolean nexariskbd_keyboard_config_equals (NexariskbdKeyboardConfig *
					     kbd_config1,
					     NexariskbdKeyboardConfig *
					     kbd_config2);

extern gboolean nexariskbd_keyboard_config_activate (NexariskbdKeyboardConfig *
					       kbd_config);

extern const gchar *nexariskbd_keyboard_config_merge_items (const gchar * parent,
						      const gchar * child);

extern gboolean nexariskbd_keyboard_config_split_items (const gchar * merged,
						  gchar ** parent,
						  gchar ** child);

extern gboolean nexariskbd_keyboard_config_get_descriptions (XklConfigRegistry *
						       config_registry,
						       const gchar * name,
						       gchar **
						       layout_short_descr,
						       gchar **
						       layout_descr,
						       gchar **
						       variant_short_descr,
						       gchar **
						       variant_descr);

extern const gchar *nexariskbd_keyboard_config_format_full_layout (const gchar
							     *
							     layout_descr,
							     const gchar *
							     variant_descr);

extern gchar *nexariskbd_keyboard_config_to_string (const NexariskbdKeyboardConfig *
					      config);

extern gchar
    **nexariskbd_keyboard_config_add_default_switch_option_if_necessary (gchar **
								  layouts_list,
								  gchar **
								  options_list,
								  gboolean
								  *
								  was_appended);

#endif
