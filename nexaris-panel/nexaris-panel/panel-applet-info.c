/*
 * panel-applet-info.c
 *
 * Copyright (C) 2010 Carlos Garcia Campos <carlosgc@gnome.org>
 * Copyright (C) 2010 Vincent Untz <vuntz@gnome.org>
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
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 */

#include <config.h>

#include "panel-applet-info.h"

struct _NexarisPanelAppletInfo {
	gchar  *iid;

	gchar  *name;
	gchar  *comment;
	gchar  *icon;

	gchar **old_ids;
	gboolean x11_supported;
	gboolean wayland_supported;
};

NexarisPanelAppletInfo *
nexaris_panel_applet_info_new (const gchar  *iid,
                            const gchar  *name,
                            const gchar  *comment,
                            const gchar  *icon,
                            const gchar **old_ids,
                            gboolean      x11_supported,
                            gboolean      wayland_supported)
{
	NexarisPanelAppletInfo *info = g_slice_new0 (NexarisPanelAppletInfo);

	info->iid     = g_strdup (iid);
	info->name    = g_strdup (name);
	info->comment = g_strdup (comment);
	info->icon    = g_strdup (icon);

	/* NexarisComponent compatibility */
	if (old_ids != NULL) {
		int len;
		if ((len = g_strv_length ((gchar **) old_ids)) > 0) {
			int i;
			info->old_ids = g_new0 (gchar *, len + 1);
			for (i = 0; i < len; i++)
				info->old_ids[i] = g_strdup (old_ids[i]);
		}
	}

	info->x11_supported = x11_supported;
	info->wayland_supported = wayland_supported;

	if (!x11_supported && !wayland_supported)
		g_warning ("Applet %s has no supported platforms", name);

	return info;
}

void
nexaris_panel_applet_info_free (gpointer data)
{
	NexarisPanelAppletInfo *info = data;

	if (!info)
		return;

	g_free (info->iid);
	g_free (info->name);
	g_free (info->comment);
	g_free (info->icon);
	g_strfreev (info->old_ids);

	g_slice_free (NexarisPanelAppletInfo, info);
}

const gchar *
nexaris_panel_applet_info_get_iid (NexarisPanelAppletInfo *info)
{
	return info->iid;
}

const gchar *
nexaris_panel_applet_info_get_name (NexarisPanelAppletInfo *info)
{
	return info->name;
}

const gchar *
nexaris_panel_applet_info_get_description (NexarisPanelAppletInfo *info)
{
	return info->comment;
}

const gchar *
nexaris_panel_applet_info_get_icon (NexarisPanelAppletInfo *info)
{
	return info->icon;
}

const gchar * const *
nexaris_panel_applet_info_get_old_ids (NexarisPanelAppletInfo *info)
{
	return (const gchar * const *) info->old_ids;
}

gboolean
nexaris_panel_applet_info_get_x11_supported (NexarisPanelAppletInfo *info)
{
	return info->x11_supported;
}

gboolean
nexaris_panel_applet_info_get_wayland_supported (NexarisPanelAppletInfo *info)
{
	return info->wayland_supported;
}
