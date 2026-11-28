/*
 * panel-force-quit-stub.c: GTK4 stub for the X11 force-quit popup.
 *
 * The original panel-force-quit.c relies on GdkScreen/GdkWindow grabs
 * and XInput2 raw events, none of which exist in GTK4. Until it is
 * properly ported, panel_force_quit() is a no-op.
 *
 * Copyright (C) 2012-2021 MATE Developers
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 */

#include <glib.h>

#include "panel-force-quit.h"

void
panel_force_quit (GdkDisplay *display,
		  guint       time)
{
	g_warning ("Force quit is not yet supported on GTK4");
}
