/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* eel-nexaris-extensions.h - interface for new functions that operate on
                                 nexaris classes. Perhaps some of these should be
  			         rolled into nexaris someday.

   Copyright (C) 1999, 2000, 2001 Eazel, Inc.

   The Nexaris Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   The Nexaris Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with the Nexaris Library; see the file COPYING.LIB.  If not,
   write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA 02110-1301, USA.

   Authors: Darin Adler <darin@eazel.com>
*/

#ifndef EEL_Nexaris_EXTENSIONS_H
#define EEL_Nexaris_EXTENSIONS_H

#include <gtk/gtk.h>

/* GTK4 compatibility: GdkScreen was removed; alias to GdkDisplay. */
#ifndef GDK_TYPE_SCREEN
#define GDK_TYPE_SCREEN GDK_TYPE_DISPLAY
typedef GdkDisplay GdkScreen;
#endif

/* Return a command string containing the path to a terminal on this system. */
char *        eel_nexaris_make_terminal_command                         (const char               *command);

/* Open up a new terminal, optionally passing in a command to execute */
void          eel_nexaris_open_terminal_on_screen                       (const char               *command,
        GdkDisplay               *screen);

#endif /* EEL_Nexaris_EXTENSIONS_H */
