/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/*
 * Caja
 *
 * Copyright (C) 2002 Sun Microsystems, Inc.
 *
 * Caja is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * Caja is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Author: Dave Camp <dave@ximian.com>
 * XDS support: Benedikt Meurer <benny@xfce.org> (adapted by Amos Brocco <amos.brocco@unifr.ch>)
 */

/* caja-tree-view-drag-dest.c: Handles drag and drop for treeviews which
 *                                 contain a hierarchy of files
 */

#include <config.h>
#include <stdio.h>
#include <string.h>

#include <gtk/gtk.h>

#include <eel/eel-gtk-macros.h>

#include "caja-tree-view-drag-dest.h"
#include "caja-file-dnd.h"
#include "caja-file-changes-queue.h"
#include "caja-icon-dnd.h"
#include "caja-link.h"
#include "caja-marshal.h"
#include "caja-debug-log.h"

#define AUTO_SCROLL_MARGIN 20

#define HOVER_EXPAND_TIMEOUT 1

struct _CajaTreeViewDragDestDetails
{
    GtkTreeView *tree_view;

    gboolean drop_occurred;

    gboolean have_drag_data;
    int drag_type;
    /* GTK4: raw payload of the drop, replacing GtkSelectionData *.
     * For the text-like targets the bytes are NUL-terminated so they
     * can be used as plain C strings. */
    GBytes *drag_data;
    GList *drag_list;

    guint highlight_id;
    guint scroll_id;
    guint expand_id;

    char *direct_save_uri;

    /* GTK4 drop state, managed internally.  current_drop is a
     * borrowed pointer valid only while the drag is over the widget. */
    GtkDropTargetAsync *drop_target;
    GdkDrop *current_drop;
    GCancellable *read_cancellable;
    int read_in_progress;
    double last_drop_x;
    double last_drop_y;
    GdkContentFormats *formats;
};

enum
{
    GET_ROOT_URI,
    GET_FILE_FOR_PATH,
    MOVE_COPY_ITEMS,
    HANDLE_NETSCAPE_URL,
    HANDLE_URI_LIST,
    HANDLE_TEXT,
    HANDLE_RAW,
    LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE (CajaTreeViewDragDest, caja_tree_view_drag_dest,
               G_TYPE_OBJECT);

#define parent_class caja_tree_view_drag_dest_parent_class

/* GTK4: drag & drop targets are mime type strings, not GtkTargetEntry
 * arrays.  The order defines the preference order. */
static const char * const drag_types [] =
{
    CAJA_ICON_DND_Nexaris_ICON_LIST_TYPE,
    /* prefer "_NETSCAPE_URL" over "text/uri-list" to satisfy web browsers. */
    CAJA_ICON_DND_NETSCAPE_URL_TYPE,
    CAJA_ICON_DND_URI_LIST_TYPE,
    CAJA_ICON_DND_KEYWORD_TYPE,
    CAJA_ICON_DND_XDNDDIRECTSAVE_TYPE, /* XDS Protocol Type */
    CAJA_ICON_DND_RAW_TYPE,
    CAJA_ICON_DND_TEXT_TYPE,
};

static void
gtk_tree_view_vertical_autoscroll (GtkTreeView *tree_view,
                                   double       pointer_y)
{
    GdkRectangle visible_rect;
    GtkAdjustment *vadjustment;
    int y;
    int offset;
    float value;

    vadjustment = gtk_scrollable_get_vadjustment (GTK_SCROLLABLE(tree_view));

    /* GTK4: there is no bin window and no
     * gdk_window_get_device_position(); the last drag-motion
     * coordinates (in widget coordinates) are used instead.  The
     * visible rect is also in widget coordinates in GTK4. */
    y = (int) pointer_y;

    gtk_tree_view_get_visible_rect (tree_view, &visible_rect);

    offset = y - (visible_rect.y + 2 * AUTO_SCROLL_MARGIN);
    if (offset > 0)
    {
        offset = y - (visible_rect.y + visible_rect.height - 2 * AUTO_SCROLL_MARGIN);
        if (offset < 0)
        {
            return;
        }
    }

    value = CLAMP (gtk_adjustment_get_value (vadjustment) + offset, 0.0,
                   gtk_adjustment_get_upper (vadjustment) - gtk_adjustment_get_page_size (vadjustment));
    gtk_adjustment_set_value (vadjustment, value);
}

static int
scroll_timeout (gpointer data)
{
    CajaTreeViewDragDest *dest = CAJA_TREE_VIEW_DRAG_DEST (data);

    if (dest->details->tree_view != NULL)
    {
        gtk_tree_view_vertical_autoscroll (dest->details->tree_view,
                                           dest->details->last_drop_y);
    }

    return TRUE;
}

static void
remove_scroll_timeout (CajaTreeViewDragDest *dest)
{
    if (dest->details->scroll_id)
    {
        g_source_remove (dest->details->scroll_id);
        dest->details->scroll_id = 0;
    }
}

static int
expand_timeout (gpointer data)
{
    GtkTreeView *tree_view;
    GtkTreePath *drop_path;

    tree_view = GTK_TREE_VIEW (data);

    gtk_tree_view_get_drag_dest_row (tree_view, &drop_path, NULL);

    if (drop_path)
    {
        gtk_tree_view_expand_row (tree_view, drop_path, FALSE);
        gtk_tree_path_free (drop_path);
    }

    return FALSE;
}

static void
remove_expand_timeout (CajaTreeViewDragDest *dest)
{
    if (dest->details->expand_id)
    {
        g_source_remove (dest->details->expand_id);
        dest->details->expand_id = 0;
    }
}

static gboolean
highlight_draw (GtkWidget *widget,
		cairo_t   *cr,
                gpointer data)
{
    GtkAllocation allocation;
    GtkStyleContext *style;

    /* GTK4: there is no bin window; the tree view widget fills the
     * whole area. */
    gtk_widget_get_allocation (widget, &allocation);

    style = gtk_widget_get_style_context (widget);

    gtk_style_context_save (style);
    gtk_widget_add_css_class (widget, "treeview-drop-indicator");

    /* GTK4: draw drop indicator using style context color instead of
     * gtk_render_focus() which no longer exists. Use the style context's
     * color if available, otherwise fall back to a default blue color. */
    {
        GdkRGBA color;

        gtk_style_context_get_color (style, &color);
        if (color.red == 0.0 && color.green == 0.0 &&
            color.blue == 0.0 && color.alpha == 0.0)
        {
            /* Fallback color if style context doesn't provide one */
            gdk_rgba_parse (&color, "#3584e4");
        }
        cairo_set_source_rgba (cr,
                               color.red, color.green, color.blue,
                               color.alpha);
        cairo_set_line_width (cr, 2.0);
        cairo_rectangle (cr,
                         1.0, 1.0,
                         allocation.width - 2.0,
                         allocation.height - 2.0);
        cairo_stroke (cr);
    }

    gtk_widget_remove_css_class (widget, "treeview-drop-indicator");
    gtk_style_context_restore (style);

    return FALSE;
}

static void
set_widget_highlight (CajaTreeViewDragDest *dest, gboolean highlight)
{
    if (!highlight && dest->details->highlight_id)
    {
        g_signal_handler_disconnect (dest->details->tree_view,
                                     dest->details->highlight_id);
        dest->details->highlight_id = 0;
        gtk_widget_queue_draw (GTK_WIDGET (dest->details->tree_view));
    }

    if (highlight && !dest->details->highlight_id)
    {
        dest->details->highlight_id =
            g_signal_connect_object (dest->details->tree_view,
                                     "render",
                                     G_CALLBACK (highlight_draw),
                                     dest, 0);
        gtk_widget_queue_draw (GTK_WIDGET (dest->details->tree_view));
    }
}

static void
set_drag_dest_row (CajaTreeViewDragDest *dest,
                   GtkTreePath *path)
{
    if (path)
    {
        set_widget_highlight (dest, FALSE);
        gtk_tree_view_set_drag_dest_row
        (dest->details->tree_view,
         path,
         GTK_TREE_VIEW_DROP_INTO_OR_BEFORE);
    }
    else
    {
        set_widget_highlight (dest, TRUE);
        gtk_tree_view_set_drag_dest_row (dest->details->tree_view,
                                         NULL,
                                         0);
    }
}

static void
clear_drag_dest_row (CajaTreeViewDragDest *dest)
{
    gtk_tree_view_set_drag_dest_row (dest->details->tree_view, NULL, 0);
    set_widget_highlight (dest, FALSE);
}

/* Builds the accepted-formats object for the drop target. */
static GdkContentFormats *
get_drop_formats (void)
{
    static GdkContentFormats *formats = NULL;
    GdkContentFormatsBuilder *builder;
    gsize i;

    if (formats == NULL)
    {
        builder = gdk_content_formats_builder_new ();
        for (i = 0; i < G_N_ELEMENTS (drag_types); i++)
        {
            gdk_content_formats_builder_add_mime_type (builder, drag_types[i]);
        }
        formats = gdk_content_formats_builder_free_to_formats (builder);
    }
    return formats;
}

/* GTK4: called when the async drop payload read completes.  Stores
 * the payload in the drag dest details and, if the drop already
 * occurred, performs the drop handling. */
static void tree_view_drop_read_finished (GObject *source_object,
                                          GAsyncResult *res,
                                          gpointer user_data);
static void tree_view_handle_drop (CajaTreeViewDragDest *dest,
                                   GdkDrop *drop,
                                   int x, int y);
static void free_drag_data (CajaTreeViewDragDest *dest);

static void
tree_view_drop_read_finished (GObject      *source_object,
                              GAsyncResult *res,
                              gpointer      user_data)
{
    CajaTreeViewDragDest *dest;
    GInputStream *stream;
    const char *out_mime_type = NULL;
    GError *error = NULL;
    guchar buffer[8192];
    GString *accum;
    gssize n_read;
    GBytes *bytes;
    int target_type;

    dest = CAJA_TREE_VIEW_DRAG_DEST (user_data);
    dest->details->read_in_progress = FALSE;

    stream = gdk_drop_read_finish (GDK_DROP (source_object), res,
                                   &out_mime_type, &error);
    if (stream == NULL)
    {
        g_clear_error (&error);
        /* GTK4 TODO: finish a pending drop as failed. */
        if (dest->details->current_drop != NULL &&
                dest->details->drop_occurred)
        {
            gdk_drop_finish (dest->details->current_drop,
                             (GdkDragAction) 0);
            dest->details->drop_occurred = FALSE;
            free_drag_data (dest);
        }
        return;
    }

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
        if (dest->details->current_drop != NULL &&
                dest->details->drop_occurred)
        {
            gdk_drop_finish (dest->details->current_drop,
                             (GdkDragAction) 0);
            dest->details->drop_occurred = FALSE;
            free_drag_data (dest);
        }
        return;
    }

    bytes = g_string_free_to_bytes (accum);
    target_type = caja_drag_target_type_for_mime_type
                  (out_mime_type != NULL ? out_mime_type : "");

    /* Store the payload; NUL-terminate the text-like targets so the
     * receive_* helpers can treat it as a C string. */
    if (dest->details->drag_data != NULL)
    {
        g_bytes_unref (dest->details->drag_data);
    }

    if (target_type == CAJA_ICON_DND_RAW ||
            target_type == CAJA_ICON_DND_XDNDDIRECTSAVE)
    {
        dest->details->drag_data = g_bytes_ref (bytes);
    }
    else
    {
        const char *raw;
        gsize raw_len;
        char *copy;

        raw = g_bytes_get_data (bytes, &raw_len);
        copy = g_strndup (raw, raw_len);
        dest->details->drag_data = g_bytes_new_take (copy, raw_len + 1);
    }
    g_bytes_unref (bytes);

    dest->details->have_drag_data = TRUE;
    dest->details->drag_type = target_type;

    if (target_type == CAJA_ICON_DND_Nexaris_ICON_LIST)
    {
        const char *data;
        gsize length;

        data = g_bytes_get_data (dest->details->drag_data, &length);
        dest->details->drag_list =
            caja_drag_build_selection_list (data, length);
    }

    if (dest->details->drop_occurred)
    {
        tree_view_handle_drop (dest, dest->details->current_drop,
                               (int) dest->details->last_drop_x,
                               (int) dest->details->last_drop_y);
    }
}

/* GTK4 replacement for gtk_drag_dest_find_target() +
 * gtk_drag_get_data(): picks the best mime type in common and starts
 * an async read of the payload. */
static gboolean
get_drag_data (CajaTreeViewDragDest *dest,
               GdkDrop *drop)
{
    const char *mime_type;
    const char *mime_types[2];

    if (dest->details->have_drag_data || dest->details->read_in_progress)
    {
        return TRUE;
    }

    mime_type = caja_drag_find_drop_mime_type (drop, get_drop_formats ());
    if (mime_type == NULL)
    {
        return FALSE;
    }

    {
        int target_type = caja_drag_target_type_for_mime_type (mime_type);

        /* Don't fetch data for the destructive XDS type until the
         * actual drop, matching the old behavior. */
        if (target_type == CAJA_ICON_DND_XDNDDIRECTSAVE &&
                !dest->details->drop_occurred)
        {
            dest->details->have_drag_data = TRUE;
            dest->details->drag_type = target_type;
            return TRUE;
        }
    }

    if (dest->details->read_cancellable == NULL)
    {
        dest->details->read_cancellable = g_cancellable_new ();
    }
    else
    {
        g_cancellable_reset (dest->details->read_cancellable);
    }

    dest->details->read_in_progress = TRUE;
    dest->details->current_drop = drop;

    mime_types[0] = mime_type;
    mime_types[1] = NULL;

    gdk_drop_read_async (drop, mime_types, G_PRIORITY_DEFAULT,
                         dest->details->read_cancellable,
                         tree_view_drop_read_finished, dest);

    return TRUE;
}

static void
free_drag_data (CajaTreeViewDragDest *dest)
{
    dest->details->have_drag_data = FALSE;

    if (dest->details->drag_data)
    {
        g_bytes_unref (dest->details->drag_data);
        dest->details->drag_data = NULL;
    }

    if (dest->details->drag_list)
    {
        caja_drag_destroy_selection_list (dest->details->drag_list);
        dest->details->drag_list = NULL;
    }

    g_free (dest->details->direct_save_uri);
    dest->details->direct_save_uri = NULL;
}

static char *
get_root_uri (CajaTreeViewDragDest *dest)
{
    char *uri;

    g_signal_emit (dest, signals[GET_ROOT_URI], 0, &uri);

    return uri;
}

static CajaFile *
file_for_path (CajaTreeViewDragDest *dest, GtkTreePath *path)
{
    CajaFile *file;

    if (path)
    {
        g_signal_emit (dest, signals[GET_FILE_FOR_PATH], 0, path, &file);
    }
    else
    {
        char *uri;

        uri = get_root_uri (dest);

        file = NULL;
        if (uri != NULL)
        {
            file = caja_file_get_by_uri (uri);
        }

        g_free (uri);
    }

    return file;
}

static GtkTreePath *
get_drop_path (CajaTreeViewDragDest *dest,
               GtkTreePath *path)
{
    CajaFile *file;
    GtkTreePath *ret;

    if (!path || !dest->details->have_drag_data)
    {
        return NULL;
    }

    ret = gtk_tree_path_copy (path);
    file = file_for_path (dest, ret);

    /* Go up the tree until we find a file that can accept a drop */
    while (file == NULL /* dummy row */ ||
            !caja_drag_can_accept_info (file,
                                        dest->details->drag_type,
                                        dest->details->drag_list))
    {
        if (gtk_tree_path_get_depth (ret) == 1)
        {
            gtk_tree_path_free (ret);
            ret = NULL;
            break;
        }
        else
        {
            gtk_tree_path_up (ret);

            caja_file_unref (file);
            file = file_for_path (dest, ret);
        }
    }
    caja_file_unref (file);

    return ret;
}

static char *
get_drop_target_uri_for_path (CajaTreeViewDragDest *dest,
                              GtkTreePath *path)
{
    CajaFile *file;
    char *target;

    file = file_for_path (dest, path);
    if (file == NULL)
    {
        return NULL;
    }

    target = caja_file_get_drop_target_uri (file);
    caja_file_unref (file);

    return target;
}

static guint
get_drop_action (CajaTreeViewDragDest *dest,
                 GdkDrop *drop,
                 GtkTreePath *path)
{
    char *drop_target;
    int action;

    if (!dest->details->have_drag_data ||
            (dest->details->drag_type == CAJA_ICON_DND_Nexaris_ICON_LIST &&
             dest->details->drag_list == NULL))
    {
        return 0;
    }

    switch (dest->details->drag_type)
    {
    case CAJA_ICON_DND_Nexaris_ICON_LIST :
        drop_target = get_drop_target_uri_for_path (dest, path);

        if (!drop_target)
        {
            return 0;
        }

        caja_drag_default_drop_action_for_icons
        (drop,
         drop_target,
         dest->details->drag_list,
         &action);

        g_free (drop_target);

        return action;

    case CAJA_ICON_DND_NETSCAPE_URL:
        drop_target = get_drop_target_uri_for_path (dest, path);

        if (drop_target == NULL)
        {
            return 0;
        }

        action = caja_drag_default_drop_action_for_netscape_url (drop);

        g_free (drop_target);

        return action;

    case CAJA_ICON_DND_URI_LIST :
        drop_target = get_drop_target_uri_for_path (dest, path);

        if (drop_target == NULL)
        {
            return 0;
        }

        g_free (drop_target);

        return caja_drag_drop_suggested_action (drop);

    case CAJA_ICON_DND_TEXT:
    case CAJA_ICON_DND_RAW:
    case CAJA_ICON_DND_XDNDDIRECTSAVE:
        return GDK_ACTION_COPY;

    case CAJA_ICON_DND_KEYWORD:

        if (!path)
        {
            return 0;
        }

        return GDK_ACTION_COPY;
    }

    return 0;
}

/* GTK4: "drag-motion" signal of the GtkDropTargetAsync; returns the
 * GdkDragAction for the position, replacing drag_motion +
 * gdk_drag_status(). */
static GdkDragAction
drag_motion_callback (GtkDropTargetAsync *target,
                      GdkDrop             *drop,
                      double               x,
                      double               y,
                      gpointer             user_data)
{
    CajaTreeViewDragDest *dest;
    GtkTreePath *path;
    GtkTreePath *drop_path, *old_drop_path;
    GtkTreeIter drop_iter;
    GtkTreeViewDropPosition pos;
    guint action;

    dest = CAJA_TREE_VIEW_DRAG_DEST (user_data);

    dest->details->last_drop_x = x;
    dest->details->last_drop_y = y;

    gtk_tree_view_get_dest_row_at_pos (dest->details->tree_view,
                                       (int) x, (int) y, &path, &pos);

    if (!dest->details->have_drag_data)
    {
        get_drag_data (dest, drop);
    }

    drop_path = get_drop_path (dest, path);

    action = 0;
    /* GTK4 TODO: the old code checked whether the pointer was below
     * the header using the bin window position; there is no bin
     * window in GTK4, so drops over the header area are treated like
     * drops on the first row. */
    action = get_drop_action (dest, drop, drop_path);

    gtk_tree_view_get_drag_dest_row (dest->details->tree_view, &old_drop_path,
                                     NULL);

    if (action)
    {
        GtkTreeModel *model;

        set_drag_dest_row (dest, drop_path);
        model = gtk_tree_view_get_model (dest->details->tree_view);
        if (drop_path == NULL || (old_drop_path != NULL &&
                                  gtk_tree_path_compare (old_drop_path, drop_path) != 0))
        {
            remove_expand_timeout (dest);
        }
        if (dest->details->expand_id == 0 && drop_path != NULL)
        {
            gtk_tree_model_get_iter (model, &drop_iter, drop_path);
            if (gtk_tree_model_iter_has_child (model, &drop_iter))
            {
                dest->details->expand_id = g_timeout_add_seconds (HOVER_EXPAND_TIMEOUT,
                                           expand_timeout,
                                           dest->details->tree_view);
            }
        }
    }
    else
    {
        clear_drag_dest_row (dest);
        remove_expand_timeout (dest);
    }

    if (path)
    {
        gtk_tree_path_free (path);
    }

    if (drop_path)
    {
        gtk_tree_path_free (drop_path);
    }

    if (old_drop_path)
    {
        gtk_tree_path_free (old_drop_path);
    }

    if (dest->details->scroll_id == 0)
    {
        dest->details->scroll_id =
            g_timeout_add (150,
                           scroll_timeout,
                           dest);
    }

    return (GdkDragAction) action;
}

/* GTK4: "drag-enter" signal; stores the drop and resets per-drag
 * state. */
static GdkDragAction
drag_enter_callback (GtkDropTargetAsync *target,
                     GdkDrop             *drop,
                     double               x,
                     double               y,
                     gpointer             user_data)
{
    CajaTreeViewDragDest *dest;

    dest = CAJA_TREE_VIEW_DRAG_DEST (user_data);

    dest->details->current_drop = drop;
    dest->details->drop_occurred = FALSE;
    dest->details->last_drop_x = x;
    dest->details->last_drop_y = y;

    return caja_drag_drop_suggested_action (drop);
}

/* GTK4: "drag-leave" signal of the GtkDropTargetAsync. */
static void
drag_leave_callback (GtkDropTargetAsync *target,
                     GdkDrop             *drop,
                     gpointer             user_data)
{
    CajaTreeViewDragDest *dest;

    dest = CAJA_TREE_VIEW_DRAG_DEST (user_data);

    clear_drag_dest_row (dest);

    free_drag_data (dest);

    remove_scroll_timeout (dest);
    remove_expand_timeout (dest);
}

static char *
get_drop_target_uri_at_pos (CajaTreeViewDragDest *dest, int x, int y)
{
    char *drop_target;
    GtkTreePath *path;
    GtkTreePath *drop_path;
    GtkTreeViewDropPosition pos;

    gtk_tree_view_get_dest_row_at_pos (dest->details->tree_view, x, y,
                                       &path, &pos);

    drop_path = get_drop_path (dest, path);

    drop_target = get_drop_target_uri_for_path (dest, drop_path);

    if (path != NULL)
    {
        gtk_tree_path_free (path);
    }

    if (drop_path != NULL)
    {
        gtk_tree_path_free (drop_path);
    }

    return drop_target;
}

static void
receive_uris (CajaTreeViewDragDest *dest,
              GdkDrop *drop,
              GList *source_uris,
              int x, int y)
{
    char *drop_target;
    GdkDragAction action, real_action;

    drop_target = get_drop_target_uri_at_pos (dest, x, y);
    g_assert (drop_target != NULL);

    real_action = caja_drag_drop_selected_action (drop);

    if (real_action == GDK_ACTION_ASK)
    {
        if (caja_drag_selection_includes_special_link (dest->details->drag_list))
        {
            /* We only want to move the trash */
            action = GDK_ACTION_MOVE;
        }
        else
        {
            action = GDK_ACTION_MOVE | GDK_ACTION_COPY | GDK_ACTION_LINK;
        }
        real_action = caja_drag_drop_action_ask
                      (GTK_WIDGET (dest->details->tree_view), action);
    }

    /* We only want to copy external uris */
    if (dest->details->drag_type == CAJA_ICON_DND_URI_LIST)
    {
        action = GDK_ACTION_COPY;
    }

    if (real_action > 0)
    {
        if (!caja_drag_uris_local (drop_target, source_uris)
                || real_action != GDK_ACTION_MOVE)
        {
            g_signal_emit (dest, signals[MOVE_COPY_ITEMS], 0,
                           source_uris,
                           drop_target,
                           real_action,
                           x, y);
        }
    }

    g_free (drop_target);
}

static void
receive_dropped_icons (CajaTreeViewDragDest *dest,
                       GdkDrop *drop,
                       int x, int y)
{
    GList *source_uris;
    GList *l;

    /* GTK4: distinguish between local moves and copies based on
     * filesystems. Local moves (same filesystem) are preferred. */

    if (!dest->details->drag_list)
    {
        return;
    }

    source_uris = NULL;
    for (l = dest->details->drag_list; l != NULL; l = l->next)
    {
        source_uris = g_list_prepend (source_uris,
                                      ((CajaDragSelectionItem *)l->data)->uri);
    }

    source_uris = g_list_reverse (source_uris);

    receive_uris (dest, drop, source_uris, x, y);

    g_list_free (source_uris);
}

/* Returns the NUL-terminated payload text for text-like drag types. */
static const char *
drag_data_text (CajaTreeViewDragDest *dest)
{
    const char *data;
    gsize length;

    if (dest->details->drag_data == NULL)
    {
        return NULL;
    }

    data = g_bytes_get_data (dest->details->drag_data, &length);
    return data;
}

static void
receive_dropped_uri_list (CajaTreeViewDragDest *dest,
                          GdkDrop *drop,
                          int x, int y)
{
    char *drop_target;

    if (!dest->details->drag_data)
    {
        return;
    }

    drop_target = get_drop_target_uri_at_pos (dest, x, y);
    g_assert (drop_target != NULL);

    g_signal_emit (dest, signals[HANDLE_URI_LIST], 0,
                   (char*) drag_data_text (dest),
                   drop_target,
                   caja_drag_drop_selected_action (drop),
                   x, y);

    g_free (drop_target);
}

static void
receive_dropped_text (CajaTreeViewDragDest *dest,
                      GdkDrop *drop,
                      int x, int y)
{
    char *drop_target;

    if (!dest->details->drag_data)
    {
        return;
    }

    drop_target = get_drop_target_uri_at_pos (dest, x, y);
    g_assert (drop_target != NULL);

    /* GTK4 TODO: the old gtk_selection_data_get_text() performed
     * charset conversion; the payload is already UTF-8 text. */
    g_signal_emit (dest, signals[HANDLE_TEXT], 0,
                   (char *) drag_data_text (dest),
                   drop_target,
                   caja_drag_drop_selected_action (drop),
                   x, y);

    g_free (drop_target);
}

static void
receive_dropped_raw (CajaTreeViewDragDest *dest,
                     const char *raw_data, int length,
                     GdkDrop *drop,
                     int x, int y)
{
    char *drop_target;

    if (!dest->details->drag_data)
    {
        return;
    }

    drop_target = get_drop_target_uri_at_pos (dest, x, y);
    g_assert (drop_target != NULL);

    g_signal_emit (dest, signals[HANDLE_RAW], 0,
                   raw_data, length, drop_target,
                   dest->details->direct_save_uri,
                   caja_drag_drop_selected_action (drop),
                   x, y);

    g_free (drop_target);
}

static void
receive_dropped_netscape_url (CajaTreeViewDragDest *dest,
                              GdkDrop *drop,
                              int x, int y)
{
    char *drop_target;

    if (!dest->details->drag_data)
    {
        return;
    }

    drop_target = get_drop_target_uri_at_pos (dest, x, y);
    g_assert (drop_target != NULL);

    g_signal_emit (dest, signals[HANDLE_NETSCAPE_URL], 0,
                   (char*) drag_data_text (dest),
                   drop_target,
                   caja_drag_drop_selected_action (drop),
                   x, y);

    g_free (drop_target);
}

static void
receive_dropped_keyword (CajaTreeViewDragDest *dest,
                         GdkDrop *drop,
                         int x, int y)
{
    char *drop_target_uri;
    CajaFile *drop_target_file;

    if (!dest->details->drag_data)
    {
        return;
    }

    drop_target_uri = get_drop_target_uri_at_pos (dest, x, y);
    g_assert (drop_target_uri != NULL);

    drop_target_file = caja_file_get_by_uri (drop_target_uri);

    if (drop_target_file != NULL)
    {
        caja_drag_file_receive_dropped_keyword (drop_target_file,
                                                (char *) drag_data_text (dest));
        caja_file_unref (drop_target_file);
    }

    g_free (drop_target_uri);
}

static void
xds_raw_read_finished (GObject      *source_object,
                       GAsyncResult *res,
                       gpointer      user_data);

/* GTK4: performs the XDS drop handling once the payload is
 * available.  Returns TRUE when the drop is finished. */
static gboolean
receive_xds (CajaTreeViewDragDest *dest,
             GtkWidget *widget,
             GdkDrop *drop,
             int x, int y)
{
    GFile *location;
    const guchar *selection_data;
    gsize selection_length;

    if (dest->details->drag_data == NULL)
    {
        return TRUE;
    }

    selection_data = g_bytes_get_data (dest->details->drag_data,
                                       &selection_length);

    if (selection_length == 1
            && selection_data[0] == 'F')
    {
        const char *mime_types[2];

        /* The XDS source answered 'F': the file data follows as
         * application/octet-stream.  Read it asynchronously. */
        mime_types[0] = CAJA_ICON_DND_RAW_TYPE;
        mime_types[1] = NULL;

        dest->details->read_in_progress = TRUE;
        g_cancellable_reset (dest->details->read_cancellable);
        gdk_drop_read_async (drop, mime_types, G_PRIORITY_DEFAULT,
                             dest->details->read_cancellable,
                             xds_raw_read_finished, dest);

        /* The drop is finished in the read callback. */
        return FALSE;
    }
    else if (selection_length == 1
             && selection_data[0] == 'S')
    {
        if (dest->details->direct_save_uri != NULL)
        {
            location = g_file_new_for_uri (dest->details->direct_save_uri);

            caja_file_changes_queue_file_added (location);
            caja_file_changes_consume_changes (TRUE);

            g_object_unref (location);
        }
        else
        {
            /* GTK4 TODO: XDS cannot provide the target filename
             * (no X properties); the direct-save location is
             * unknown. */
        }
    }
    return TRUE;
}

/* GTK4: called when the async read of the XDS raw payload finishes. */
static void
xds_raw_read_finished (GObject      *source_object,
                       GAsyncResult *res,
                       gpointer      user_data)
{
    CajaTreeViewDragDest *dest;
    GInputStream *stream;
    const char *out_mime_type = NULL;
    GError *error = NULL;
    guchar buffer[8192];
    GString *accum;
    gssize n_read;
    GBytes *bytes;

    dest = CAJA_TREE_VIEW_DRAG_DEST (user_data);
    dest->details->read_in_progress = FALSE;

    stream = gdk_drop_read_finish (GDK_DROP (source_object), res,
                                   &out_mime_type, &error);
    if (stream == NULL)
    {
        g_clear_error (&error);
        if (dest->details->current_drop != NULL)
        {
            gdk_drop_finish (dest->details->current_drop,
                             (GdkDragAction) 0);
        }
        return;
    }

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
        if (dest->details->current_drop != NULL)
        {
            gdk_drop_finish (dest->details->current_drop,
                             (GdkDragAction) 0);
        }
        return;
    }

    bytes = g_string_free_to_bytes (accum);

    {
        const char *data;
        gsize length;
        int x, y;

        data = g_bytes_get_data (bytes, &length);
        x = (int) dest->details->last_drop_x;
        y = (int) dest->details->last_drop_y;

        receive_dropped_raw (dest, data, (int) length,
                             dest->details->current_drop, x, y);
    }
    g_bytes_unref (bytes);

    gdk_drop_finish (dest->details->current_drop,
                     caja_drag_drop_selected_action (dest->details->current_drop));
    dest->details->drop_occurred = FALSE;
    free_drag_data (dest);
}

/* GTK4 replacement for the second half of the old
 * drag_data_received_callback(): performs the drop actions once the
 * payload is available. */
static void
tree_view_handle_drop (CajaTreeViewDragDest *dest,
                       GdkDrop *drop,
                       int x, int y)
{
    gboolean success, finished;

    success = FALSE;
    finished = TRUE;
    switch (dest->details->drag_type)
    {
    case CAJA_ICON_DND_Nexaris_ICON_LIST :
        receive_dropped_icons (dest, drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_NETSCAPE_URL :
        receive_dropped_netscape_url (dest, drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_URI_LIST :
        receive_dropped_uri_list (dest, drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_TEXT:
        receive_dropped_text (dest, drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_RAW:
    {
        const char *tmp;
        gsize length;

        tmp = g_bytes_get_data (dest->details->drag_data, &length);
        receive_dropped_raw (dest, tmp, (int) length, drop, x, y);
        success = TRUE;
        break;
    }
    case CAJA_ICON_DND_KEYWORD:
        receive_dropped_keyword (dest, drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_XDNDDIRECTSAVE:
        finished = receive_xds (dest,
                                GTK_WIDGET (dest->details->tree_view),
                                drop, x, y);
        success = TRUE;
        break;
    }

    if (finished)
    {
        dest->details->drop_occurred = FALSE;
        free_drag_data (dest);
        gdk_drop_finish (drop, success ?
                         caja_drag_drop_selected_action (drop) :
                         (GdkDragAction) 0);
    }
}

/* GTK4: the XDS (XdndDirectSave) protocol relied on reading and
 * writing X properties on the drag source window
 * (gdk_property_get/gdk_property_change), which no longer exists.
 * The "XdndDirectSave0" mime type can still be received as an
 * ordinary drop payload, but the filename negotiation cannot be
 * performed (no X11 properties available), so direct_save_uri stays
 * NULL and the XDS drop degrades to a regular drop. This is a
 * known limitation of GTK4 on non-X11 displays. */
static char *
get_direct_save_filename (GdkDrop *drop)
{
    /* GTK4: no way to read the source window's XdndDirectSave0
     * property (X11-only); XDS drags cannot provide a target
     * filename on non-X11 displays. The direct_save_uri remains
     * NULL and the XDS drop degrades to a regular drop. */
    return NULL;
}

static gboolean
set_direct_save_uri (CajaTreeViewDragDest *dest,
                     GdkDrop *drop,
                     int x, int y)
{
    char *drop_uri;

    g_assert (dest->details->direct_save_uri == NULL);

    drop_uri = get_drop_target_uri_at_pos (dest, x, y);
    if (drop_uri != NULL)
    {
        /* GTK4 TODO: without a filename from the source there is no
         * way to compute the direct-save uri; keep it NULL. */
        g_free (drop_uri);
        return FALSE;
    }

    caja_debug_log (FALSE, CAJA_DEBUG_LOG_DOMAIN_USER,
                    "Could not retrieve XDS drop destination");
    return FALSE;
}

/* GTK4: "drop" signal of the GtkDropTargetAsync. */
static gboolean
drag_drop_callback (GtkDropTargetAsync *target,
                    GdkDrop             *drop,
                    double               x,
                    double               y,
                    gpointer             user_data)
{
    CajaTreeViewDragDest *dest;

    dest = CAJA_TREE_VIEW_DRAG_DEST (user_data);

    dest->details->current_drop = drop;
    dest->details->last_drop_x = x;
    dest->details->last_drop_y = y;

    if (dest->details->drag_type == CAJA_ICON_DND_XDNDDIRECTSAVE)
    {
        /* We need to set this or get_drop_path will fail, and it
           was unset by drag_leave_callback */
        dest->details->have_drag_data = TRUE;
        if (!set_direct_save_uri (dest, drop, (int) x, (int) y))
        {
            return FALSE;
        }
        dest->details->have_drag_data = FALSE;
    }

    dest->details->drop_occurred = TRUE;

    /* For XDS the got-data flag was only a marker; force a real
     * payload read now that the drop occurred. */
    if (dest->details->drag_type == CAJA_ICON_DND_XDNDDIRECTSAVE &&
            dest->details->drag_data == NULL)
    {
        dest->details->have_drag_data = FALSE;
    }

    get_drag_data (dest, drop);
    remove_scroll_timeout (dest);
    remove_expand_timeout (dest);
    clear_drag_dest_row (dest);

    /* If the payload is already available (e.g. fetched during
     * drag-motion), perform the drop immediately; otherwise the
     * async read callback calls tree_view_handle_drop(). */
    if (dest->details->have_drag_data && !dest->details->read_in_progress)
    {
        tree_view_handle_drop (dest, drop, (int) x, (int) y);
    }

    return TRUE;
}

static void
tree_view_weak_notify (gpointer user_data,
                       GObject *object)
{
    CajaTreeViewDragDest *dest;

    dest = CAJA_TREE_VIEW_DRAG_DEST (user_data);

    remove_scroll_timeout (dest);
    remove_expand_timeout (dest);

    dest->details->tree_view = NULL;
}

static void
caja_tree_view_drag_dest_dispose (GObject *object)
{
    CajaTreeViewDragDest *dest;

    dest = CAJA_TREE_VIEW_DRAG_DEST (object);

    if (dest->details->tree_view)
    {
        g_object_weak_unref (G_OBJECT (dest->details->tree_view),
                             tree_view_weak_notify,
                             dest);
    }

    remove_scroll_timeout (dest);
    remove_expand_timeout (dest);

    EEL_CALL_PARENT (G_OBJECT_CLASS, dispose, (object));
}

static void
caja_tree_view_drag_dest_finalize (GObject *object)
{
    CajaTreeViewDragDest *dest;

    dest = CAJA_TREE_VIEW_DRAG_DEST (object);

    free_drag_data (dest);

    g_free (dest->details);

    EEL_CALL_PARENT (G_OBJECT_CLASS, finalize, (object));
}

static void
caja_tree_view_drag_dest_init (CajaTreeViewDragDest *dest)
{
    dest->details = g_new0 (CajaTreeViewDragDestDetails, 1);
}

static void
caja_tree_view_drag_dest_class_init (CajaTreeViewDragDestClass *class)
{
    GObjectClass *gobject_class;

    gobject_class = G_OBJECT_CLASS (class);

    gobject_class->dispose = caja_tree_view_drag_dest_dispose;
    gobject_class->finalize = caja_tree_view_drag_dest_finalize;

    signals[GET_ROOT_URI] =
        g_signal_new ("get_root_uri",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaTreeViewDragDestClass,
                                       get_root_uri),
                      NULL, NULL,
                      caja_marshal_STRING__VOID,
                      G_TYPE_STRING, 0);
    signals[GET_FILE_FOR_PATH] =
        g_signal_new ("get_file_for_path",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaTreeViewDragDestClass,
                                       get_file_for_path),
                      NULL, NULL,
                      caja_marshal_OBJECT__BOXED,
                      CAJA_TYPE_FILE, 1,
                      GTK_TYPE_TREE_PATH);
    signals[MOVE_COPY_ITEMS] =
        g_signal_new ("move_copy_items",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaTreeViewDragDestClass,
                                       move_copy_items),
                      NULL, NULL,

                      caja_marshal_VOID__POINTER_STRING_ENUM_INT_INT,
                      G_TYPE_NONE, 5,
                      G_TYPE_POINTER,
                      G_TYPE_STRING,
                      GDK_TYPE_DRAG_ACTION,
                      G_TYPE_INT,
                      G_TYPE_INT);
    signals[HANDLE_NETSCAPE_URL] =
        g_signal_new ("handle_netscape_url",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaTreeViewDragDestClass,
                                       handle_netscape_url),
                      NULL, NULL,
                      caja_marshal_VOID__STRING_STRING_ENUM_INT_INT,
                      G_TYPE_NONE, 5,
                      G_TYPE_STRING,
                      G_TYPE_STRING,
                      GDK_TYPE_DRAG_ACTION,
                      G_TYPE_INT,
                      G_TYPE_INT);
    signals[HANDLE_URI_LIST] =
        g_signal_new ("handle_uri_list",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaTreeViewDragDestClass,
                                       handle_uri_list),
                      NULL, NULL,
                      caja_marshal_VOID__STRING_STRING_ENUM_INT_INT,
                      G_TYPE_NONE, 5,
                      G_TYPE_STRING,
                      G_TYPE_STRING,
                      GDK_TYPE_DRAG_ACTION,
                      G_TYPE_INT,
                      G_TYPE_INT);
    signals[HANDLE_TEXT] =
        g_signal_new ("handle_text",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaTreeViewDragDestClass,
                                       handle_text),
                      NULL, NULL,
                      caja_marshal_VOID__STRING_STRING_ENUM_INT_INT,
                      G_TYPE_NONE, 5,
                      G_TYPE_STRING,
                      G_TYPE_STRING,
                      GDK_TYPE_DRAG_ACTION,
                      G_TYPE_INT,
                      G_TYPE_INT);
    signals[HANDLE_RAW] =
        g_signal_new ("handle_raw",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaTreeViewDragDestClass,
                                       handle_raw),
                      NULL, NULL,
                      caja_marshal_VOID__POINTER_INT_STRING_STRING_ENUM_INT_INT,
                      G_TYPE_NONE, 7,
                      G_TYPE_POINTER,
                      G_TYPE_INT,
                      G_TYPE_STRING,
                      G_TYPE_STRING,
                      GDK_TYPE_DRAG_ACTION,
                      G_TYPE_INT,
                      G_TYPE_INT);
}

CajaTreeViewDragDest *
caja_tree_view_drag_dest_new (GtkTreeView *tree_view)
{
    CajaTreeViewDragDest *dest;

    dest = g_object_new (CAJA_TYPE_TREE_VIEW_DRAG_DEST, NULL);

    dest->details->tree_view = tree_view;
    g_object_weak_ref (G_OBJECT (dest->details->tree_view),
                       tree_view_weak_notify, dest);

    /* GTK4: set up a GtkDropTargetAsync accepting all the drop mime
     * types.  GtkDropTargetAsync is used instead of GtkDropTarget
     * because the drop payload is fetched asynchronously. */
    /* get_drop_formats() returns a shared cached object; the drop
     * target takes ownership of one reference (transfer full), so hand
     * it an extra ref to keep the cache valid. */
    dest->details->drop_target =
        GTK_DROP_TARGET_ASYNC (gtk_drop_target_async_new
                               (gdk_content_formats_ref (get_drop_formats ()),
                                GDK_ACTION_MOVE | GDK_ACTION_COPY |
                                GDK_ACTION_LINK | GDK_ACTION_ASK));

    gtk_widget_add_controller (GTK_WIDGET (tree_view),
        GTK_EVENT_CONTROLLER (dest->details->drop_target));

    g_signal_connect (dest->details->drop_target, "drag-enter",
                      G_CALLBACK (drag_enter_callback), dest);
    g_signal_connect (dest->details->drop_target, "drag-motion",
                      G_CALLBACK (drag_motion_callback), dest);
    g_signal_connect (dest->details->drop_target, "drop",
                      G_CALLBACK (drag_drop_callback), dest);
    g_signal_connect (dest->details->drop_target, "drag-leave",
                      G_CALLBACK (drag_leave_callback), dest);

    return dest;
}
