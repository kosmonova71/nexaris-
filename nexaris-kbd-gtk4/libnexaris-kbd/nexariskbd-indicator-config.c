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

#include <config.h>

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <X11/keysym.h>

#include <pango/pango.h>

#include <glib/gi18n-lib.h>
#include <gdk/x11/gdkx.h>

#include <nexariskbd-keyboard-config.h>
#include <nexariskbd-indicator-config.h>

#include <nexariskbd-config-private.h>

/**
 * NexariskbdIndicatorConfig:
 */
#define NexarisKBD_INDICATOR_CONFIG_SCHEMA  NexarisKBD_CONFIG_SCHEMA ".indicator"

const gchar NexarisKBD_INDICATOR_CONFIG_KEY_SHOW_FLAGS[] = "show-flags";
const gchar NexarisKBD_INDICATOR_CONFIG_KEY_SECONDARIES[] = "secondary";
const gchar NexarisKBD_INDICATOR_CONFIG_KEY_FONT_FAMILY[] = "font-family";
const gchar NexarisKBD_INDICATOR_CONFIG_KEY_FOREGROUND_COLOR[] = "foreground-color";
const gchar NexarisKBD_INDICATOR_CONFIG_KEY_BACKGROUND_COLOR[] = "background-color";

/*
 * static applet config functions
 */
static void
nexariskbd_indicator_config_load_font (NexariskbdIndicatorConfig * ind_config)
{
	ind_config->font_family =
	    g_settings_get_string (ind_config->settings,
				   NexarisKBD_INDICATOR_CONFIG_KEY_FONT_FAMILY);

	if (ind_config->font_family == NULL ||
	    ind_config->font_family[0] == '\0') {
		GSettings *interface_settings;

		g_free (ind_config->font_family);
		interface_settings = g_settings_new ("org.nexaris.interface");
		ind_config->font_family =
		    g_settings_get_string (interface_settings, "font-name");
		g_object_unref (interface_settings);

		if (ind_config->font_family == NULL ||
		    ind_config->font_family[0] == '\0')
			ind_config->font_family = g_strdup ("Sans");
	}
	xkl_debug (150, "font: [%s]\n", ind_config->font_family);

}

static void
nexariskbd_indicator_config_load_colors (NexariskbdIndicatorConfig * ind_config)
{
	ind_config->foreground_color =
	    g_settings_get_string (ind_config->settings,
	                           NexarisKBD_INDICATOR_CONFIG_KEY_FOREGROUND_COLOR);


	ind_config->background_color =
	    g_settings_get_string (ind_config->settings,
				     NexarisKBD_INDICATOR_CONFIG_KEY_BACKGROUND_COLOR);
}

void
nexariskbd_indicator_config_refresh_style (NexariskbdIndicatorConfig * ind_config)
{
	g_free (ind_config->font_family);
	g_free (ind_config->foreground_color);
	g_free (ind_config->background_color);
	nexariskbd_indicator_config_load_font (ind_config);
	nexariskbd_indicator_config_load_colors (ind_config);
}

gchar *
nexariskbd_indicator_config_get_images_file (NexariskbdIndicatorConfig *
				       ind_config,
				       NexariskbdKeyboardConfig *
				       kbd_config, int group)
{
	char *image_file = NULL;
	GtkIconPaintable *icon = NULL;

	if (!ind_config->show_flags)
		return NULL;

	if ((kbd_config->layouts_variants != NULL) &&
	    (g_strv_length (kbd_config->layouts_variants) > group)) {
		char *full_layout_name =
		    kbd_config->layouts_variants[group];

		if (full_layout_name != NULL) {
			char *l, *v;
			nexariskbd_keyboard_config_split_items (full_layout_name,
							  &l, &v);
			if (l != NULL) {
				/* probably there is something in theme? */
				icon = gtk_icon_theme_lookup_icon
				    (ind_config->icon_theme, l, NULL, 48, 1,
				     GTK_TEXT_DIR_LTR, 0);

				/* Unbelievable but happens */
				if (icon != NULL &&
				    gtk_icon_paintable_get_file (icon) == NULL) {
					g_object_unref (icon);
					icon = NULL;
				}
			}
		}
	}
	/* fallback to the default value */
	if (icon == NULL) {
		icon = gtk_icon_theme_lookup_icon
		    (ind_config->icon_theme, "dialog-error", NULL, 48, 1,
		     GTK_TEXT_DIR_LTR, 0);
	}
	if (icon != NULL) {
		GFile *file = gtk_icon_paintable_get_file (icon);

		if (file != NULL) {
			image_file = g_file_get_path (file);
			g_object_unref (file);
		}
		g_object_unref (icon);
	}

	return image_file;
}

void
nexariskbd_indicator_config_load_image_filenames (NexariskbdIndicatorConfig *
					    ind_config,
					    NexariskbdKeyboardConfig *
					    kbd_config)
{
	int i;
	ind_config->image_filenames = NULL;

	if (!ind_config->show_flags)
		return;

	for (i = xkl_engine_get_max_num_groups (ind_config->engine);
	     --i >= 0;) {
		gchar *image_file =
		    nexariskbd_indicator_config_get_images_file (ind_config,
							   kbd_config,
							   i);
		ind_config->image_filenames =
		    g_slist_prepend (ind_config->image_filenames,
				     image_file);
	}
}

void
nexariskbd_indicator_config_free_image_filenames (NexariskbdIndicatorConfig *
					    ind_config)
{
	while (ind_config->image_filenames) {
		if (ind_config->image_filenames->data)
			g_free (ind_config->image_filenames->data);
		ind_config->image_filenames =
		    g_slist_delete_link (ind_config->image_filenames,
					 ind_config->image_filenames);
	}
}

void
nexariskbd_indicator_config_init (NexariskbdIndicatorConfig * ind_config,
			       XklEngine * engine)
{
	gchar *sp;

	memset (ind_config, 0, sizeof (*ind_config));
	ind_config->settings = g_settings_new (NexarisKBD_INDICATOR_CONFIG_SCHEMA);
	ind_config->engine = engine;

	ind_config->icon_theme =
	    gtk_icon_theme_get_for_display (gdk_display_get_default ());

	gtk_icon_theme_add_search_path (ind_config->icon_theme,
					g_build_filename (g_get_home_dir
							  (),
							  ".icons/flags",
							  NULL));
	gtk_icon_theme_add_search_path (ind_config->icon_theme,
					g_build_filename (DATADIR,
							  "pixmaps/flags",
							  NULL));
	gtk_icon_theme_add_search_path (ind_config->icon_theme,
					g_build_filename (DATADIR,
							  "icons/flags",
							  NULL));
}

void
nexariskbd_indicator_config_term (NexariskbdIndicatorConfig * ind_config)
{
	g_free (ind_config->font_family);
	ind_config->font_family = NULL;

	g_free (ind_config->foreground_color);
	ind_config->foreground_color = NULL;

	g_free (ind_config->background_color);
	ind_config->background_color = NULL;

	ind_config->icon_theme = NULL;

	nexariskbd_indicator_config_free_image_filenames (ind_config);

	g_object_unref (ind_config->settings);
	ind_config->settings = NULL;
}

void
nexariskbd_indicator_config_load_from_gsettings (NexariskbdIndicatorConfig * ind_config)
{
	ind_config->secondary_groups_mask =
	    g_settings_get_int (ind_config->settings,
				NexarisKBD_INDICATOR_CONFIG_KEY_SECONDARIES);

	ind_config->show_flags =
	    g_settings_get_boolean (ind_config->settings,
				 NexarisKBD_INDICATOR_CONFIG_KEY_SHOW_FLAGS);

	nexariskbd_indicator_config_load_font (ind_config);
	nexariskbd_indicator_config_load_colors (ind_config);

}

void
nexariskbd_indicator_config_save_to_gsettings (NexariskbdIndicatorConfig * ind_config)
{
	g_settings_delay (ind_config->settings);

	g_settings_set_int (ind_config->settings,
				  NexarisKBD_INDICATOR_CONFIG_KEY_SECONDARIES,
				  ind_config->secondary_groups_mask);
	g_settings_set_boolean (ind_config->settings,
				   NexarisKBD_INDICATOR_CONFIG_KEY_SHOW_FLAGS,
				   ind_config->show_flags);

	g_settings_apply (ind_config->settings);
}

void
nexariskbd_indicator_config_activate (NexariskbdIndicatorConfig * ind_config)
{
	xkl_engine_set_secondary_groups_mask (ind_config->engine,
					      ind_config->secondary_groups_mask);
}

/**
 * nexariskbd_indicator_config_start_listen:
 * @func: (scope notified): a function to call when settings are changed
 */
void
nexariskbd_indicator_config_start_listen (NexariskbdIndicatorConfig *
				    ind_config,
				    GCallback func,
				    gpointer user_data)
{
	ind_config->config_listener_id =
	    g_signal_connect (ind_config->settings, "changed", func,
			      user_data);
}

void
nexariskbd_indicator_config_stop_listen (NexariskbdIndicatorConfig * ind_config)
{
#if GLIB_CHECK_VERSION(2,62,0)
	g_clear_signal_handler (&ind_config->config_listener_id,
	                        ind_config->settings);
#else
	if (ind_config->config_listener_id != 0) {
		g_signal_handler_disconnect (ind_config->settings,
					     ind_config->config_listener_id);
		ind_config->config_listener_id = 0;
	}
#endif
}
