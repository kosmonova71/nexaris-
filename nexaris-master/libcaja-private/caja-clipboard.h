/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* fm-directory-view.h
 *
 * Copyright (C) 1999, 2000  Free Software Foundaton
 * Copyright (C) 2000  Eazel, Inc.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * Author: Rebecca Schulman <rebecka@eazel.com>
 */

#ifndef CAJA_CLIPBOARD_H
#define CAJA_CLIPBOARD_H

#include <gtk/gtk.h>

/* Mime type of the clipboard target that carries the list of copied
 * files ("copy"/"cut" marker line followed by one uri per line).
 * Replaces the GTK3 "x-special/nexaris-copied-files" GdkAtom. */
#define CAJA_COPIED_FILES_MIME_TYPE "x-special/nexaris-copied-files"

/* GTK4 port note: the GTK3 versions of these functions merged Cut/Copy/
 * Paste/Select All GtkAction entries into the window's GtkUIManager when
 * the editable/text view gained focus.  GtkUIManager and GtkAction are
 * gone in GTK4; clipboard menu items are now plain GActions handled by
 * the window, and GtkEditable/GtkTextView provide cut/copy/paste
 * functionality natively.  These setup functions are kept for API
 * compatibility and currently only validate their arguments. */
void caja_clipboard_set_up_editable            (GtkEditable        *target);
void caja_clipboard_set_up_text_view           (GtkTextView        *target);
void caja_clipboard_clear_if_colliding_uris    (GtkWidget          *widget,
        const GList        *item_uris,
        const char         *copied_files_mime_type);
GdkClipboard* caja_clipboard_get                (GtkWidget          *widget);

/* Parses a CAJA_COPIED_FILES_MIME_TYPE clipboard payload
 * ("copy\n" or "cut\n" followed by one uri per line) into a list of
 * uri strings.  Returns NULL if the payload is not in the expected
 * format.  GTK4 replacement for
 * caja_clipboard_get_uri_list_from_selection_data(). */
GList* caja_clipboard_get_uri_list_from_data
(const char          *data,
 gsize                length,
 gboolean            *cut);

#endif /* CAJA_CLIPBOARD_H */
