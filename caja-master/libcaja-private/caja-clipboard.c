/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* caja-clipboard.c
 *
 * Caja Clipboard support.  For now, routines to support component cut
 * and paste.
 *
 * Copyright (C) 1999, 2000  Free Software Foundaton
 * Copyright (C) 2000, 2001  Eazel, Inc.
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
 * You should have received a copy of the GNU Library General Public
 * License along with this program; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Authors: Rebecca Schulman <rebecka@eazel.com>,
 *          Darin Adler <darin@bentspoon.com>
 */

#include <config.h>
#include "caja-clipboard.h"
#include "caja-file-utilities.h"

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Editable / text view clipboard setup                               */
/* ------------------------------------------------------------------ */

void
caja_clipboard_set_up_editable (GtkEditable *target)
{
    /* GTK4 port note: the GTK3 version merged Cut/Copy/Paste/Select All
     * GtkAction entries into the window's GtkUIManager on focus changes.
     * GtkUIManager/GtkAction are gone; clipboard handling is now done by
     * the widget itself and by plain GActions in the window, so there is
     * nothing left to set up here. */
    g_return_if_fail (GTK_IS_EDITABLE (target));
}

void
caja_clipboard_set_up_text_view (GtkTextView *target)
{
    g_return_if_fail (GTK_IS_TEXT_VIEW (target));
}

/* ------------------------------------------------------------------ */
/* Parsing of the "x-special/mate-copied-files" clipboard payload      */
/* ------------------------------------------------------------------ */

static GList *
convert_lines_to_str_list (char **lines, gboolean *cut)
{
    int i;
    GList *result;

    if (cut)
    {
        *cut = FALSE;
    }

    if (lines[0] == NULL)
    {
        return NULL;
    }

    if (strcmp (lines[0], "cut") == 0)
    {
        if (cut)
        {
            *cut = TRUE;
        }
    }
    else if (strcmp (lines[0], "copy") != 0)
    {
        return NULL;
    }

    result = NULL;
    for (i = 1; lines[i] != NULL; i++)
    {
        result = g_list_prepend (result, g_strdup (lines[i]));
    }
    return g_list_reverse (result);
}

GList*
caja_clipboard_get_uri_list_from_data (const char *data,
                                       gsize       length,
                                       gboolean   *cut)
{
    GList *items;
    char **lines;
    char *copy;

    if (data == NULL || length == 0)
    {
        return NULL;
    }

    /* Make a NUL-terminated copy of the payload. */
    copy = g_strndup (data, length);
    lines = g_strsplit (copy, "\n", 0);
    items = convert_lines_to_str_list (lines, cut);
    g_strfreev (lines);
    g_free (copy);

    return items;
}

/* ------------------------------------------------------------------ */
/* GdkClipboard access                                                 */
/* ------------------------------------------------------------------ */

GdkClipboard *
caja_clipboard_get (GtkWidget *widget)
{
    return gtk_widget_get_clipboard (widget);
}

/* ------------------------------------------------------------------ */
/* Synchronous clipboard read (GTK4 only offers async reads)          */
/* ------------------------------------------------------------------ */

typedef struct
{
    GMainLoop *loop;
    GdkClipboard *clipboard;
    const char *mime_type;
    GBytes *bytes;
} CajaClipboardSyncRead;

static void
caja_clipboard_sync_read_free_stream (GInputStream *stream)
{
    if (stream != NULL)
    {
        g_input_stream_close (stream, NULL, NULL);
        g_object_unref (stream);
    }
}

static void
caja_clipboard_sync_read_finished (GObject      *source_object,
                                   GAsyncResult *res,
                                   gpointer      user_data)
{
    CajaClipboardSyncRead *read_data;
    GInputStream *stream;
    const char *out_mime_type = NULL;
    GError *error = NULL;
    guchar buffer[8192];
    GString *accum;
    gssize n_read;

    read_data = user_data;

    stream = gdk_clipboard_read_finish (GDK_CLIPBOARD (source_object),
                                        res, &out_mime_type, &error);
    if (stream == NULL)
    {
        g_clear_error (&error);
        g_main_loop_quit (read_data->loop);
        return;
    }

    accum = g_string_new (NULL);
    while ((n_read = g_input_stream_read (stream, buffer,
                                          sizeof (buffer), NULL,
                                          &error)) > 0)
    {
        g_string_append_len (accum, (const char *) buffer, n_read);
    }
    g_clear_error (&error);

    read_data->bytes = g_string_free_to_bytes (accum);

    caja_clipboard_sync_read_free_stream (stream);
    g_main_loop_quit (read_data->loop);
}

/* Synchronously reads the given mime type from the clipboard.
 * Returns the payload bytes, or NULL if the clipboard does not offer
 * the mime type or the read failed.  GTK4 has no synchronous clipboard
 * read API, so this pumps a nested main loop like the compat
 * gtk_dialog_run() helper does. */
static GBytes *
caja_clipboard_read_bytes_sync (GdkClipboard *clipboard,
                                const char   *mime_type)
{
    GdkContentFormats *formats;
    CajaClipboardSyncRead read_data;
    const char *mime_types[2];

    formats = gdk_clipboard_get_formats (clipboard);
    if (formats == NULL ||
            !gdk_content_formats_contain_mime_type (formats, mime_type))
    {
        return NULL;
    }

    read_data.loop = g_main_loop_new (NULL, FALSE);
    read_data.clipboard = clipboard;
    read_data.mime_type = mime_type;
    read_data.bytes = NULL;

    mime_types[0] = mime_type;
    mime_types[1] = NULL;

    gdk_clipboard_read_async (clipboard, mime_types, G_PRIORITY_DEFAULT,
                              NULL,
                              caja_clipboard_sync_read_finished,
                              &read_data);

    g_main_loop_run (read_data.loop);
    g_main_loop_unref (read_data.loop);

    return read_data.bytes;
}

void
caja_clipboard_clear_if_colliding_uris (GtkWidget   *widget,
                                        const GList *item_uris,
                                        const char  *copied_files_mime_type)
{
    GdkClipboard *clipboard;
    GBytes *bytes;
    GList *clipboard_item_uris, *l;
    gboolean collision;

    collision = FALSE;
    clipboard = caja_clipboard_get (widget);

    if (copied_files_mime_type == NULL)
    {
        copied_files_mime_type = CAJA_COPIED_FILES_MIME_TYPE;
    }

    bytes = caja_clipboard_read_bytes_sync (clipboard, copied_files_mime_type);
    if (bytes == NULL)
    {
        return;
    }

    clipboard_item_uris = caja_clipboard_get_uri_list_from_data
                          (g_bytes_get_data (bytes, NULL),
                           g_bytes_get_size (bytes),
                           NULL);
    g_bytes_unref (bytes);

    /* GTK4 port fix: the GTK3 code iterated item_uris and searched
     * item_uris, which made the collision test trivially true for any
     * non-empty list.  Compare the clipboard uris against item_uris
     * instead. */
    for (l = clipboard_item_uris; l; l = l->next)
    {
        if (g_list_find_custom ((GList *) item_uris, l->data,
                                (GCompareFunc) g_strcmp0))
        {
            collision = TRUE;
            break;
        }
    }

    if (collision)
    {
        /* Clearing the clipboard in GTK4 is done by setting a NULL
         * content provider. */
        gdk_clipboard_set_content (clipboard, NULL);
    }

    if (clipboard_item_uris)
    {
        g_list_free_full (clipboard_item_uris, g_free);
    }
}
