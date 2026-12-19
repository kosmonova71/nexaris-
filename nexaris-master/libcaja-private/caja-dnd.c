/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* caja-dnd.c - Common Drag & drop handling code shared by the icon container
   and the list view.

   Copyright (C) 2000, 2001 Eazel, Inc.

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

   Authors: Pavel Cisler <pavel@eazel.com>,
   	    Ettore Perazzoli <ettore@gnu.org>
*/

/* FIXME: This should really be back in Caja, not here in Eel. */

#include <config.h>
#include <gtk/gtk.h>
#include <glib/gi18n.h>
#include <stdio.h>
#include <string.h>

#include <eel/eel-glib-extensions.h>
#include <eel/eel-gtk-extensions.h>
#include <eel/eel-string.h>
#include <eel/eel-vfs-extensions.h>

#include "caja-gtk4-compat.h"
#include "caja-dnd.h"
#include "caja-program-choosing.h"
#include "caja-link.h"
#include "caja-window-slot-info.h"
#include "caja-window-info.h"
#include "caja-view.h"
#include "caja-file-utilities.h"

/* a set of defines stolen from the eel-icon-dnd.c file.
 * These are in microseconds.
 */
#define AUTOSCROLL_TIMEOUT_INTERVAL 100
#define AUTOSCROLL_INITIAL_DELAY 100000

/* drag this close to the view edge to start auto scroll*/
#define AUTO_SCROLL_MARGIN 30

/* the smallest amount of auto scroll used when we just enter the autoscroll
 * margin
 */
#define MIN_AUTOSCROLL_DELTA 5

/* the largest amount of auto scroll used when we are right over the view
 * edge
 */
#define MAX_AUTOSCROLL_DELTA 50

/* Mime type used for the GTK4 text target.  GTK4 spells the canonical
 * text mime type "text/plain;charset=utf-8"; plain "text/plain" is also
 * matched for compatibility with non-GTK drag sources. */
static const char * const caja_text_mime_types[] =
{
    CAJA_ICON_DND_TEXT_TYPE,
    "text/plain",
};

/* Mapping between the mime type strings and the CAJA_ICON_DND_*
 * target type enum values. */
static const struct
{
    const char *mime_type;
    CajaIconDndTargetType type;
} caja_target_type_map[] =
{
    { CAJA_ICON_DND_Nexaris_ICON_LIST_TYPE, CAJA_ICON_DND_Nexaris_ICON_LIST },
    { CAJA_ICON_DND_URI_LIST_TYPE,      CAJA_ICON_DND_URI_LIST },
    { CAJA_ICON_DND_NETSCAPE_URL_TYPE,  CAJA_ICON_DND_NETSCAPE_URL },
    { CAJA_ICON_DND_COLOR_TYPE,         CAJA_ICON_DND_COLOR },
    { CAJA_ICON_DND_BGIMAGE_TYPE,       CAJA_ICON_DND_BGIMAGE },
    { CAJA_ICON_DND_KEYWORD_TYPE,       CAJA_ICON_DND_KEYWORD },
    { CAJA_ICON_DND_TEXT_TYPE,          CAJA_ICON_DND_TEXT },
    { "text/plain",                     CAJA_ICON_DND_TEXT },
    { "UTF8_STRING",                    CAJA_ICON_DND_TEXT },
    { "STRING",                         CAJA_ICON_DND_TEXT },
    { CAJA_ICON_DND_RESET_BACKGROUND_TYPE, CAJA_ICON_DND_RESET_BACKGROUND },
    { CAJA_ICON_DND_XDNDDIRECTSAVE_TYPE,   CAJA_ICON_DND_XDNDDIRECTSAVE },
    { CAJA_ICON_DND_RAW_TYPE,           CAJA_ICON_DND_RAW },
    { CAJA_ICON_DND_ROOTWINDOW_DROP_TYPE,  CAJA_ICON_DND_ROOTWINDOW_DROP },
};

int
caja_drag_target_type_for_mime_type (const char *mime_type)
{
    gsize i;

    for (i = 0; i < G_N_ELEMENTS (caja_target_type_map); i++)
    {
        if (g_strcmp0 (mime_type, caja_target_type_map[i].mime_type) == 0)
        {
            return caja_target_type_map[i].type;
        }
    }

    /* GTK4 may deliver text targets with parameters, e.g.
     * "text/plain;charset=utf-8". */
    if (g_str_has_prefix (mime_type, "text/plain"))
    {
        return CAJA_ICON_DND_TEXT;
    }

    return -1;
}

/* Mime types compare equal if identical, or if both are text/plain
 * variants (GTK4 uses "text/plain;charset=utf-8" while many drag
 * sources still advertise plain "text/plain"). */
static gboolean
caja_drag_mime_type_equal (const char *a, const char *b)
{
    if (g_strcmp0 (a, b) == 0)
    {
        return TRUE;
    }

    if (g_str_has_prefix (a, "text/plain") &&
            g_str_has_prefix (b, "text/plain"))
    {
        return TRUE;
    }

    return FALSE;
}

static gboolean
caja_drag_formats_contain_mime_type (GdkContentFormats *formats,
                                     const char        *mime_type)
{
    const char * const *mime_types;
    gsize n_mime_types;
    gsize i;

    mime_types = gdk_content_formats_get_mime_types (formats, &n_mime_types);
    for (i = 0; i < n_mime_types; i++)
    {
        if (caja_drag_mime_type_equal (mime_types[i], mime_type))
        {
            return TRUE;
        }
    }

    return FALSE;
}

const char *
caja_drag_find_drop_mime_type (GdkDrop          *drop,
                               GdkContentFormats *accepted_formats)
{
    GdkContentFormats *drop_formats;
    const char * const *drop_mime_types;
    gsize n_drop_mime_types;
    gsize i;

    drop_formats = gdk_drop_get_formats (drop);
    if (drop_formats == NULL)
    {
        return NULL;
    }

    /* Iterate the drop formats in the order preferred by the drag source
     * and pick the first one we also accept. */
    drop_mime_types = gdk_content_formats_get_mime_types (drop_formats,
                                                          &n_drop_mime_types);
    for (i = 0; i < n_drop_mime_types; i++)
    {
        if (caja_drag_formats_contain_mime_type (accepted_formats,
                                                 drop_mime_types[i]))
        {
            return drop_mime_types[i];
        }
    }

    return NULL;
}

GdkDragAction
caja_drag_drop_suggested_action (GdkDrop *drop)
{
    /* GTK4 does not expose a "suggested action" from the drag source the
     * way GdkDragContext did.  Approximate it with the most preferred
     * action the drop accepts; GTK4 still applies the user's modifier
     * keys when the preferred action is passed to gdk_drop_status(). */
    GdkDragAction actions = gdk_drop_get_actions (drop);

    if (actions & GDK_ACTION_MOVE)
    {
        return GDK_ACTION_MOVE;
    }
    if (actions & GDK_ACTION_COPY)
    {
        return GDK_ACTION_COPY;
    }
    if (actions & GDK_ACTION_LINK)
    {
        return GDK_ACTION_LINK;
    }

    return actions & GDK_ACTION_ASK;
}

GdkDragAction
caja_drag_drop_selected_action (GdkDrop *drop)
{
    GdkDrag *drag;

    drag = gdk_drop_get_drag (drop);
    if (drag == NULL)
    {
        return GDK_ACTION_NONE;
    }

    return gdk_drag_get_selected_action (drag);
}

void
caja_drag_init (CajaDragInfo     *drag_info,
                const char      * const *mime_types,
                int               mime_type_count,
                gboolean          add_text_targets)
{
    GPtrArray *types;
    guint i;

    types = g_ptr_array_new ();

    for (i = 0; i < (guint) mime_type_count; i++)
    {
        g_ptr_array_add (types, (gpointer) mime_types[i]);
    }

    if (add_text_targets)
    {
        for (i = 0; i < G_N_ELEMENTS (caja_text_mime_types); i++)
        {
            /* avoid duplicates */
            guint j;
            gboolean found = FALSE;

            for (j = 0; j < types->len; j++)
            {
                if (g_strcmp0 (types->pdata[j], caja_text_mime_types[i]) == 0)
                {
                    found = TRUE;
                    break;
                }
            }
            if (!found)
            {
                g_ptr_array_add (types, (gpointer) caja_text_mime_types[i]);
            }
        }
    }

    drag_info->target_formats = gdk_content_formats_new
                                ((const char **) types->pdata, types->len);

    g_ptr_array_free (types, TRUE);

    drag_info->drop_occured = FALSE;
    drag_info->need_to_destroy = FALSE;
}

void
caja_drag_finalize (CajaDragInfo *drag_info)
{
    if (drag_info->target_formats != NULL)
    {
        gdk_content_formats_unref (drag_info->target_formats);
        drag_info->target_formats = NULL;
    }

    if (drag_info->selection_data != NULL)
    {
        g_bytes_unref (drag_info->selection_data);
        drag_info->selection_data = NULL;
    }

    caja_drag_destroy_selection_list (drag_info->selection_list);
    drag_info->selection_list = NULL;

    /* NOTE: drag_info is always embedded as the first member of the
     * owning struct (e.g. CajaIconDndInfo), so freeing it here releases
     * the whole allocation, matching the GTK3 behavior. */
    g_free (drag_info);
}

/* Functions to deal with CajaDragSelectionItems.  */

CajaDragSelectionItem *
caja_drag_selection_item_new (void)
{
    return g_new0 (CajaDragSelectionItem, 1);
}

static void
drag_selection_item_destroy (CajaDragSelectionItem *item)
{
    g_free (item->uri);
    g_free (item);
}

void
caja_drag_destroy_selection_list (GList *list)
{
    GList *p;

    if (list == NULL)
        return;

    for (p = list; p != NULL; p = p->next)
        drag_selection_item_destroy (p->data);

    g_list_free (list);
}

GList *
caja_drag_uri_list_from_selection_list (const GList *selection_list)
{
    GList *uri_list;
    const GList *l;
    CajaDragSelectionItem *selection_item = NULL;

    uri_list = NULL;
    for (l = selection_list; l != NULL; l = l->next)
    {
        selection_item = (CajaDragSelectionItem *) l->data;
        if (selection_item->uri != NULL)
        {
            uri_list = g_list_prepend (uri_list, g_strdup (selection_item->uri));
        }
    }

    return g_list_reverse (uri_list);
}

GList *
caja_drag_uri_list_from_array (const char **uris)
{
    GList *uri_list;
    int i;

    if (uris == NULL)
    {
        return NULL;
    }

    uri_list = NULL;

    for (i = 0; uris[i] != NULL; i++)
    {
        uri_list = g_list_prepend (uri_list, g_strdup (uris[i]));
    }

    return g_list_reverse (uri_list);
}

GList *
caja_drag_build_selection_list (const char *data,
                                gsize        length)
{
    GList *result;
    const guchar *p, *oldp;
    gsize size;

    result = NULL;
    oldp = (const guchar *) data;
    size = length;

    while (size > 0)
    {
        CajaDragSelectionItem *item;
        gsize len;

        /* The list is in the form:

           name\rx:y:width:height\r\n

           The geometry information after the first \r is optional.  */

        /* 1: Decode name. */

        p = memchr (oldp, '\r', size);
        if (p == NULL)
        {
            break;
        }

        item = caja_drag_selection_item_new ();

        len = p - oldp;

        item->uri = g_malloc (len + 1);
        memcpy (item->uri, oldp, len);
        item->uri[len] = 0;

        p++;
        if (p >= oldp + size || *p == '\n' || *p == '\0')
        {
            result = g_list_prepend (result, item);
            if (p >= oldp + size || *p != '\n')
            {
                g_warning ("Invalid x-special/nexaris-icon-list data received: "
                           "missing newline character.");
                break;
            }
            else
            {
                oldp = p + 1;
                continue;
            }
        }

        size -= p - oldp;
        oldp = p;

        /* 2: Decode geometry information.  */

        item->got_icon_position = sscanf ((const char *) p, "%d:%d:%d:%d%*s",
                                          &item->icon_x, &item->icon_y,
                                          &item->icon_width, &item->icon_height) == 4;
        if (!item->got_icon_position)
        {
            g_warning ("Invalid x-special/nexaris-icon-list data received: "
                       "invalid icon position specification.");
        }

        result = g_list_prepend (result, item);

        p = memchr (p, '\r', size);
        if (p == NULL || (p + 1 >= oldp + size) || p[1] != '\n')
        {
            g_warning ("Invalid x-special/nexaris-icon-list data received: "
                       "missing newline character.");
            if (p == NULL)
            {
                break;
            }
        }
        else
        {
            p += 2;
        }

        size -= p - oldp;
        oldp = p;
    }

    return g_list_reverse (result);
}

static gboolean
caja_drag_file_local_internal (const char *target_uri_string,
                               const char *first_source_uri)
{
    /* check if the first item on the list has target_uri_string as a parent
     * FIXME:
     * we should really test each item but that would be slow for large selections
     * and currently dropped items can only be from the same container
     */
    GFile *target, *item, *parent;
    gboolean result;

    result = FALSE;

    target = g_file_new_for_uri (target_uri_string);

    /* get the parent URI of the first item in the selection */
    item = g_file_new_for_uri (first_source_uri);
    parent = g_file_get_parent (item);
    g_object_unref (item);

    if (parent != NULL)
    {
        result = g_file_equal (parent, target);
        g_object_unref (parent);
    }

    g_object_unref (target);

    return result;
}

gboolean
caja_drag_uris_local (const char *target_uri,
                      const GList *source_uri_list)
{
    /* must have at least one item */
    g_assert (source_uri_list);

    return caja_drag_file_local_internal (target_uri, source_uri_list->data);
}

gboolean
caja_drag_items_local (const char *target_uri_string,
                       const GList *selection_list)
{
    /* must have at least one item */
    g_assert (selection_list);

    return caja_drag_file_local_internal (target_uri_string,
                                          ((CajaDragSelectionItem *)selection_list->data)->uri);
}

gboolean
caja_drag_items_on_desktop (const GList *selection_list)
{
    char *uri;
    GFile *desktop, *item, *parent;
    gboolean result;

    /* check if the first item on the list is in trash.
     * FIXME:
     * we should really test each item but that would be slow for large selections
     * and currently dropped items can only be from the same container
     */
    uri = ((CajaDragSelectionItem *)selection_list->data)->uri;
    if (eel_uri_is_desktop (uri))
    {
        return TRUE;
    }

    desktop = caja_get_desktop_location ();

    item = g_file_new_for_uri (uri);
    parent = g_file_get_parent (item);
    g_object_unref (item);

    result = FALSE;

    if (parent)
    {
        result = g_file_equal (desktop, parent);
        g_object_unref (parent);
    }
    g_object_unref (desktop);

    return result;

}

GdkDragAction
caja_drag_default_drop_action_for_netscape_url (GdkDrop *drop)
{
    /* Mozilla defaults to copy, however by default caja creates a link
     * if available.
     *
     * Enforced action X:
     * ((actions & X) != 0) && (suggested_action == X)
     *    - GDK_ACTION_LINK enforced by Alt
     *    - GDK_ACTION_MOVE enforced by Shift
     *    - GDK_ACTION_COPY enforced by Ctrl
     */
    GdkDragAction suggested_action = caja_drag_drop_suggested_action (drop);
    GdkDragAction actions = gdk_drop_get_actions (drop);
    if ((actions & GDK_ACTION_LINK) == GDK_ACTION_LINK)
    {
        return GDK_ACTION_LINK;
    }
    else if (suggested_action == GDK_ACTION_MOVE)
    {
        /* Don't support move */
        return GDK_ACTION_COPY;
    }

    return suggested_action;
}

static gboolean
check_same_fs (const char *target_uri,
               CajaFile *target_file,
               const char *dropped_uri,
               CajaFile *dropped_file)
{
    gboolean result;

    result = FALSE;

    char *target_fs = NULL, *dropped_fs = NULL;

    if (target_file != NULL)
    {
        target_fs = caja_file_get_filesystem_id (target_file);
    }
    if (target_fs == NULL)
    {
        target_fs = caja_get_filesystem_id_by_uri (target_uri, TRUE);
    }

    if (dropped_file != NULL && !caja_file_is_symbolic_link (dropped_file))
    {
        dropped_fs = caja_file_get_filesystem_id (dropped_file);
    }
    if (dropped_fs == NULL)
    {
        dropped_fs = caja_get_filesystem_id_by_uri (dropped_uri, FALSE);
    }

    if (target_fs != NULL && dropped_fs != NULL)
    {
        result = (strcmp (target_fs, dropped_fs) == 0);
    }

    g_free (target_fs);
    g_free (dropped_fs);

    return result;
}

static gboolean
source_is_deletable (GFile *file)
{
    CajaFile *naut_file;
    gboolean ret;

    /* if there's no a cached CajaFile, it returns NULL */
    naut_file = caja_file_get_existing (file);
    if (naut_file == NULL)
    {
        return FALSE;
    }

    ret = caja_file_can_delete (naut_file);
    caja_file_unref (naut_file);

    return ret;
}

void
caja_drag_default_drop_action_for_icons (GdkDrop *drop,
        const char *target_uri_string, const GList *items,
        int *action)
{
    gboolean same_fs;
    gboolean target_is_source_parent;
    gboolean source_deletable;
    const char *dropped_uri;
    GFile *target, *dropped, *dropped_directory;
    GdkDragAction actions;
    CajaFile *dropped_file, *target_file;

    if (target_uri_string == NULL)
    {
        *action = 0;
        return;
    }

    actions = gdk_drop_get_actions (drop) & (GDK_ACTION_MOVE | GDK_ACTION_COPY);
    if (actions == 0)
    {
        /* We can't use copy or move, just go with the suggested action. */
        *action = caja_drag_drop_suggested_action (drop);
        return;
    }

    if (caja_drag_drop_suggested_action (drop) == GDK_ACTION_ASK)
    {
        /* Don't override ask */
        *action = caja_drag_drop_suggested_action (drop);
        return;
    }

    dropped_uri = ((CajaDragSelectionItem *)items->data)->uri;
    dropped_file = caja_file_get_existing_by_uri (dropped_uri);
    target_file = caja_file_get_existing_by_uri (target_uri_string);

    /*
     * Check for trash URI.  We do a find_directory for any Trash directory.
     * Passing 0 permissions as nexaris-vfs would override the permissions
     * passed with 700 while creating .Trash directory
     */
    if (eel_uri_is_trash (target_uri_string))
    {
        /* Only move to Trash */
        if (actions & GDK_ACTION_MOVE)
        {
            *action = GDK_ACTION_MOVE;
        }

        caja_file_unref (dropped_file);
        caja_file_unref (target_file);
        return;

    }
    else if (dropped_file != NULL && caja_file_is_launcher (dropped_file))
    {
        if (actions & GDK_ACTION_MOVE)
        {
            *action = GDK_ACTION_MOVE;
        }
        caja_file_unref (dropped_file);
        caja_file_unref (target_file);
        return;
    }
    else if (eel_uri_is_desktop (target_uri_string))
    {
        target = caja_get_desktop_location ();

        caja_file_unref (target_file);
        target_file = caja_file_get (target);

        if (eel_uri_is_desktop (dropped_uri))
        {
            /* Only move to Desktop icons */
            if (actions & GDK_ACTION_MOVE)
            {
                *action = GDK_ACTION_MOVE;
            }

            g_object_unref (target);
            caja_file_unref (dropped_file);
            caja_file_unref (target_file);
            return;
        }
    }
    else if (target_file != NULL && caja_file_is_archive (target_file))
    {
        *action = GDK_ACTION_COPY;

        caja_file_unref (dropped_file);
        caja_file_unref (target_file);
        return;
    }
    else
    {
        target = g_file_new_for_uri (target_uri_string);
    }

    same_fs = check_same_fs (target_uri_string, target_file, dropped_uri, dropped_file);

    caja_file_unref (dropped_file);
    caja_file_unref (target_file);

    /* Compare the first dropped uri with the target uri for same fs match. */
    dropped = g_file_new_for_uri (dropped_uri);
    dropped_directory = g_file_get_parent (dropped);
    target_is_source_parent = FALSE;
    if (dropped_directory != NULL)
    {
        /* If the dropped file is already in the same directory but
           is in another filesystem we still want to move, not copy
           as this is then just a move of a mountpoint to another
           position in the dir */
        target_is_source_parent = g_file_equal (dropped_directory, target);
        g_object_unref (dropped_directory);
    }
    source_deletable = source_is_deletable (dropped);

    if ((same_fs && source_deletable) || target_is_source_parent ||
            g_file_has_uri_scheme (dropped, "trash"))
    {
        if (actions & GDK_ACTION_MOVE)
        {
            *action = GDK_ACTION_MOVE;
        }
        else
        {
            *action = caja_drag_drop_suggested_action (drop);
        }
    }
    else
    {
        if (actions & GDK_ACTION_COPY)
        {
            *action = GDK_ACTION_COPY;
        }
        else
        {
            *action = caja_drag_drop_suggested_action (drop);
        }
    }

    g_object_unref (target);
    g_object_unref (dropped);

}

GdkDragAction
caja_drag_default_drop_action_for_uri_list (GdkDrop *drop,
        const char *target_uri_string)
{
    if (eel_uri_is_trash (target_uri_string) && (gdk_drop_get_actions (drop) & GDK_ACTION_MOVE))
    {
        /* Only move to Trash */
        return GDK_ACTION_MOVE;
    }
    else
    {
        return caja_drag_drop_suggested_action (drop);
    }
}

/* Encode a "x-special/nexaris-icon-list" selection.
   Along with the URIs of the dragged files, this encodes
   the location and size of each icon relative to the cursor.
*/
static void
add_one_nexaris_icon (const char *uri, int x, int y, int w, int h,
                   gpointer data)
{
    GString *result;

    result = (GString *) data;

    g_string_append_printf (result, "%s\r%d:%d:%d:%d\r\n",
                            uri, x, y, w, h);
}

/*
 * Cf. #48423
 */
#ifdef THIS_WAS_REALLY_BROKEN
static gboolean
is_path_that_nexaris_uri_list_extract_filenames_can_parse (const char *path)
{
    if (path == NULL || path [0] == '\0')
    {
        return FALSE;
    }

    /* It strips leading and trailing spaces. So it can't handle
     * file names with leading and trailing spaces.
     */
    if (g_ascii_isspace (path [0]))
    {
        return FALSE;
    }
    if (g_ascii_isspace (path [strlen (path) - 1]))
    {
        return FALSE;
    }

    /* # works as a comment delimiter, and \r and \n are used to
     * separate the lines, so it can't handle file names with any
     * of these.
     */
    if (strchr (path, '#') != NULL
            || strchr (path, '\r') != NULL
            || strchr (path, '\n') != NULL)
    {
        return FALSE;
    }

    return TRUE;
}

/* Encode a "text/plain" selection; this is a broken URL -- just
 * "file:" with a path after it (no escaping or anything). We are
 * trying to make the old nexaris_uri_list_extract_filenames function
 * happy, so this is coded to its idiosyncrasises.
 */
static void
add_one_compatible_uri (const char *uri, int x, int y, int w, int h, gpointer data)
{
    GString *result;

    result = (GString *) data;

    /* For URLs that do not have a file: scheme, there's no harm
     * in passing the real URL. But for URLs that do have a file:
     * scheme, we have to send a URL that will work with the old
     * nexaris-libs function or nothing will be able to understand
     * it.
     */
    if (!eel_istr_has_prefix (uri, "file:"))
    {
        g_string_append (result, uri);
        g_string_append (result, "\r\n");
    }
    else
    {
        char *local_path;

        local_path = g_filename_from_uri (uri, NULL, NULL);

        /* Check for characters that confuse the old
         * nexaris_uri_list_extract_filenames implementation, and just leave
         * out any paths with those in them.
         */
        if (is_path_that_nexaris_uri_list_extract_filenames_can_parse (local_path))
        {
            g_string_append (result, "file:");
            g_string_append (result, local_path);
            g_string_append (result, "\r\n");
        }

        g_free (local_path);
    }
}
#endif

static void
add_one_uri (const char *uri, int x, int y, int w, int h, gpointer data)
{
    GString *result;

    result = (GString *) data;

    g_string_append (result, uri);
    g_string_append (result, "\r\n");
}

/* Builds the raw payload for a mime type by iterating the selected
 * items.  Returns NULL if the mime type is not provided by Caja.
 * This is the GTK4 replacement for the old drag_data_get callback. */
GBytes *
caja_drag_data_get_bytes (const char *mime_type,
                          gpointer    container_context,
                          CajaDragEachSelectedItemIterator each_selected_item_iterator)
{
    GString *result;
    int target_type;

    target_type = caja_drag_target_type_for_mime_type (mime_type);

    switch (target_type)
    {
    case CAJA_ICON_DND_Nexaris_ICON_LIST:
        result = g_string_new (NULL);
        (* each_selected_item_iterator) (add_one_nexaris_icon, container_context, result);
        break;

    case CAJA_ICON_DND_URI_LIST:
    case CAJA_ICON_DND_TEXT:
        result = g_string_new (NULL);
        (* each_selected_item_iterator) (add_one_uri, container_context, result);
        break;

    default:
        return NULL;
    }

    return g_string_free_to_bytes (result);
}

/* Builds a GdkContentProvider offering all mime types in formats.
 * GTK4 replacement for the old drag_data_get callback mechanism on the
 * drag source side. */
GdkContentProvider *
caja_drag_content_provider_new (GdkContentFormats *formats,
                                gpointer           container_context,
                                CajaDragEachSelectedItemIterator each_selected_item_iterator)
{
    GPtrArray *providers;
    const char * const *mime_types;
    gsize n_mime_types;
    gsize i;
    GdkContentProvider *result;

    mime_types = gdk_content_formats_get_mime_types (formats, &n_mime_types);

    providers = g_ptr_array_new ();
    for (i = 0; i < n_mime_types; i++)
    {
        GBytes *bytes;
        GdkContentProvider *provider;

        bytes = caja_drag_data_get_bytes (mime_types[i],
                                          container_context,
                                          each_selected_item_iterator);
        if (bytes == NULL)
        {
            continue;
        }

        provider = gdk_content_provider_new_for_bytes (mime_types[i], bytes);
        g_bytes_unref (bytes);

        g_ptr_array_add (providers, provider);
    }

    if (providers->len == 0)
    {
        g_ptr_array_free (providers, TRUE);
        return NULL;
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

typedef struct
{
    GMainLoop *loop;
    GdkDragAction chosen;
    GtkWidget *popover;
} DropActionMenuData;

static void
drop_action_menu_done (DropActionMenuData *damd)
{
    if (damd->popover != NULL)
    {
        gtk_popover_popdown (GTK_POPOVER (damd->popover));
    }

    if (g_main_loop_is_running (damd->loop))
    {
        g_main_loop_quit (damd->loop);
    }
}

static void
drop_action_activated_callback (GtkButton *button,
                                 gpointer   data)
{
    DropActionMenuData *damd;

    damd = data;

    damd->chosen = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
                                    "action"));

    drop_action_menu_done (damd);
}

static void
drop_action_menu_closed_callback (GtkPopover *popover,
                                  gpointer    data)
{
    DropActionMenuData *damd;

    damd = data;

    /* closed without a selection means cancel */
    if (g_main_loop_is_running (damd->loop))
    {
        g_main_loop_quit (damd->loop);
    }
}

static void
append_drop_action_menu_item (GtkWidget          *box,
                              const char         *text,
                              GdkDragAction       action,
                              gboolean            sensitive,
                              DropActionMenuData *damd)
{
    GtkWidget *menu_item;

    menu_item = gtk_button_new_with_mnemonic (text);
    gtk_widget_set_sensitive (menu_item, sensitive);
    gtk_widget_set_hexpand (menu_item, TRUE);
    gtk_widget_set_halign (menu_item, GTK_ALIGN_FILL);
    gtk_box_append (GTK_BOX (box), menu_item);

    g_object_set_data (G_OBJECT (menu_item),
                       "action",
                       GINT_TO_POINTER (action));

    g_signal_connect (menu_item, "clicked",
                      G_CALLBACK (drop_action_activated_callback),
                      damd);
}

static void
append_drop_action_menu_separator (GtkWidget *box)
{
    GtkWidget *separator;

    separator = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
    gtk_box_append (GTK_BOX (box), separator);
}

/* Pops up a menu of actions to perform on dropped files.
 * GTK4 port: uses a GtkPopover with plain buttons instead of the
 * removed GtkMenu/GtkUIManager machinery. */
static GdkDragAction
caja_drag_action_menu_run (GtkWidget       *widget,
                           GdkDragAction    actions,
                           gboolean         background_menu)
{
    GtkWidget *popover;
    GtkWidget *box;
    GtkWidget *cancel_item;
    DropActionMenuData damd;

    damd.chosen = 0;
    damd.popover = NULL;
    damd.loop = g_main_loop_new (NULL, FALSE);

    /* Create the popover and set the sensitivity of the items based on
     * the allowed actions.
     */
    popover = gtk_popover_new ();
    gtk_widget_set_parent (popover, widget);
    damd.popover = popover;

    box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_top (box, 4);
    gtk_widget_set_margin_bottom (box, 4);
    gtk_widget_set_margin_start (box, 4);
    gtk_widget_set_margin_end (box, 4);
    gtk_popover_set_child (GTK_POPOVER (popover), box);

    if (background_menu)
    {
        append_drop_action_menu_item (box,
                                      _("Set as background for _all folders"),
                                      CAJA_DND_ACTION_SET_AS_GLOBAL_BACKGROUND,
                                      (actions & CAJA_DND_ACTION_SET_AS_GLOBAL_BACKGROUND) != 0,
                                      &damd);

        append_drop_action_menu_item (box,
                                      _("Set as background for _this folder"),
                                      CAJA_DND_ACTION_SET_AS_FOLDER_BACKGROUND,
                                      (actions & CAJA_DND_ACTION_SET_AS_FOLDER_BACKGROUND) != 0,
                                      &damd);
    }
    else
    {
        append_drop_action_menu_item (box, _("_Move Here"),
                                      GDK_ACTION_MOVE,
                                      (actions & GDK_ACTION_MOVE) != 0,
                                      &damd);

        append_drop_action_menu_item (box, _("_Copy Here"),
                                      GDK_ACTION_COPY,
                                      (actions & GDK_ACTION_COPY) != 0,
                                      &damd);

        append_drop_action_menu_item (box, _("_Link Here"),
                                      GDK_ACTION_LINK,
                                      (actions & GDK_ACTION_LINK) != 0,
                                      &damd);

        append_drop_action_menu_item (box, _("Set as _Background"),
                                      CAJA_DND_ACTION_SET_AS_BACKGROUND,
                                      (actions & CAJA_DND_ACTION_SET_AS_BACKGROUND) != 0,
                                      &damd);
    }

    append_drop_action_menu_separator (box);

    cancel_item = gtk_button_new_with_mnemonic (_("Cancel"));
    gtk_widget_set_hexpand (cancel_item, TRUE);
    gtk_widget_set_halign (cancel_item, GTK_ALIGN_FILL);
    gtk_box_append (GTK_BOX (box), cancel_item);

    g_signal_connect (cancel_item, "clicked",
                      G_CALLBACK (drop_action_menu_done),
                      &damd);

    g_signal_connect (popover, "closed",
                      G_CALLBACK (drop_action_menu_closed_callback),
                      &damd);

    gtk_popover_popup (GTK_POPOVER (popover));

    g_main_loop_run (damd.loop);

    gtk_widget_unparent (popover);

    g_main_loop_unref (damd.loop);

    return damd.chosen;
}

/* Pops up a menu of actions to perform on dropped files */
GdkDragAction
caja_drag_drop_action_ask (GtkWidget *widget,
                           GdkDragAction actions)
{
    return caja_drag_action_menu_run (widget, actions, FALSE);
}

GdkDragAction
caja_drag_drop_background_ask (GtkWidget *widget,
                               GdkDragAction actions)
{
    return caja_drag_action_menu_run (widget, actions, TRUE);
}

gboolean
caja_drag_autoscroll_in_scroll_region (GtkWidget *widget)
{
    float x_scroll_delta, y_scroll_delta;

    caja_drag_autoscroll_calculate_delta (widget, &x_scroll_delta, &y_scroll_delta);

    return x_scroll_delta != 0 || y_scroll_delta != 0;
}

void
caja_drag_autoscroll_calculate_delta (GtkWidget *widget, float *x_scroll_delta, float *y_scroll_delta)
{
    GtkAllocation allocation;
    GdkDisplay *display;
    GdkSeat *seat;
    GdkDevice *pointer;
    GdkSurface *surface;
    GtkWidget *native;
    double sx, sy, dx, dy;
    int x, y;

    g_assert (GTK_IS_WIDGET (widget));

    *x_scroll_delta = 0;
    *y_scroll_delta = 0;

    /* GTK4 has no gdk_window_get_device_position(); get the pointer
     * position in surface coordinates and translate it into the
     * widget's coordinate system instead. */
    display = gtk_widget_get_display (widget);
    seat = gdk_display_get_default_seat (display);
    pointer = gdk_seat_get_pointer (seat);

    x = 0;
    y = 0;

    surface = gdk_device_get_surface_at_position (pointer, &sx, &sy);
    if (surface != NULL)
    {
        native = GTK_WIDGET (gtk_native_get_for_surface (surface));
        if (native != NULL)
        {
            dx = sx;
            dy = sy;
            if (native != widget &&
                    gtk_widget_translate_coordinates (native, widget,
                                                     sx, sy, &dx, &dy))
            {
                /* translated */
            }
            x = (int) dx;
            y = (int) dy;
        }
    }

    /* Find out if we are anywhere close to the tree view edges
     * to see if we need to autoscroll.
     */
    if (x < AUTO_SCROLL_MARGIN)
    {
        *x_scroll_delta = (float)(x - AUTO_SCROLL_MARGIN);
    }

    gtk_widget_get_allocation (widget, &allocation);
    if (x > allocation.width - AUTO_SCROLL_MARGIN)
    {
        if (*x_scroll_delta != 0)
        {
            /* Already trying to scroll because of being too close to
             * the top edge -- must be the window is really short,
             * don't autoscroll.
             */
            return;
        }
        *x_scroll_delta = (float)(x - (allocation.width - AUTO_SCROLL_MARGIN));
    }

    if (y < AUTO_SCROLL_MARGIN)
    {
        *y_scroll_delta = (float)(y - AUTO_SCROLL_MARGIN);
    }

    if (y > allocation.height - AUTO_SCROLL_MARGIN)
    {
        if (*y_scroll_delta != 0)
        {
            /* Already trying to scroll because of being too close to
             * the top edge -- must be the window is really narrow,
             * don't autoscroll.
             */
            return;
        }
        *y_scroll_delta = (float)(y - (allocation.height - AUTO_SCROLL_MARGIN));
    }

    if (*x_scroll_delta == 0 && *y_scroll_delta == 0)
    {
        /* no work */
        return;
    }

    /* Adjust the scroll delta to the proper acceleration values depending on how far
     * into the sroll margins we are.
     * FIXME bugzilla.eazel.com 2486:
     * we could use an exponential acceleration factor here for better feel
     */
    if (*x_scroll_delta != 0)
    {
        *x_scroll_delta /= AUTO_SCROLL_MARGIN;
        *x_scroll_delta *= (MAX_AUTOSCROLL_DELTA - MIN_AUTOSCROLL_DELTA);
        *x_scroll_delta += MIN_AUTOSCROLL_DELTA;
    }

    if (*y_scroll_delta != 0)
    {
        *y_scroll_delta /= AUTO_SCROLL_MARGIN;
        *y_scroll_delta *= (MAX_AUTOSCROLL_DELTA - MIN_AUTOSCROLL_DELTA);
        *y_scroll_delta += MIN_AUTOSCROLL_DELTA;
    }

}

void
caja_drag_autoscroll_start (CajaDragInfo *drag_info,
                            GtkWidget        *widget,
                            GSourceFunc       callback,
                            gpointer          user_data)
{
    if (caja_drag_autoscroll_in_scroll_region (widget))
    {
        if (drag_info->auto_scroll_timeout_id == 0)
        {
            drag_info->waiting_to_autoscroll = TRUE;
            drag_info->start_auto_scroll_in = g_get_monotonic_time()
                                              + AUTOSCROLL_INITIAL_DELAY;

            drag_info->auto_scroll_timeout_id = g_timeout_add
                                                (AUTOSCROLL_TIMEOUT_INTERVAL,
                                                 callback,
                                                 user_data);
        }
    }
    else
    {
        if (drag_info->auto_scroll_timeout_id != 0)
        {
            g_source_remove (drag_info->auto_scroll_timeout_id);
            drag_info->auto_scroll_timeout_id = 0;
        }
    }
}

void
caja_drag_autoscroll_stop (CajaDragInfo *drag_info)
{
    if (drag_info->auto_scroll_timeout_id != 0)
    {
        g_source_remove (drag_info->auto_scroll_timeout_id);
        drag_info->auto_scroll_timeout_id = 0;
    }
}

gboolean
caja_drag_selection_includes_special_link (GList *selection_list)
{
    GList *node;

    for (node = selection_list; node != NULL; node = node->next)
    {
        char *uri;

        uri = ((CajaDragSelectionItem *) node->data)->uri;

        if (eel_uri_is_desktop (uri))
        {
            return TRUE;
        }
    }

    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Drag & drop slot proxy (used by the notebook tab bar and the       */
/* path bar buttons to forward drops to the active folder view).     */
/* ------------------------------------------------------------------ */

/* Mime types the slot proxy accepts, in no particular order; the best
 * match is picked from the drop's advertised formats. */
static const char * const slot_proxy_mime_types[] =
{
    CAJA_ICON_DND_Nexaris_ICON_LIST_TYPE,
    CAJA_ICON_DND_NETSCAPE_URL_TYPE,
    CAJA_ICON_DND_URI_LIST_TYPE,
    "text/uri",
};

static void drag_info_clear (CajaDragSlotProxyInfo *drag_info);
static void slot_proxy_handle_drop (GtkWidget             *widget,
                                    GdkDrop               *drop,
                                    CajaDragSlotProxyInfo *drag_info);
static void slot_proxy_update_status (GtkWidget             *widget,
                                      GdkDrop               *drop,
                                      CajaDragSlotProxyInfo *drag_info);

/* Parse a text/uri-list payload into a GList of uri strings. */
static GList *
uri_list_from_text (const char *data, gsize length)
{
    GList *uris;
    char *copy, *save = NULL;
    char *line;

    copy = g_strndup (data, length);
    uris = NULL;

    for (line = strtok_r (copy, "\n", &save); line != NULL;
            line = strtok_r (NULL, "\n", &save))
    {
        gsize len = strlen (line);

        while (len > 0 && (line[len - 1] == '\r' ||
                           g_ascii_isspace (line[len - 1])))
        {
            line[--len] = '\0';
        }

        if (len == 0 || line[0] == '#')
        {
            continue;
        }

        uris = g_list_prepend (uris, g_strdup (line));
    }

    g_free (copy);

    return g_list_reverse (uris);
}

/* Called when the async gdk_drop_read_async() completes. */
static void
slot_proxy_read_finished (GObject      *source_object,
                          GAsyncResult *res,
                          gpointer      user_data)
{
    CajaDragSlotProxyInfo *drag_info;
    GInputStream *stream;
    GError *error = NULL;
    const char *out_mime_type = NULL;
    GBytes *bytes = NULL;
    guchar buffer[8192];
    GString *accum = NULL;
    gssize n_read;

    drag_info = user_data;
    drag_info->read_in_progress = FALSE;

    stream = gdk_drop_read_finish (GDK_DROP (source_object), res,
                                   &out_mime_type, &error);
    if (stream == NULL)
    {
        /* read failed or was cancelled */
        g_clear_error (&error);
        return;
    }

    /* Read the whole stream. */
    accum = g_string_new (NULL);
    while ((n_read = g_input_stream_read (stream, buffer,
                                          sizeof (buffer), NULL,
                                          &error)) > 0)
    {
        g_string_append_len (accum, (const char *) buffer, n_read);
    }
    g_input_stream_close (stream, NULL, NULL);
    g_object_unref (stream);

    if (error != NULL)
    {
        g_string_free (accum, TRUE);
        g_clear_error (&error);
        return;
    }

    bytes = g_string_free_to_bytes (accum);

    g_assert (!drag_info->have_data);

    drag_info->have_data = TRUE;
    drag_info->have_valid_data = FALSE;
    drag_info->info = caja_drag_target_type_for_mime_type
                      (out_mime_type != NULL ? out_mime_type
                       : slot_proxy_mime_types[0]);

    if (g_bytes_get_size (bytes) == 0)
    {
        drag_info->have_valid_data = FALSE;
    }
    else if (drag_info->info == CAJA_ICON_DND_Nexaris_ICON_LIST)
    {
        const char *data;
        gsize length;

        data = g_bytes_get_data (bytes, &length);
        drag_info->data.selection_list =
            caja_drag_build_selection_list (data, length);

        drag_info->have_valid_data = drag_info->data.selection_list != NULL;
    }
    else if (drag_info->info == CAJA_ICON_DND_URI_LIST)
    {
        const char *data;
        gsize length;

        data = g_bytes_get_data (bytes, &length);
        drag_info->data.uri_list = uri_list_from_text (data, length);

        drag_info->have_valid_data = drag_info->data.uri_list != NULL;
    }
    else if (drag_info->info == CAJA_ICON_DND_NETSCAPE_URL)
    {
        const char *data;
        gsize length;

        data = g_bytes_get_data (bytes, &length);
        drag_info->data.netscape_url = g_strndup (data, length);

        drag_info->have_valid_data = drag_info->data.netscape_url != NULL;
    }

    g_bytes_unref (bytes);

    /* If the drop already happened (fast local drags), finish it now. */
    if (drag_info->drop_occured && drag_info->current_drop != NULL)
    {
        slot_proxy_handle_drop (drag_info->widget,
                                drag_info->current_drop,
                                drag_info);
    }
    else if (drag_info->current_drop != NULL &&
             !drag_info->drop_occured)
    {
        /* Data arrived while still dragging: update the drag status so
         * the highlight/action feedback appears without waiting for the
         * next motion event. */
        slot_proxy_update_status (drag_info->widget,
                                  drag_info->current_drop,
                                  drag_info);
    }
}

static void
drag_info_clear (CajaDragSlotProxyInfo *drag_info)
{
    if (drag_info->have_data)
    {
        if (drag_info->info == CAJA_ICON_DND_Nexaris_ICON_LIST)
        {
            caja_drag_destroy_selection_list (drag_info->data.selection_list);
        }
        else if (drag_info->info == CAJA_ICON_DND_URI_LIST)
        {
            g_list_free (drag_info->data.uri_list);
        }
        else if (drag_info->info == CAJA_ICON_DND_NETSCAPE_URL)
        {
            g_free (drag_info->data.netscape_url);
        }
    }

    drag_info->have_data = FALSE;
    drag_info->have_valid_data = FALSE;

    drag_info->drop_occured = FALSE;
    drag_info->current_drop = NULL;

    if (drag_info->read_cancellable != NULL)
    {
        g_cancellable_cancel (drag_info->read_cancellable);
        g_clear_object (&drag_info->read_cancellable);
    }
    drag_info->read_in_progress = FALSE;
}

/* Compute the drop action for the current drag_info state, the same
 * way the old slot_proxy_drag_motion() did. */
static int
slot_proxy_get_action (GtkWidget               *widget,
                       GdkDrop                 *drop,
                       CajaDragSlotProxyInfo   *drag_info)
{
    CajaWindowSlotInfo *target_slot;
    GtkWidget *window;
    int action;
    char *target_uri;

    action = 0;

    window = gtk_widget_get_toplevel (widget);
    g_assert (CAJA_IS_WINDOW_INFO (window));

    target_uri = NULL;
    if (drag_info->target_location != NULL)
    {
        target_uri = g_file_get_uri (drag_info->target_location);
    }
    else
    {
        if (drag_info->target_slot != NULL)
        {
            target_slot = drag_info->target_slot;
        }
        else
        {
            target_slot = caja_window_info_get_active_slot (CAJA_WINDOW_INFO (window));
        }

        if (target_slot != NULL)
        {
            target_uri = caja_window_slot_info_get_current_location (target_slot);
        }
    }

    if (drag_info->have_data &&
            drag_info->have_valid_data)
    {
        if (drag_info->info == CAJA_ICON_DND_Nexaris_ICON_LIST)
        {
            caja_drag_default_drop_action_for_icons (drop, target_uri,
                    drag_info->data.selection_list,
                    &action);
        }
        else if (drag_info->info == CAJA_ICON_DND_URI_LIST)
        {
            action = caja_drag_default_drop_action_for_uri_list (drop, target_uri);
        }
        else if (drag_info->info == CAJA_ICON_DND_NETSCAPE_URL)
        {
            action = caja_drag_default_drop_action_for_netscape_url (drop);
        }
    }

    g_free (target_uri);

    return action;
}

/* Update the drag status/highlight for the widget after the drop data
 * became available. */
static void
slot_proxy_update_status (GtkWidget             *widget,
                          GdkDrop               *drop,
                          CajaDragSlotProxyInfo *drag_info)
{
    int action;

    action = slot_proxy_get_action (widget, drop, drag_info);

    if (action != 0)
    {
        gtk_widget_add_css_class (widget, "drag-highlight");
    }
    else
    {
        gtk_widget_remove_css_class (widget, "drag-highlight");
    }

    gdk_drop_status (drop, action, action);
}

/* Start an async read of the drop payload if we don't have data yet. */
static void
slot_proxy_ensure_data (GtkWidget             *widget,
                        GdkDrop               *drop,
                        CajaDragSlotProxyInfo *drag_info)
{
    static GdkContentFormats *accepted_formats = NULL;
    const char *mime_type;

    if (drag_info->have_data || drag_info->read_in_progress)
    {
        return;
    }

    if (accepted_formats == NULL)
    {
        accepted_formats = gdk_content_formats_new ((const char **) slot_proxy_mime_types,
                                                    G_N_ELEMENTS (slot_proxy_mime_types));
    }

    mime_type = caja_drag_find_drop_mime_type (drop, accepted_formats);
    if (mime_type == NULL)
    {
        return;
    }

    if (drag_info->read_cancellable == NULL)
    {
        drag_info->read_cancellable = g_cancellable_new ();
    }
    else
    {
        g_cancellable_reset (drag_info->read_cancellable);
    }

    drag_info->read_in_progress = TRUE;
    drag_info->widget = widget;
    drag_info->current_drop = drop;

    {
        const char *mime_types[2];
        mime_types[0] = mime_type;
        mime_types[1] = NULL;

        gdk_drop_read_async (drop, mime_types, G_PRIORITY_DEFAULT,
                             drag_info->read_cancellable,
                             slot_proxy_read_finished, drag_info);
    }
}

static GdkDragAction
slot_proxy_drag_motion (GtkDropTargetAsync *target,
                        GdkDrop            *drop,
                        double              x,
                        double              y,
                        gpointer            user_data)
{
    CajaDragSlotProxyInfo *drag_info;
    GtkWidget *widget;
    int action;

    drag_info = user_data;
    widget = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (target));

    /* GTK4 has no equivalent of gtk_drag_get_source_widget(); the old
     * code skipped highlighting when the drag originated from the same
     * widget.  TODO: find a GTK4 way to detect same-widget drags. */

    slot_proxy_ensure_data (widget, drop, drag_info);

    if (drag_info->have_data && drag_info->have_valid_data)
    {
        action = slot_proxy_get_action (widget, drop, drag_info);
    }
    else
    {
        /* Data has not arrived yet (or is invalid): accept whatever the
         * drop offers; the status is refined once the async read
         * completes in slot_proxy_read_finished(). */
        action = gdk_drop_get_actions (drop) &
                 (GDK_ACTION_MOVE | GDK_ACTION_COPY | GDK_ACTION_LINK |
                  GDK_ACTION_ASK);
    }

    if (action != 0)
    {
        gtk_widget_add_css_class (widget, "drag-highlight");
    }
    else
    {
        gtk_widget_remove_css_class (widget, "drag-highlight");
    }

    return action;
}

static void
slot_proxy_drag_leave (GtkDropTargetAsync *target,
                       GdkDrop            *drop,
                       gpointer            user_data)
{
    CajaDragSlotProxyInfo *drag_info;
    GtkWidget *widget;

    drag_info = user_data;
    widget = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (target));

    gtk_widget_remove_css_class (widget, "drag-highlight");
    drag_info_clear (drag_info);
}

static gboolean
slot_proxy_drag_drop (GtkDropTargetAsync *target,
                      GdkDrop            *drop,
                      double              x,
                      double              y,
                      gpointer            user_data)
{
    CajaDragSlotProxyInfo *drag_info;
    GtkWidget *widget;

    drag_info = user_data;
    widget = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (target));

    drag_info->drop_occured = TRUE;
    drag_info->widget = widget;
    drag_info->current_drop = drop;

    /* If the data was already read during drag-motion, finish the drop
     * right away; otherwise the read callback will finish it. */
    if (drag_info->have_data)
    {
        slot_proxy_handle_drop (widget, drop, drag_info);
        return TRUE;
    }

    slot_proxy_ensure_data (widget, drop, drag_info);

    if (!drag_info->read_in_progress)
    {
        /* No acceptable mime type: refuse the drop. */
        return FALSE;
    }

    /* Accept the drop; it is finished asynchronously once the payload
     * has been read. */
    return TRUE;
}

static void
slot_proxy_handle_drop (GtkWidget             *widget,
                        GdkDrop               *drop,
                        CajaDragSlotProxyInfo *drag_info)
{
    GtkWidget *window;
    CajaWindowSlotInfo *target_slot;
    CajaView *target_view;
    char *target_uri;
    GdkDragAction selected_action;
    gboolean success;

    selected_action = caja_drag_drop_selected_action (drop);

    if (!drag_info->have_data ||
            !drag_info->have_valid_data)
    {
        gdk_drop_finish (drop, GDK_ACTION_NONE);
        drag_info_clear (drag_info);
        return;
    }

    window = gtk_widget_get_toplevel (widget);
    g_assert (CAJA_IS_WINDOW_INFO (window));

    if (drag_info->target_slot != NULL)
    {
        target_slot = drag_info->target_slot;
    }
    else
    {
        target_slot = caja_window_info_get_active_slot (CAJA_WINDOW_INFO (window));
    }

    target_uri = NULL;
    if (drag_info->target_location != NULL)
    {
        target_uri = g_file_get_uri (drag_info->target_location);
    }
    else if (target_slot != NULL)
    {
        target_uri = caja_window_slot_info_get_current_location (target_slot);
    }

    target_view = NULL;
    if (target_slot != NULL)
    {
        target_view = caja_window_slot_info_get_current_view (target_slot);
    }

    success = FALSE;
    if (target_slot != NULL && target_view != NULL)
    {
        if (drag_info->info == CAJA_ICON_DND_Nexaris_ICON_LIST)
        {
            GList *uri_list;

            uri_list = caja_drag_uri_list_from_selection_list (drag_info->data.selection_list);
            g_assert (uri_list != NULL);

            caja_view_drop_proxy_received_uris (target_view,
                                                uri_list,
                                                target_uri,
                                                selected_action);
            g_list_free_full (uri_list, g_free);
            success = TRUE;
        }
        else if (drag_info->info == CAJA_ICON_DND_URI_LIST)
        {
            caja_view_drop_proxy_received_uris (target_view,
                                                drag_info->data.uri_list,
                                                target_uri,
                                                selected_action);
            success = TRUE;
        }
        if (drag_info->info == CAJA_ICON_DND_NETSCAPE_URL)
        {
            caja_view_drop_proxy_received_netscape_url (target_view,
                    drag_info->data.netscape_url,
                    target_uri,
                    selected_action);
            success = TRUE;
        }
    }

    if (success)
    {
        gdk_drop_finish (drop, selected_action);
    }
    else
    {
        gdk_drop_finish (drop, GDK_ACTION_NONE);
    }

    if (target_view != NULL)
    {
        g_object_unref (target_view);
    }

    g_free (target_uri);

    drag_info_clear (drag_info);
}

void
caja_drag_slot_proxy_init (GtkWidget *widget,
                           CajaDragSlotProxyInfo *drag_info)
{
    GtkDropTargetAsync *target;
    GdkContentFormats *formats;

    g_assert (GTK_IS_WIDGET (widget));
    g_assert (drag_info != NULL);

    formats = gdk_content_formats_new ((const char **) slot_proxy_mime_types,
                                       G_N_ELEMENTS (slot_proxy_mime_types));

    /* GTK4 replacement for gtk_drag_dest_set() + the drag-motion /
     * drag-drop / drag-data-received / drag-leave signal handlers. */
    /* gtk_drop_target_async_new() takes ownership of @formats
     * (transfer full); do not unref it here. */
    target = gtk_drop_target_async_new (formats,
                                        GDK_ACTION_MOVE |
                                        GDK_ACTION_COPY |
                                        GDK_ACTION_LINK |
                                        GDK_ACTION_ASK);

    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (target));

    g_signal_connect (target, "drag-enter",
                      G_CALLBACK (slot_proxy_drag_motion),
                      drag_info);
    g_signal_connect (target, "drag-motion",
                      G_CALLBACK (slot_proxy_drag_motion),
                      drag_info);
    g_signal_connect (target, "drag-leave",
                      G_CALLBACK (slot_proxy_drag_leave),
                      drag_info);
    g_signal_connect (target, "drop",
                      G_CALLBACK (slot_proxy_drag_drop),
                      drag_info);

    drag_info->widget = widget;
}

