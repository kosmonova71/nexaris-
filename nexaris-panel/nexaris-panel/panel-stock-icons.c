/*
 * panel-stock-icons.c panel stock icons registration
 *
 * Copyright (C) 2002 Sun Microsystems, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * Authors:
 *	Mark McLoughlin <mark@skynet.ie>
 */

#include <config.h>

#include "panel-stock-icons.h"

#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include "panel-icon-names.h"
#include "panel-schemas.h"

/* GTK4 removed gtk_icon_size_register(); icon sizes are fixed
 * enum values now. */
static GtkIconSize panel_menu_icon_size = GTK_ICON_SIZE_NORMAL;
static GtkIconSize panel_menu_bar_icon_size = GTK_ICON_SIZE_NORMAL;
static GtkIconSize panel_add_to_icon_size = GTK_ICON_SIZE_NORMAL;

GtkIconSize
panel_menu_icon_get_size (void)
{
	return panel_menu_icon_size;
}

GtkIconSize
panel_menu_bar_icon_get_size (void)
{
	return panel_menu_bar_icon_size;
}

GtkIconSize panel_add_to_icon_get_size(void)
{
	return panel_add_to_icon_size;
}


void
panel_init_stock_icons_and_items (void)
{
	GSettings      *settings;
	gint		icon_size;

	settings = g_settings_new (PANEL_MENU_BAR_SCHEMA);

	icon_size = g_settings_get_enum (settings, "item-icon-size");
	if (icon_size > 0)
		panel_menu_icon_size = GTK_ICON_SIZE_LARGE;

	icon_size = g_settings_get_enum (settings, "icon-size");
	if (icon_size > 0)
		panel_menu_bar_icon_size = GTK_ICON_SIZE_LARGE;

	g_object_unref (settings);
}
