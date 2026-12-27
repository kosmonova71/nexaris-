/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*-
 *
 * Copyright (C) 2020 William Wold <wm@wmww.sh>
 * Copyright (C) 2020-2021 Nexaris Developers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 */

#include "config.h"

#ifndef HAVE_WAYLAND
#error file should only be built when HAVE_WAYLAND is enabled
#endif

#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>

#include <gtk4-layer-shell/gtk4-layer-shell.h>

#include "wayland.h"

static gboolean
layer_shell_supported (void)
{
	static gint supported = -1;

	if (supported < 0)
		supported = gtk_layer_is_supported ();

	return supported;
}

void wayland_init_notification (GtkWindow* nw)
{
	if (!layer_shell_supported ())
		return;

	gtk_layer_init_for_window (nw);
	gtk_layer_set_layer (nw, GTK_LAYER_SHELL_LAYER_TOP);
	gtk_layer_set_namespace (nw, "notification");
}

void wayland_move_notification (GtkWindow* nw, int x, int y)
{
	if (!layer_shell_supported ())
		return;

	GdkSurface *surface = gtk_native_get_surface (GTK_NATIVE (nw));
	GdkDisplay *display;
	GdkMonitor *monitor;
	GdkRectangle workarea;

	if (surface == NULL)
		return;

	display = gdk_surface_get_display (surface);
	monitor = gdk_display_get_monitor_at_surface (display, surface);
	if (monitor == NULL)
	{
		/* GTK4 has no primary-monitor concept; use the first monitor */
		GListModel *monitors = gdk_display_get_monitors (display);
		if (monitors == NULL || g_list_model_get_n_items (monitors) == 0)
			return;
		monitor = g_list_model_get_item (monitors, 0);
		gdk_monitor_get_geometry (monitor, &workarea);
		g_object_unref (monitor);
	}
	else
	{
		gdk_monitor_get_geometry (monitor, &workarea);
	}
	GtkRequisition  req;
	gtk_widget_get_preferred_size (GTK_WIDGET (nw), NULL, &req);
	int left_gap = x - workarea.x;
	int top_gap = y - workarea.y;
	int right_gap = workarea.x + workarea.width - x - req.width;
	int bottom_gap = workarea.y + workarea.height - y - req.height;

	if (left_gap < 0) left_gap = 0;
	if (right_gap < 0) right_gap = 0;
	if (top_gap < 0) top_gap = 0;
	if (bottom_gap < 0) bottom_gap = 0;

	if (left_gap < right_gap)
	{
		gtk_layer_set_anchor (nw, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
		gtk_layer_set_anchor (nw, GTK_LAYER_SHELL_EDGE_RIGHT, FALSE);
		gtk_layer_set_margin (nw, GTK_LAYER_SHELL_EDGE_LEFT, left_gap);
		gtk_layer_set_margin (nw, GTK_LAYER_SHELL_EDGE_RIGHT, 0);
	}
	else
	{
		gtk_layer_set_anchor (nw, GTK_LAYER_SHELL_EDGE_LEFT, FALSE);
		gtk_layer_set_anchor (nw, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
		gtk_layer_set_margin (nw, GTK_LAYER_SHELL_EDGE_LEFT, 0);
		gtk_layer_set_margin (nw, GTK_LAYER_SHELL_EDGE_RIGHT, right_gap);
	}

	if (top_gap < bottom_gap)
	{
		gtk_layer_set_anchor (nw, GTK_LAYER_SHELL_EDGE_TOP, TRUE);
		gtk_layer_set_anchor (nw, GTK_LAYER_SHELL_EDGE_BOTTOM, FALSE);
		gtk_layer_set_margin (nw, GTK_LAYER_SHELL_EDGE_TOP, top_gap);
		gtk_layer_set_margin (nw, GTK_LAYER_SHELL_EDGE_BOTTOM, 0);
	}
	else
	{
		gtk_layer_set_anchor (nw, GTK_LAYER_SHELL_EDGE_TOP, FALSE);
		gtk_layer_set_anchor (nw, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
		gtk_layer_set_margin (nw, GTK_LAYER_SHELL_EDGE_TOP, 0);
		gtk_layer_set_margin (nw, GTK_LAYER_SHELL_EDGE_BOTTOM, bottom_gap);
	}
}
