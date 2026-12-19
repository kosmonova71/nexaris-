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
 * Wayland port: the X11 fade was implemented by drawing translucent
 * black over the root window through the X composite extension.  On
 * Wayland there is no equivalent client-side mechanism, so the fade
 * is a no-op that immediately reports completion.
 */

#include "config.h"

#include <glib-object.h>

#include "gs-fade.h"
#include "gs-debug.h"

struct GSFadePrivate
{
	guint     active;
	gboolean  enabled;
};

G_DEFINE_TYPE_WITH_PRIVATE (GSFade, gs_fade, G_TYPE_OBJECT)

static void
gs_fade_class_init (GSFadeClass *klass)
{
}

static void
gs_fade_init (GSFade *fade)
{
	fade->priv = gs_fade_get_instance_private (fade);
	fade->priv->enabled = TRUE;
}

GSFade *
gs_fade_new (void)
{
	return g_object_new (GS_TYPE_FADE, NULL);
}

static gboolean
fade_done_idle (gpointer data)
{
	GSFade        *fade = data;
	GSFadeDoneFunc  done_cb;
	gpointer        done_data;

	fade->priv->active = 0;

	done_cb = g_object_get_data (G_OBJECT (fade), "done-cb");
	done_data = g_object_get_data (G_OBJECT (fade), "done-data");

	if (done_cb != NULL)
	{
		done_cb (fade, done_data);
	}

	return G_SOURCE_REMOVE;
}

void
gs_fade_async (GSFade        *fade,
               guint          timeout,
               GSFadeDoneFunc done_cb,
               gpointer       data)
{
	g_return_if_fail (GS_IS_FADE (fade));

	if (fade->priv->active != 0)
	{
		g_source_remove (fade->priv->active);
	}

	g_object_set_data (G_OBJECT (fade), "done-cb", done_cb);
	g_object_set_data (G_OBJECT (fade), "done-data", data);

	fade->priv->active = g_timeout_add (0, fade_done_idle, fade);
}

void
gs_fade_sync (GSFade *fade,
              guint   timeout)
{
	g_return_if_fail (GS_IS_FADE (fade));
}

void
gs_fade_finish (GSFade *fade)
{
	g_return_if_fail (GS_IS_FADE (fade));

	if (fade->priv->active != 0)
	{
		g_source_remove (fade->priv->active);
		fade->priv->active = 0;
	}
}

void
gs_fade_reset (GSFade *fade)
{
	gs_fade_finish (fade);
}

gboolean
gs_fade_get_active (GSFade *fade)
{
	g_return_val_if_fail (GS_IS_FADE (fade), FALSE);

	return fade->priv->active != 0;
}

gboolean
gs_fade_get_enabled (GSFade *fade)
{
	g_return_val_if_fail (GS_IS_FADE (fade), FALSE);

	return fade->priv->enabled;
}

void
gs_fade_set_enabled (GSFade  *fade,
                     gboolean enabled)
{
	g_return_if_fail (GS_IS_FADE (fade));

	fade->priv->enabled = enabled;
}
