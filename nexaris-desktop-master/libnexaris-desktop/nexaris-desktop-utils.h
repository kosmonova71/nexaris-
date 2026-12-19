/* -*- Mode: C; c-set-style: linux indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */
/* nexaris-ditem.h - Utilities for the nexaris  Desktop

   Copyright (C) 1998 Tom Tromey
   All rights reserved.

   This file is part of the nexaris  Library.

   The nexaris  Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   The nexaris  Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with the nexaris  Library; see the file COPYING.LIB.  If not,
   write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA  02110-1301, USA.  */
/*
  @NOTATION@
  */

#ifndef Nexaris_DESKTOP_UTILS_H
#define Nexaris_DESKTOP_UTILS_H

#ifndef Nexaris_DESKTOP_USE_UNSTABLE_API
#error    nexaris-desktop-utils is unstable API. You must define Nexaris_DESKTOP_USE_UNSTABLE_API before including nexaris-desktop-utils.h
#endif

#include <glib.h>
#include <gdk/gdk.h>
#include <gtk/gtk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

/* GTK4 compatibility: GdkScreen was removed in GTK4. */
#ifdef GDK_TYPE_SURFACE
typedef GdkDisplay GdkScreen;
#endif

G_BEGIN_DECLS

/* prepend the terminal command to a vector */
void nexaris_desktop_prepend_terminal_to_vector (int *argc, char ***argv);

/* replace gdk_spawn_command_line_on_screen, not available in GTK3 */
gboolean nexaris_gdk_spawn_command_line_on_screen (GdkScreen *screen, const gchar *command, GError **error);

void
nexaris_desktop_gtk_style_get_light_color (GtkStyleContext *style,
                                         GtkStateFlags    state,
                                         GdkRGBA         *color);

void
nexaris_desktop_gtk_style_get_dark_color (GtkStyleContext *style,
                                        GtkStateFlags    state,
                                        GdkRGBA         *color);

/* Icon utilities */
char *nexaris_desktop_icon_remove_extension (const char *icon);

char *nexaris_desktop_find_icon (GtkIconTheme  *icon_theme,
                                 const char    *icon_name,
                                 int            size);

GdkPixbuf *nexaris_desktop_load_icon (GtkIconTheme  *icon_theme,
                                      const char    *icon_name,
                                      int            size,
                                      int            desired_width,
                                      int            desired_height,
                                      char         **error_msg);

G_END_DECLS

#endif /* Nexaris_DESKTOP_UTILS_H */
