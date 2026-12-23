/* -*- Mode: C; indent-tabs-mode: nil; c-basic-offset: 8; tab-width: 8 -*-
 *
 * blank.c - blank screen saver
 *
 * Copyright (C) 2025 Nexaris Developers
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
 */

#include "config.h"

#include <gtk/gtk.h>

#include <glib/gi18n.h>

#include "gs-theme-window.h"

typedef struct
{
	GtkWidget parent_instance;
} BlankArea;

typedef struct
{
	GtkWidgetClass parent_class;
} BlankAreaClass;

GType blank_area_get_type (void);
G_DEFINE_TYPE (BlankArea, blank_area, GTK_TYPE_WIDGET)

static void
blank_area_snapshot (GtkWidget   *widget,
                     GtkSnapshot *snapshot)
{
	GdkRGBA         black = { 0.0, 0.0, 0.0, 1.0 };
	graphene_rect_t bounds;

	bounds = GRAPHENE_RECT_INIT (0, 0,
	                             gtk_widget_get_width (widget),
	                             gtk_widget_get_height (widget));
	gtk_snapshot_append_color (snapshot, &black, &bounds);
}

static void
blank_area_class_init (BlankAreaClass *klass)
{
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

	widget_class->snapshot = blank_area_snapshot;
}

static void
blank_area_init (BlankArea *self)
{
}

int
main (int argc, char **argv)
{
	GtkWidget *window;
	GtkWidget *area;

#ifdef ENABLE_NLS
	bindtextdomain (GETTEXT_PACKAGE, NEXARISLOCALEDIR);
# ifdef HAVE_BIND_TEXTDOMAIN_CODESET
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
# endif
	textdomain (GETTEXT_PACKAGE);
#endif

	gtk_init ();

	window = gs_theme_window_new ();
	g_signal_connect (window, "close-request",
	                  G_CALLBACK (gtk_main_quit),
	                  NULL);

	g_set_prgname ("blank");

	area = GTK_WIDGET (g_object_new (blank_area_get_type (), NULL));
	gtk_widget_set_hexpand (area, TRUE);
	gtk_widget_set_vexpand (area, TRUE);

  gtk_window_set_child (GTK_WINDOW (window), area);

  gtk_widget_set_visible (window, TRUE);

  gtk_main ();

	return 0;
}
