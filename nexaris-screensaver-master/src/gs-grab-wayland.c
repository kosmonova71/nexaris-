/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2012-2021 nexaris  Developers
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * Wayland port: there is no way for a client to grab input globally.
 * Input grabbing is handled by the compositor: while a saver surface
 * has keyboard interactivity it receives all keys, and while the
 * session is locked (ext-session-lock-v1) all input goes to the lock
 * surfaces.  These functions are therefore no-ops that report success.
 */

#include "config.h"

#include <glib-object.h>

#include "gs-grab.h"
#include "gs-debug.h"

struct GSGrabPrivate
{
	gboolean grabbed;
};

G_DEFINE_TYPE_WITH_PRIVATE (GSGrab, gs_grab, G_TYPE_OBJECT)

static void
gs_grab_class_init (GSGrabClass *klass)
{
}

static void
gs_grab_init (GSGrab *grab)
{
	grab->priv = gs_grab_get_instance_private (grab);
}

GSGrab *
gs_grab_new (void)
{
	return g_object_new (GS_TYPE_GRAB, NULL);
}

void
gs_grab_release (GSGrab  *grab,
                 gboolean flush)
{
	g_return_if_fail (GS_IS_GRAB (grab));

	grab->priv->grabbed = FALSE;
}

gboolean
gs_grab_grab_window (GSGrab     *grab,
                     GdkWindow  *window,
                     GdkDisplay *display,
                     gboolean    no_pointer_grab,
                     gboolean    hide_cursor)
{
	g_return_val_if_fail (GS_IS_GRAB (grab), FALSE);

	grab->priv->grabbed = TRUE;
	return TRUE;
}

gboolean
gs_grab_grab_root (GSGrab    *grab,
                   gboolean   no_pointer_grab,
                   gboolean   hide_cursor)
{
	return gs_grab_grab_window (grab, NULL, NULL,
	                            no_pointer_grab, hide_cursor);
}

gboolean
gs_grab_grab_offscreen (GSGrab    *grab,
                        gboolean   no_pointer_grab,
                        gboolean   hide_cursor)
{
	return gs_grab_grab_window (grab, NULL, NULL,
	                            no_pointer_grab, hide_cursor);
}

void
gs_grab_move_to_window (GSGrab     *grab,
                        GdkWindow  *window,
                        GdkDisplay *display,
                        gboolean    no_pointer_grab,
                        gboolean    hide_cursor)
{
	g_return_if_fail (GS_IS_GRAB (grab));
}

void
gs_grab_reset (GSGrab *grab)
{
	g_return_if_fail (GS_IS_GRAB (grab));
}
