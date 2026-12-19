/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*-

   caja-clipboard-monitor.c: catch clipboard changes.

   Copyright (C) 2004 Red Hat, Inc.

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public
   License along with this program; if not, write to the
   Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA 02110-1301, USA.

   Author: Alexander Larsson <alexl@redhat.com>
*/

#include <config.h>
#include <gtk/gtk.h>

#include <eel/eel-debug.h>
#include <eel/eel-gtk-macros.h>
#include <eel/eel-glib-extensions.h>

#include "caja-clipboard-monitor.h"
#include "caja-clipboard.h"
#include "caja-file.h"

/* X11 has a weakness when it comes to clipboard handling,
 * there is no way to get told when the owner of the clipboard
 * changes. This is often needed, for instance to set the
 * sensitivity of the paste menu item. We work around this
 * internally in an app by telling the clipboard monitor when
 * we changed the clipboard. Unfortunately this doesn't give
 * us perfect results, we still don't catch changes made by
 * other clients
 *
 * This is fixed with the XFIXES extensions, which recent versions
 * of Gtk+ supports as the owner_change signal on GtkClipboard. We
 * use this now, but keep the old code since not all X servers support
 * XFIXES.
 */

enum
{
    CLIPBOARD_CHANGED,
    CLIPBOARD_INFO,
    LAST_SIGNAL
};

struct _CajaClipboardMonitorPrivate
{
    CajaClipboardInfo *info;
};

static guint signals[LAST_SIGNAL] = { 0 };

static char *convert_file_list_to_string (CajaClipboardInfo *info,
        gboolean format_for_text,
        gsize *len);

G_DEFINE_TYPE_WITH_PRIVATE (CajaClipboardMonitor, caja_clipboard_monitor, G_TYPE_OBJECT);

static CajaClipboardMonitor *clipboard_monitor = NULL;

static void
destroy_clipboard_monitor (void)
{
    if (clipboard_monitor != NULL)
    {
        g_object_unref (clipboard_monitor);
    }
}

CajaClipboardMonitor *
caja_clipboard_monitor_get (void)
{
    if (clipboard_monitor == NULL)
    {
        GdkClipboard *clipboard;
        GdkDisplay *display;

        clipboard_monitor = CAJA_CLIPBOARD_MONITOR (g_object_new (CAJA_TYPE_CLIPBOARD_MONITOR, NULL));
        eel_debug_call_at_shutdown (destroy_clipboard_monitor);

        /* GTK4: GdkClipboard emits "changed" whenever the clipboard
         * content changes (this also covers owner changes). */
        display = gdk_display_get_default ();
        clipboard = gdk_display_get_clipboard (display);
        g_signal_connect (clipboard, "changed",
                          G_CALLBACK (caja_clipboard_monitor_emit_changed), NULL);
    }
    return clipboard_monitor;
}

void
caja_clipboard_monitor_emit_changed (void)
{
    CajaClipboardMonitor *monitor;

    monitor = caja_clipboard_monitor_get ();

    g_signal_emit (monitor, signals[CLIPBOARD_CHANGED], 0);
}

static CajaClipboardInfo *
caja_clipboard_info_new (GList *files,
                         gboolean cut)
{
    CajaClipboardInfo *info;

    info = g_slice_new0 (CajaClipboardInfo);
    info->files = caja_file_list_copy (files);
    info->cut = cut;

    return info;
}

static CajaClipboardInfo *
caja_clipboard_info_copy (CajaClipboardInfo *info)
{
    CajaClipboardInfo *new_info;

    new_info = NULL;

    if (info != NULL)
    {
        new_info = caja_clipboard_info_new (info->files,
                                            info->cut);
    }

    return new_info;
}

static void
caja_clipboard_info_free (CajaClipboardInfo *info)
{
    caja_file_list_free (info->files);

    g_slice_free (CajaClipboardInfo, info);
}

static void
caja_clipboard_monitor_init (CajaClipboardMonitor *monitor)
{
    monitor->details = caja_clipboard_monitor_get_instance_private (monitor);
}

static void
clipboard_monitor_finalize (GObject *object)
{
    CajaClipboardMonitor *monitor;

    monitor = CAJA_CLIPBOARD_MONITOR (object);

    if (monitor->details->info != NULL)
    {
        caja_clipboard_info_free (monitor->details->info);
        monitor->details->info = NULL;
    }

    G_OBJECT_CLASS (caja_clipboard_monitor_parent_class)->finalize (object);
}

static void
caja_clipboard_monitor_class_init (CajaClipboardMonitorClass *klass)
{
    GObjectClass *object_class;

    object_class = G_OBJECT_CLASS (klass);
    object_class->finalize = clipboard_monitor_finalize;

    signals[CLIPBOARD_CHANGED] =
        g_signal_new ("clipboard_changed",
                      G_TYPE_FROM_CLASS (klass),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaClipboardMonitorClass, clipboard_changed),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__VOID,
                      G_TYPE_NONE, 0);
    signals[CLIPBOARD_INFO] =
        g_signal_new ("clipboard_info",
                      G_TYPE_FROM_CLASS (klass),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaClipboardMonitorClass, clipboard_info),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__POINTER,
                      G_TYPE_NONE,
                      1, G_TYPE_POINTER);
}

void
caja_clipboard_monitor_set_clipboard_info (CajaClipboardMonitor *monitor,
        CajaClipboardInfo *info)
{
    if (monitor->details->info != NULL)
    {
        caja_clipboard_info_free (monitor->details->info);
        monitor->details->info = NULL;
    }

    monitor->details->info = caja_clipboard_info_copy (info);

    g_signal_emit (monitor, signals[CLIPBOARD_INFO], 0, monitor->details->info);

    caja_clipboard_monitor_emit_changed ();
}

CajaClipboardInfo *
caja_clipboard_monitor_get_clipboard_info (CajaClipboardMonitor *monitor)
{
    return monitor->details->info;
}

/* GTK4 port: builds the clipboard content for the current clipboard
 * info.  The GTK3 code served three targets through
 * gtk_clipboard_set_with_data() callbacks:
 *  - uri targets        -> the list of file uris
 *  - text targets       -> file names, one per line
 *  - "x-special/nexaris-copied-files" -> "copy"/"cut" marker + uris
 *
 * Here we build a GdkContentProvider union offering the equivalent
 * formats. */
GdkContentProvider *
caja_clipboard_monitor_get_content_provider (void)
{
    GPtrArray *providers;
    GdkContentProvider *provider;
    GdkContentProvider *result;
    CajaClipboardInfo *clipboard_info;
    GSList *files;
    GFile **file_array;
    GFile *f;
    GdkFileList *file_list;
    GValue value = G_VALUE_INIT;
    guint i;

    clipboard_info =
        caja_clipboard_monitor_get_clipboard_info (caja_clipboard_monitor_get ());

    providers = g_ptr_array_new ();

    /* 1. uri list, via GdkFileList (GTK4's native "text/uri-list"
     *    representation). */
    files = NULL;
    if (clipboard_info != NULL)
    {
        GList *l;

        for (l = clipboard_info->files; l != NULL; l = l->next)
        {
            char *uri;

            uri = caja_file_get_uri (l->data);
            f = g_file_new_for_uri (uri);
            g_free (uri);

            files = g_slist_prepend (files, f);
        }
        files = g_slist_reverse (files);
    }

    file_array = g_new (GFile *, g_slist_length (files) + 1);
    for (i = 0, f = NULL; files != NULL; files = files->next, i++)
    {
        file_array[i] = files->data;
    }
    file_array[i] = NULL;
    g_slist_free (files);

    file_list = gdk_file_list_new_from_array ((GFile **) file_array, i);
    for (guint j = 0; j < i; j++)
    {
        g_object_unref (file_array[j]);
    }
    g_free (file_array);

    g_value_init (&value, GDK_TYPE_FILE_LIST);
    g_value_set_boxed (&value, file_list);
    provider = gdk_content_provider_new_for_value (&value);
    g_value_unset (&value);
    g_boxed_free (GDK_TYPE_FILE_LIST, file_list);
    g_ptr_array_add (providers, provider);

    /* 2. text: file names, one per line (only when there is info). */
    if (clipboard_info != NULL)
    {
        char *str;
        gsize len;
        GBytes *bytes;

        str = convert_file_list_to_string (clipboard_info, TRUE, &len);
        bytes = g_bytes_new_take (str, len);

        provider = gdk_content_provider_new_for_bytes
                   ("text/plain;charset=utf-8", bytes);
        g_bytes_unref (bytes);

        g_ptr_array_add (providers, provider);
    }

    /* 3. "x-special/nexaris-copied-files": "copy"/"cut" marker + uris. */
    if (clipboard_info != NULL)
    {
        char *str;
        gsize len;
        GBytes *bytes;

        str = convert_file_list_to_string (clipboard_info, FALSE, &len);
        bytes = g_bytes_new_take (str, len);

        provider = gdk_content_provider_new_for_bytes
                   (CAJA_COPIED_FILES_MIME_TYPE, bytes);
        g_bytes_unref (bytes);

        g_ptr_array_add (providers, provider);
    }

    if (providers->len == 1)
    {
        result = g_ptr_array_index (providers, 0);
        g_ptr_array_free (providers, FALSE);
        return result;
    }

    result = gdk_content_provider_new_union
             ((GdkContentProvider **) providers->pdata, providers->len);
    /* new_union() takes ownership of the providers (transfer full);
     * free the array container without unreffing the elements. */
    g_ptr_array_set_free_func (providers, NULL);
    g_ptr_array_free (providers, TRUE);

    return result;
}

static char *
convert_file_list_to_string (CajaClipboardInfo *info,
                             gboolean format_for_text,
                             gsize *len)
{
    GString *uris;
    char *tmp;
    GFile *f;
    guint i;
    GList *l;

    if (format_for_text)
    {
        uris = g_string_new (NULL);
    }
    else
    {
        uris = g_string_new (info->cut ? "cut" : "copy");
    }

    for (i = 0, l = info->files; l != NULL; l = l->next, i++)
    {
        char *uri;

        uri = caja_file_get_uri (l->data);

        if (format_for_text)
        {
            f = g_file_new_for_uri (uri);
            tmp = g_file_get_parse_name (f);
            g_object_unref (f);

            if (tmp != NULL)
            {
                g_string_append (uris, tmp);
                g_free (tmp);
            }
            else
            {
                g_string_append (uris, uri);
            }

            /* skip newline for last element */
            if (i + 1 < g_list_length (info->files))
            {
                g_string_append_c (uris, '\n');
            }
        }
        else
        {
            g_string_append_c (uris, '\n');
            g_string_append (uris, uri);
        }

        g_free (uri);
    }

    *len = uris->len;
    return g_string_free (uris, FALSE);
}
