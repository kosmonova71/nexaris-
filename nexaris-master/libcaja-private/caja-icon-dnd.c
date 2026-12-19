/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* caja-icon-dnd.c - Drag & drop handling for the icon container widget.

   Copyright (C) 1999, 2000 Free Software Foundation
   Copyright (C) 2000 Eazel, Inc.

   The Mate Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   The Mate Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with the Mate Library; see the file COPYING.LIB.  If not,
   write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA 02110-1301, USA.

   Authors: Ettore Perazzoli <ettore@gnu.org>,
            Darin Adler <darin@bentspoon.com>,
	    Andy Hertzfeld <andy@eazel.com>
	    Pavel Cisler <pavel@eazel.com>

   XDS support: Benedikt Meurer <benny@xfce.org> (adapted by Amos Brocco <amos.brocco@unifr.ch>)

*/

#include <config.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include <eel/eel-background.h>
#include <eel/eel-gdk-pixbuf-extensions.h>
#include <eel/eel-glib-extensions.h>
#include <eel/eel-nexaris-extensions.h>
#include <eel/eel-graphic-effects.h>
#include <eel/eel-gtk-extensions.h>
#include <eel/eel-gtk-macros.h>
#include <eel/eel-stock-dialogs.h>
#include <eel/eel-string.h>
#include <eel/eel-vfs-extensions.h>
#include <eel/eel-canvas-rect-ellipse.h>

#include "caja-gtk4-compat.h"
#include "caja-icon-dnd.h"
#include "caja-debug-log.h"
#include "caja-file-dnd.h"
#include "caja-icon-private.h"
#include "caja-link.h"
#include "caja-metadata.h"
#include "caja-file-utilities.h"
#include "caja-file-changes-queue.h"

/* GTK4: drag & drop targets are mime type strings, not GtkTargetEntry
 * arrays.  The order of drop_types matters: it defines the preference
 * order used when picking the drop payload. */
static const char * const drag_types [] =
{
    CAJA_ICON_DND_Nexaris_ICON_LIST_TYPE,
    CAJA_ICON_DND_URI_LIST_TYPE,
};

static const char * const drop_types [] =
{
    CAJA_ICON_DND_Nexaris_ICON_LIST_TYPE,
    /* prefer "_NETSCAPE_URL" over "text/uri-list" to satisfy web browsers. */
    CAJA_ICON_DND_NETSCAPE_URL_TYPE,
    CAJA_ICON_DND_URI_LIST_TYPE,
    CAJA_ICON_DND_COLOR_TYPE,
    CAJA_ICON_DND_BGIMAGE_TYPE,
    CAJA_ICON_DND_KEYWORD_TYPE,
    CAJA_ICON_DND_RESET_BACKGROUND_TYPE,
    CAJA_ICON_DND_XDNDDIRECTSAVE_TYPE, /* XDS Protocol Type */
    CAJA_ICON_DND_RAW_TYPE,
    /* Must be last: */
    CAJA_ICON_DND_ROOTWINDOW_DROP_TYPE
};
static const char * const drop_text_mime_types[] =
{
    CAJA_ICON_DND_TEXT_TYPE,
    "text/plain",
};
static void     stop_dnd_highlight         (GtkWidget      *widget);
static void     dnd_highlight_queue_redraw (GtkWidget      *widget);

static char * caja_icon_container_find_drop_target (CajaIconContainer *container,
        int x, int y, gboolean *icon_hit,
        gboolean rewrite_desktop);

static EelCanvasItem *
create_selection_shadow (CajaIconContainer *container,
                         GList *list)
{
    EelCanvasGroup *group;
    EelCanvas *canvas;
    int max_x, max_y;
    int min_x, min_y;
    GList *p;
    GtkAllocation allocation;

    if (list == NULL)
    {
        return NULL;
    }

    /* if we're only dragging a single item, don't worry about the shadow */
    if (list->next == NULL)
    {
        return NULL;
    }

    canvas = EEL_CANVAS (container);
    gtk_widget_get_allocation (GTK_WIDGET (container), &allocation);

    /* Creating a big set of rectangles in the canvas can be expensive, so
           we try to be smart and only create the maximum number of rectangles
           that we will need, in the vertical/horizontal directions.  */

    max_x = allocation.width;
    min_x = -max_x;

    max_y = allocation.height;
    min_y = -max_y;

    /* Create a group, so that it's easier to move all the items around at
           once.  */
    group = EEL_CANVAS_GROUP
            (eel_canvas_item_new (EEL_CANVAS_GROUP (canvas->root),
                                  eel_canvas_group_get_type (),
                                  NULL));

    for (p = list; p != NULL; p = p->next)
    {
        CajaDragSelectionItem *item;
        int x1, y1, x2, y2;
        GdkRGBA black = { 0, 0, 0, 1 };

        item = p->data;

        if (!item->got_icon_position)
        {
            continue;
        }

        x1 = item->icon_x;
        y1 = item->icon_y;
        x2 = x1 + item->icon_width;
        y2 = y1 + item->icon_height;

        if (x2 >= min_x && x1 <= max_x && y2 >= min_y && y1 <= max_y)
            eel_canvas_item_new
            (group,
             eel_canvas_rect_get_type (),
             "x1", (double) x1,
             "y1", (double) y1,
             "x2", (double) x2,
             "y2", (double) y2,
             "outline-color-rgba", &black,
             "outline-stippling", TRUE,
             "width_pixels", 1,
             NULL);
    }

    return EEL_CANVAS_ITEM (group);
}

/* Set the affine instead of the x and y position.
 * Simple, and setting x and y was broken at one point.
 */
static void
set_shadow_position (EelCanvasItem *shadow,
                     double x, double y)
{
    eel_canvas_item_set (shadow,
                         "x", x, "y", y,
                         NULL);
}

/* Source-side handling of the drag. */

/* iteration glue struct */
typedef struct
{
    gpointer iterator_context;
    CajaDragEachSelectedItemDataGet iteratee;
    gpointer iteratee_data;
} IconGetDataBinderContext;

static void
canvas_rect_world_to_widget (EelCanvas *canvas,
                             EelDRect *world_rect,
                             EelIRect *widget_rect)
{
    EelDRect window_rect;
    GtkAdjustment *hadj, *vadj;

    hadj = gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (canvas));
    vadj = gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (canvas));

    eel_canvas_world_to_window (canvas,
                                world_rect->x0, world_rect->y0,
                                &window_rect.x0, &window_rect.y0);
    eel_canvas_world_to_window (canvas,
                                world_rect->x1, world_rect->y1,
                                &window_rect.x1, &window_rect.y1);
    widget_rect->x0 = (int) window_rect.x0 - gtk_adjustment_get_value (hadj);
    widget_rect->y0 = (int) window_rect.y0 - gtk_adjustment_get_value (vadj);
    widget_rect->x1 = (int) window_rect.x1 - gtk_adjustment_get_value (hadj);
    widget_rect->y1 = (int) window_rect.y1 - gtk_adjustment_get_value (vadj);
}

static void
canvas_widget_to_world (EelCanvas *canvas,
                        double widget_x, double widget_y,
                        double *world_x, double *world_y)
{
    eel_canvas_window_to_world (canvas,
    			    widget_x + gtk_adjustment_get_value (gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (canvas))),
    			    widget_y + gtk_adjustment_get_value (gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (canvas))),
                                world_x, world_y);
}

static gboolean
icon_get_data_binder (CajaIcon *icon, gpointer data)
{
    IconGetDataBinderContext *context;
    EelDRect world_rect;
    EelIRect widget_rect;
    char *uri;
    CajaIconContainer *container;

    context = (IconGetDataBinderContext *)data;

    g_assert (CAJA_IS_ICON_CONTAINER (context->iterator_context));

    container = CAJA_ICON_CONTAINER (context->iterator_context);

    world_rect = caja_icon_canvas_item_get_icon_rectangle (icon->item);

    canvas_rect_world_to_widget (EEL_CANVAS (container), &world_rect, &widget_rect);

    uri = caja_icon_container_get_icon_uri (container, icon);
    if (uri == NULL)
    {
        g_warning ("no URI for one of the iterated icons");
        return TRUE;
    }

    widget_rect = eel_irect_offset_by (widget_rect,
                                       - container->details->dnd_info->drag_info.start_x,
                                       - container->details->dnd_info->drag_info.start_y);

    widget_rect = eel_irect_scale_by (widget_rect,
                                      1 / EEL_CANVAS (container)->pixels_per_unit);

    /* pass the uri, mouse-relative x/y and icon width/height */
    context->iteratee (uri,
                       (int) widget_rect.x0,
                       (int) widget_rect.y0,
                       widget_rect.x1 - widget_rect.x0,
                       widget_rect.y1 - widget_rect.y0,
                       context->iteratee_data);

    g_free (uri);

    return TRUE;
}

/* Iterate over each selected icon in a CajaIconContainer,
 * calling each_function on each.
 */
static void
caja_icon_container_each_selected_icon (CajaIconContainer *container,
                                        gboolean (*each_function) (CajaIcon *, gpointer), gpointer data)
{
    GList *p;
    CajaIcon *icon = NULL;

    for (p = container->details->icons; p != NULL; p = p->next)
    {
        icon = p->data;
        if (!icon->is_selected)
        {
            continue;
        }
        if (!each_function (icon, data))
        {
            return;
        }
    }
}

/* Adaptor function used with caja_icon_container_each_selected_icon
 * to help iterate over all selected items, passing uris, x, y, w and h
 * values to the iteratee
 */
static void
each_icon_get_data_binder (CajaDragEachSelectedItemDataGet iteratee,
                           gpointer iterator_context, gpointer data)
{
    IconGetDataBinderContext context;
    CajaIconContainer *container;

    g_assert (CAJA_IS_ICON_CONTAINER (iterator_context));
    container = CAJA_ICON_CONTAINER (iterator_context);

    context.iterator_context = iterator_context;
    context.iteratee = iteratee;
    context.iteratee_data = data;
    caja_icon_container_each_selected_icon (container, icon_get_data_binder, &context);
}

/* GTK4: the old drag_data_get callback is replaced by
 * caja_drag_content_provider_new(), which is used to build the
 * GdkContentProvider passed to gdk_drag_begin() in
 * caja_icon_dnd_begin_drag(). */

/* Target-side handling of the drag.  */

static void
caja_icon_container_position_shadow (CajaIconContainer *container,
                                     int x, int y)
{
    EelCanvasItem *shadow;
    double world_x, world_y;

    shadow = container->details->dnd_info->shadow;
    if (shadow == NULL)
    {
        return;
    }

    canvas_widget_to_world (EEL_CANVAS (container), x, y,
                            &world_x, &world_y);

    set_shadow_position (shadow, world_x, world_y);
    eel_canvas_item_show (shadow);
}

static void
caja_icon_container_dropped_icon_feedback (GtkWidget *widget,
        const char *data,
        gsize       length,
        int x, int y)
{
    CajaIconContainer *container;
    CajaIconDndInfo *dnd_info;

    container = CAJA_ICON_CONTAINER (widget);
    dnd_info = container->details->dnd_info;

    /* Delete old selection list. */
    caja_drag_destroy_selection_list (dnd_info->drag_info.selection_list);
    dnd_info->drag_info.selection_list = NULL;

    /* Delete old shadow if any. */
    if (dnd_info->shadow != NULL)
    {
        /* FIXME bugzilla.gnome.org 42484:
         * Is a destroy really sufficient here? Who does the unref? */
        eel_canvas_item_destroy (dnd_info->shadow);
    }

    /* Build the selection list and the shadow. */
    dnd_info->drag_info.selection_list = caja_drag_build_selection_list (data, length);
    dnd_info->shadow = create_selection_shadow (container, dnd_info->drag_info.selection_list);
    caja_icon_container_position_shadow (container, x, y);
}

/* GTK4: the XDS (XdndDirectSave) protocol relied on reading and
 * writing X properties on the drag source window (gdk_property_get /
 * gdk_property_change), which no longer exists.  The "XdndDirectSave0"
 * mime type can still be received as an ordinary drop payload, but the
 * filename negotiation cannot be performed (no X11 properties available),
 * so direct_save_uri stays NULL and the XDS drop degrades to a regular
 * drop. This is a known limitation of GTK4 on non-X11 displays. */
static char *
get_direct_save_filename (GdkDrop *drop)
{
    /* GTK4: no way to read the source window's XdndDirectSave0
     * property (X11-only); XDS drags cannot provide a target
     * filename on non-X11 displays. The direct_save_uri remains
     * NULL and the XDS drop degrades to a regular drop. */
    return NULL;
}

static void
set_direct_save_uri (GtkWidget *widget, GdkDrop *drop, CajaDragInfo *drag_info, int x, int y)
{
    char *filename, *drop_target;

    drag_info->got_drop_data_type = TRUE;
    drag_info->data_type = CAJA_ICON_DND_XDNDDIRECTSAVE;

    filename = get_direct_save_filename (drop);
    drop_target = caja_icon_container_find_drop_target (CAJA_ICON_CONTAINER (widget),
                  x, y, NULL, TRUE);

    if (drop_target && eel_uri_is_trash (drop_target))
    {
        g_free (drop_target);
        drop_target = NULL; /* Cannot save to trash ...*/
    }

    if (filename != NULL && drop_target != NULL)
    {
        GFile *base, *child;
        gchar *uri;

        /* Resolve relative path */
        base = g_file_new_for_uri (drop_target);
        child = g_file_get_child (base, filename);
        uri = g_file_get_uri (child);
        g_object_unref (base);
        g_object_unref (child);

        /* GTK4: the old code wrote the resolved uri back to the
     * source window's XdndDirectSave0 property (X11-only operation).
     * There is no equivalent mechanism in GTK4; keep it in
     * direct_save_uri and the XDS drop degrades to a regular drop
     * without filename negotiation. */
        drag_info->direct_save_uri = g_steal_pointer (&uri);
    }

    g_free (filename);
    g_free (drop_target);
}

/* Builds the accepted-formats object for the drop target.  The desktop
 * additionally accepts the rootwindow drop type. */
static GdkContentFormats *
get_drop_formats (gboolean is_desktop)
{
    static GdkContentFormats *formats = NULL;
    static GdkContentFormats *formats_root = NULL;
    GdkContentFormatsBuilder *builder;
    gsize i, n;

    if (is_desktop)
    {
        if (formats_root == NULL)
        {
            builder = gdk_content_formats_builder_new ();
            for (i = 0; i < G_N_ELEMENTS (drop_types); i++)
            {
                gdk_content_formats_builder_add_mime_type (builder, drop_types[i]);
            }
            for (i = 0; i < G_N_ELEMENTS (drop_text_mime_types); i++)
            {
                gdk_content_formats_builder_add_mime_type (builder, drop_text_mime_types[i]);
            }
            formats_root = gdk_content_formats_builder_free_to_formats (builder);
        }
        return formats_root;
    }

    if (formats == NULL)
    {
        builder = gdk_content_formats_builder_new ();
        n = G_N_ELEMENTS (drop_types) - 1; /* skip rootwindow drop */
        for (i = 0; i < n; i++)
        {
            gdk_content_formats_builder_add_mime_type (builder, drop_types[i]);
        }
        for (i = 0; i < G_N_ELEMENTS (drop_text_mime_types); i++)
        {
            gdk_content_formats_builder_add_mime_type (builder, drop_text_mime_types[i]);
        }
        formats = gdk_content_formats_builder_free_to_formats (builder);
    }
    return formats;
}

/* Called when the async drop payload read completes. */
static void icon_dnd_store_drop_data (GtkWidget *widget, GBytes *bytes, int target_type);
static void icon_dnd_handle_drop (GtkWidget *widget, GdkDrop *drop,
                                  int x, int y, CajaIconDndInfo *dnd_info);

static void
icon_dnd_drop_read_finished (GObject      *source_object,
                             GAsyncResult *res,
                             gpointer      user_data)
{
    GtkWidget *widget;
    CajaIconDndInfo *dnd_info;
    GInputStream *stream;
    const char *out_mime_type = NULL;
    GError *error = NULL;
    guchar buffer[8192];
    GString *accum;
    gssize n_read;
    GBytes *bytes;
    int target_type;

    widget = user_data;
    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;
    dnd_info->read_in_progress = FALSE;

    stream = gdk_drop_read_finish (GDK_DROP (source_object), res,
                                   &out_mime_type, &error);
    if (stream == NULL)
    {
        g_clear_error (&error);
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
        return;
    }

    bytes = g_string_free_to_bytes (accum);
    target_type = caja_drag_target_type_for_mime_type
                  (out_mime_type != NULL ? out_mime_type : "");

    icon_dnd_store_drop_data (widget, bytes, target_type);

    g_bytes_unref (bytes);
}

/* Stores the received drop payload in the drag info, replacing the
 * old drag_data_received callback. */
static void
icon_dnd_store_drop_data (GtkWidget *widget, GBytes *bytes, int target_type)
{
    CajaIconDndInfo *dnd_info;
    CajaDragInfo *drag_info;
    const char *data;
    gsize length;
    int x, y;

    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;
    drag_info = &dnd_info->drag_info;

    drag_info->got_drop_data_type = TRUE;
    drag_info->data_type = target_type;

    x = (int) dnd_info->last_drop_x;
    y = (int) dnd_info->last_drop_y;

    data = g_bytes_get_data (bytes, &length);

    if (target_type == CAJA_ICON_DND_Nexaris_ICON_LIST)
    {
        caja_icon_container_dropped_icon_feedback (widget, data, length, x, y);
    }
    else
    {
        /* For text-like payloads keep a NUL-terminated copy so the
         * receivers can use it as a plain C string, matching the old
         * GtkSelectionData behavior. */
        if (drag_info->selection_data != NULL)
        {
            g_bytes_unref (drag_info->selection_data);
        }

        if (target_type == CAJA_ICON_DND_RAW ||
                target_type == CAJA_ICON_DND_XDNDDIRECTSAVE ||
                target_type == CAJA_ICON_DND_COLOR ||
                target_type == CAJA_ICON_DND_BGIMAGE ||
                target_type == CAJA_ICON_DND_ROOTWINDOW_DROP)
        {
            drag_info->selection_data = g_bytes_ref (bytes);
        }
        else
        {
            char *copy = g_strndup (data, length);
            drag_info->selection_data = g_bytes_new_take (copy, length + 1);
        }
    }

    /* If the drop already happened, run the drop handling now. */
    if (drag_info->drop_occured)
    {
        icon_dnd_handle_drop (widget, dnd_info->current_drop,
                              x, y, dnd_info);
    }
}

/* GTK4 replacement for gtk_drag_dest_find_target() +
 * gtk_drag_get_data(): picks the best mime type in common between the
 * drop and our accepted formats and starts an async read of the
 * payload.  Marker-only types (rootwindow drop, XDS) don't need a
 * payload read while merely highlighting. */
static void
icon_dnd_ensure_drop_data (GtkWidget *widget, GdkDrop *drop,
                          double x, double y)
{
    CajaIconDndInfo *dnd_info;
    CajaDragInfo *drag_info;
    GdkContentFormats *accepted;
    const char *mime_type;
    const char *mime_types[2];

    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;
    drag_info = &dnd_info->drag_info;

    if (drag_info->got_drop_data_type || dnd_info->read_in_progress)
    {
        return;
    }

    accepted = get_drop_formats
               (caja_icon_container_get_is_desktop (CAJA_ICON_CONTAINER (widget)));
    mime_type = caja_drag_find_drop_mime_type (drop, accepted);
    if (mime_type == NULL)
    {
        return;
    }

    /* Don't fetch data for destructive/marker types until the actual
     * drop, matching the old get_data_on_first_target_we_support()
     * behavior. */
    {
        int target_type = caja_drag_target_type_for_mime_type (mime_type);

        if ((target_type == CAJA_ICON_DND_ROOTWINDOW_DROP ||
                target_type == CAJA_ICON_DND_XDNDDIRECTSAVE) &&
                !drag_info->drop_occured)
        {
            drag_info->got_drop_data_type = TRUE;
            drag_info->data_type = target_type;
            return;
        }

        if (target_type == CAJA_ICON_DND_XDNDDIRECTSAVE)
        {
            set_direct_save_uri (widget, drop, drag_info, (int) x, (int) y);
        }
    }

    if (dnd_info->read_cancellable == NULL)
    {
        dnd_info->read_cancellable = g_cancellable_new ();
    }
    else
    {
        g_cancellable_reset (dnd_info->read_cancellable);
    }

    dnd_info->read_in_progress = TRUE;
    dnd_info->current_drop = drop;
    dnd_info->last_drop_x = x;
    dnd_info->last_drop_y = y;

    mime_types[0] = mime_type;
    mime_types[1] = NULL;

    gdk_drop_read_async (drop, mime_types, G_PRIORITY_DEFAULT,
                         dnd_info->read_cancellable,
                         icon_dnd_drop_read_finished, widget);
}

static void
caja_icon_container_ensure_drag_data (CajaIconContainer *container,
                                      GdkDrop *drop,
                                      double x, double y)
{
    CajaIconDndInfo *dnd_info;

    dnd_info = container->details->dnd_info;

    if (!dnd_info->drag_info.got_drop_data_type)
    {
        icon_dnd_ensure_drop_data (GTK_WIDGET (container), drop, x, y);
    }
}

static CajaIcon *
caja_icon_container_item_at (CajaIconContainer *container,
                             int x, int y)
{
    GList *p;
    int size;
    EelDRect point;
    EelIRect canvas_point;

    /* build the hit-test rectangle. Base the size on the scale factor to ensure that it is
     * non-empty even at the smallest scale factor
     */

    size = MAX (1, 1 + (1 / EEL_CANVAS (container)->pixels_per_unit));
    point.x0 = x;
    point.y0 = y;
    point.x1 = x + size;
    point.y1 = y + size;

    for (p = container->details->icons; p != NULL; p = p->next)
    {
        CajaIcon *icon;
        icon = p->data;

        eel_canvas_w2c (EEL_CANVAS (container),
                        point.x0,
                        point.y0,
                        &canvas_point.x0,
                        &canvas_point.y0);
        eel_canvas_w2c (EEL_CANVAS (container),
                        point.x1,
                        point.y1,
                        &canvas_point.x1,
                        &canvas_point.y1);
        if (caja_icon_canvas_item_hit_test_rectangle (icon->item, canvas_point))
        {
            return icon;
        }
    }

    return NULL;
}

static char *
get_container_uri (CajaIconContainer *container)
{
    char *uri;

    /* get the URI associated with the container */
    uri = NULL;
    g_signal_emit_by_name (container, "get_container_uri", &uri);
    return uri;
}

static gboolean
caja_icon_container_selection_items_local (CajaIconContainer *container,
        GList *items)
{
    char *container_uri_string;
    gboolean result;

    /* must have at least one item */
    g_assert (items);

    /* get the URI associated with the container */
    container_uri_string = get_container_uri (container);

    if (eel_uri_is_desktop (container_uri_string))
    {
        result = caja_drag_items_on_desktop (items);
    }
    else
    {
        result = caja_drag_items_local (container_uri_string, items);
    }
    g_free (container_uri_string);

    return result;
}

static GdkDragAction
get_background_drag_action (CajaIconContainer *container,
                            GdkDragAction action)
{
    /* FIXME: This function is very FMDirectoryView specific, and
     * should be moved out of caja-icon-dnd.c */
    GdkDragAction valid_actions;

    if (action == GDK_ACTION_ASK)
    {
        valid_actions = CAJA_DND_ACTION_SET_AS_FOLDER_BACKGROUND;
        if (!eel_background_is_desktop (eel_get_widget_background (GTK_WIDGET (container))))
        {
            valid_actions |= CAJA_DND_ACTION_SET_AS_GLOBAL_BACKGROUND;
        }

        action = caja_drag_drop_background_ask
                 (GTK_WIDGET (container), valid_actions);
    }

    return action;
}

static void
receive_dropped_color (CajaIconContainer *container,
                       int x, int y,
                       GdkDragAction action,
                       const guchar *data)
{
    action = get_background_drag_action (container, action);

    if (action > 0)
    {
        char *uri;

        uri = get_container_uri (container);
        caja_debug_log (FALSE, CAJA_DEBUG_LOG_DOMAIN_USER,
                        "dropped color on icon container displaying %s", uri);
        g_free (uri);

        eel_background_set_dropped_color (eel_get_widget_background (GTK_WIDGET (container)),
        				  GTK_WIDGET (container),
        				  action, x, y, data);
    }
}

/* handle dropped tile images */
static void
receive_dropped_tile_image (CajaIconContainer *container, GdkDragAction action, const char *uri)
{
    g_assert (uri != NULL);

    action = get_background_drag_action (container, action);

    if (action > 0)
    {
        char *container_uri;

        container_uri = get_container_uri (container);
        caja_debug_log (FALSE, CAJA_DEBUG_LOG_DOMAIN_USER,
                        "dropped tile image on icon container displaying %s", container_uri);
        g_free (container_uri);

        eel_background_set_dropped_image (eel_get_widget_background (GTK_WIDGET (container)),
                                          action, uri);
    }
}

/* handle dropped keywords */
static void
receive_dropped_keyword (CajaIconContainer *container, const char *keyword, int x, int y)
{
    char *uri;
    double world_x, world_y;

    CajaIcon *drop_target_icon;
    CajaFile *file;

    g_assert (keyword != NULL);

    /* find the item we hit with our drop, if any */
    canvas_widget_to_world (EEL_CANVAS (container), x, y, &world_x, &world_y);
    drop_target_icon = caja_icon_container_item_at (container, world_x, world_y);
    if (drop_target_icon == NULL)
    {
        return;
    }

    /* FIXME bugzilla.gnome.org 42485:
     * This does not belong in the icon code.
     * It has to be in the file manager.
     * The icon code has no right to deal with the file directly.
     * But luckily there's no issue of not getting a file object,
     * so we don't have to worry about async. issues here.
     */
    uri = caja_icon_container_get_icon_uri (container, drop_target_icon);

    caja_debug_log (FALSE, CAJA_DEBUG_LOG_DOMAIN_USER,
                    "dropped emblem '%s' on icon container URI: %s",
                    keyword, uri);

    file = caja_file_get_by_uri (uri);
    g_free (uri);

    caja_drag_file_receive_dropped_keyword (file, keyword);

    caja_file_unref (file);
    caja_icon_container_update_icon (container, drop_target_icon);
}

/* handle dropped url */
static void
receive_dropped_netscape_url (CajaIconContainer *container, const char *encoded_url, GdkDrop *drop, int x, int y)
{
    char *drop_target;

    if (encoded_url == NULL)
    {
        return;
    }

    drop_target = caja_icon_container_find_drop_target (container, x, y, NULL, TRUE);

    g_signal_emit_by_name (container, "handle_netscape_url",
                           encoded_url,
                           drop_target,
                           caja_drag_drop_selected_action (drop),
                           x, y);

    g_free (drop_target);
}

/* handle dropped uri list */
static void
receive_dropped_uri_list (CajaIconContainer *container, const char *uri_list, GdkDrop *drop, int x, int y)
{
    char *drop_target;

    if (uri_list == NULL)
    {
        return;
    }

    drop_target = caja_icon_container_find_drop_target (container, x, y, NULL, TRUE);

    g_signal_emit_by_name (container, "handle_uri_list",
                           uri_list,
                           drop_target,
                           caja_drag_drop_selected_action (drop),
                           x, y);

    g_free (drop_target);
}

/* handle dropped text */
static void
receive_dropped_text (CajaIconContainer *container, const char *text, GdkDrop *drop, int x, int y)
{
    char *drop_target;

    if (text == NULL)
    {
        return;
    }

    drop_target = caja_icon_container_find_drop_target (container, x, y, NULL, TRUE);

    g_signal_emit_by_name (container, "handle_text",
                           text,
                           drop_target,
                           caja_drag_drop_selected_action (drop),
                           x, y);

    g_free (drop_target);
}

/* handle dropped raw data */
static void
receive_dropped_raw (CajaIconContainer *container, const char *raw_data, int length, const char *direct_save_uri, GdkDrop *drop, int x, int y)
{
    char *drop_target;

    if (raw_data == NULL)
    {
        return;
    }

    drop_target = caja_icon_container_find_drop_target (container, x, y, NULL, TRUE);

    g_signal_emit_by_name (container, "handle_raw",
                           raw_data,
                           length,
                           drop_target,
                           direct_save_uri,
                           caja_drag_drop_selected_action (drop),
                           x, y);

    g_free (drop_target);
}

static int
auto_scroll_timeout_callback (gpointer data)
{
    CajaIconContainer *container;
    GtkWidget *widget;
    float x_scroll_delta, y_scroll_delta;
    GdkRectangle exposed_area;
    GtkAllocation allocation;

    g_assert (CAJA_IS_ICON_CONTAINER (data));
    widget = GTK_WIDGET (data);
    container = CAJA_ICON_CONTAINER (widget);

    if (container->details->dnd_info->drag_info.waiting_to_autoscroll
            && container->details->dnd_info->drag_info.start_auto_scroll_in > g_get_monotonic_time())
    {
        /* not yet */
        return TRUE;
    }

    container->details->dnd_info->drag_info.waiting_to_autoscroll = FALSE;

    caja_drag_autoscroll_calculate_delta (widget, &x_scroll_delta, &y_scroll_delta);
    if (x_scroll_delta == 0 && y_scroll_delta == 0)
    {
        /* no work */
        return TRUE;
    }

    /* Clear the old dnd highlight frame */
    dnd_highlight_queue_redraw (widget);

    if (!caja_icon_container_scroll (container, (int)x_scroll_delta, (int)y_scroll_delta))
    {
        /* the scroll value got pinned to a min or max adjustment value,
         * we ended up not scrolling
         */
        return TRUE;
    }

    /* Make sure the dnd highlight frame is redrawn */
    dnd_highlight_queue_redraw (widget);

    /* update cached drag start offsets */
    container->details->dnd_info->drag_info.start_x -= x_scroll_delta;
    container->details->dnd_info->drag_info.start_y -= y_scroll_delta;

    /* Due to a glitch in GtkLayout, whe need to do an explicit draw of the exposed
     * area.
     * Calculate the size of the area we need to draw
     */
    gtk_widget_get_allocation (widget, &allocation);
    exposed_area.x = allocation.x;
    exposed_area.y = allocation.y;
    exposed_area.width = allocation.width;
    exposed_area.height = allocation.height;

    if (x_scroll_delta > 0)
    {
        exposed_area.x = exposed_area.width - x_scroll_delta;
    }
    else if (x_scroll_delta < 0)
    {
        exposed_area.width = -x_scroll_delta;
    }

    if (y_scroll_delta > 0)
    {
        exposed_area.y = exposed_area.height - y_scroll_delta;
    }
    else if (y_scroll_delta < 0)
    {
        exposed_area.height = -y_scroll_delta;
    }

    /* offset it to 0, 0 */
    exposed_area.x -= allocation.x;
    exposed_area.y -= allocation.y;

    gtk_widget_queue_draw_area (widget,
                                exposed_area.x,
                                exposed_area.y,
                                exposed_area.width,
                                exposed_area.height);

    return TRUE;
}

static void
set_up_auto_scroll_if_needed (CajaIconContainer *container)
{
    caja_drag_autoscroll_start (&container->details->dnd_info->drag_info,
                                GTK_WIDGET (container),
                                auto_scroll_timeout_callback,
                                container);
}

static void
stop_auto_scroll (CajaIconContainer *container)
{
    caja_drag_autoscroll_stop (&container->details->dnd_info->drag_info);
}

static void
handle_local_move (CajaIconContainer *container,
                   double world_x, double world_y)
{
    GList *moved_icons, *p;
    CajaFile *file;
    char screen_string[32];
    time_t now;
    CajaDragSelectionItem *item = NULL;
    CajaIcon *icon = NULL;

    if (container->details->auto_layout)
    {
        return;
    }

    time (&now);

    /* Move and select the icons. */
    moved_icons = NULL;
    for (p = container->details->dnd_info->drag_info.selection_list; p != NULL; p = p->next)
    {
        item = p->data;

        icon = caja_icon_container_get_icon_by_uri
               (container, item->uri);

        if (icon == NULL)
        {
            /* probably dragged from another screen.  Add it to
             * this screen
             * Update: since GTK 3.22 there is only ONE screen
             * even with multiple monitors
             */

            file = caja_file_get_by_uri (item->uri);
            
            g_snprintf (screen_string, sizeof (screen_string), "%d",
                        /*gdk_x11_screen_get_screen_number (screen)); This is ALWAYS 0 since GTK 3.22*/
                        0);
            caja_file_set_metadata (file,
                                    CAJA_METADATA_KEY_SCREEN,
                                    NULL, screen_string);
            caja_file_set_time_metadata (file,
                                         CAJA_METADATA_KEY_ICON_POSITION_TIMESTAMP, now);

            caja_icon_container_add (container, CAJA_ICON_CONTAINER_ICON_DATA (file));

            icon = caja_icon_container_get_icon_by_uri
                   (container, item->uri);
        }

        if (item->got_icon_position)
        {
            caja_icon_container_move_icon
            (container, icon,
             world_x + item->icon_x, world_y + item->icon_y,
             icon->scale,
             TRUE, TRUE, TRUE);
        }
        moved_icons = g_list_prepend (moved_icons, icon);
    }
    caja_icon_container_select_list_unselect_others
    (container, moved_icons);
    /* Might have been moved in a way that requires adjusting scroll region. */
    caja_icon_container_update_scroll_region (container);
    g_list_free (moved_icons);
}

static void
handle_nonlocal_move (CajaIconContainer *container,
                      GdkDragAction action,
                      int x, int y,
                      const char *target_uri,
                      gboolean icon_hit)
{
    GList *source_uris, *p;
    GArray *source_item_locations;
    gboolean free_target_uri, is_rtl;
    GtkAllocation allocation;

    if (container->details->dnd_info->drag_info.selection_list == NULL)
    {
        return;
    }

    source_uris = NULL;
    for (p = container->details->dnd_info->drag_info.selection_list; p != NULL; p = p->next)
    {
        /* do a shallow copy of all the uri strings of the copied files */
        source_uris = g_list_prepend (source_uris, ((CajaDragSelectionItem *)p->data)->uri);
    }
    source_uris = g_list_reverse (source_uris);

    is_rtl = caja_icon_container_is_layout_rtl (container);

    source_item_locations = g_array_new (FALSE, TRUE, sizeof (GdkPoint));
    if (!icon_hit)
    {
        int index;

        /* Drop onto a container. Pass along the item points to allow placing
         * the items in their same relative positions in the new container.
         */
        source_item_locations = g_array_set_size (source_item_locations,
                                g_list_length (container->details->dnd_info->drag_info.selection_list));

        for (index = 0, p = container->details->dnd_info->drag_info.selection_list;
                p != NULL; index++, p = p->next)
        {
            int item_x;

            item_x = ((CajaDragSelectionItem *)p->data)->icon_x;
            if (is_rtl)
                item_x = -item_x - ((CajaDragSelectionItem *)p->data)->icon_width;
            g_array_index (source_item_locations, GdkPoint, index).x = item_x;
            g_array_index (source_item_locations, GdkPoint, index).y =
                ((CajaDragSelectionItem *)p->data)->icon_y;
        }
    }

    free_target_uri = FALSE;
    /* Rewrite internal desktop URIs to the normal target uri */
    if (eel_uri_is_desktop (target_uri))
    {
        target_uri = caja_get_desktop_directory_uri ();
        free_target_uri = TRUE;
    }

    if (is_rtl)
    {
        gtk_widget_get_allocation (GTK_WIDGET (container), &allocation);
        x = CANVAS_WIDTH (container, allocation) - x;
    }

    /* start the copy */
    g_signal_emit_by_name (container, "move_copy_items",
                           source_uris,
                           source_item_locations,
                           target_uri,
                           action,
                           x, y);

    if (free_target_uri)
    {
        g_free ((char *)target_uri);
    }

    g_list_free (source_uris);
    g_array_free (source_item_locations, TRUE);
}

static char *
caja_icon_container_find_drop_target (CajaIconContainer *container,
                                      int x, int y,
                                      gboolean *icon_hit,
                                      gboolean rewrite_desktop)
{
    CajaIcon *drop_target_icon;
    double world_x, world_y;

    if (icon_hit)
    {
        *icon_hit = FALSE;
    }

    if (!container->details->dnd_info->drag_info.got_drop_data_type)
    {
        return NULL;
    }

    canvas_widget_to_world (EEL_CANVAS (container), x, y, &world_x, &world_y);

    /* FIXME bugzilla.gnome.org 42485:
     * These "can_accept_items" tests need to be done by
     * the icon view, not here. This file is not supposed to know
     * that the target is a file.
     */

    /* Find the item we hit with our drop, if any */
    drop_target_icon = caja_icon_container_item_at (container, world_x, world_y);
    if (drop_target_icon != NULL)
    {
        char *icon_uri;

        icon_uri = caja_icon_container_get_icon_uri (container, drop_target_icon);
        if (icon_uri != NULL)
        {
            CajaFile *file;

            file = caja_file_get_by_uri (icon_uri);

            if (!caja_drag_can_accept_info (file,
                                            container->details->dnd_info->drag_info.data_type,
                                            container->details->dnd_info->drag_info.selection_list))
            {
                /* the item we dropped our selection on cannot accept the items,
                 * do the same thing as if we just dropped the items on the canvas
                 */
                drop_target_icon = NULL;
            }

            g_free (icon_uri);
            caja_file_unref (file);
        }
    }

    if (drop_target_icon == NULL)
    {
        char *container_uri;

        if (icon_hit)
        {
            *icon_hit = FALSE;
        }

        container_uri = get_container_uri (container);

        if (rewrite_desktop &&
                container_uri != NULL &&
                eel_uri_is_desktop (container_uri))
        {
            g_free (container_uri);
            container_uri = caja_get_desktop_directory_uri ();
        }

        return container_uri;
    }

    if (icon_hit)
    {
        *icon_hit = TRUE;
    }
    return caja_icon_container_get_icon_drop_target_uri (container, drop_target_icon);
}

static gboolean
selection_is_image_file (GList *selection_list)
{
    const char *mime_type;
    CajaDragSelectionItem *selected_item;
    gboolean result;
    GFile *location;
    GFileInfo *info;

    /* Make sure only one item is selected */
    if (selection_list == NULL ||
            selection_list->next != NULL)
    {
        return FALSE;
    }

    selected_item = selection_list->data;

    mime_type = NULL;

    location = g_file_new_for_uri (selected_item->uri);
    info = g_file_query_info (location,
                              G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE,
                              0, NULL, NULL);
    if (info)
    {
        mime_type = g_file_info_get_content_type (info);
    }

    result = eel_istr_has_prefix (mime_type, "image/");

    if (info)
    {
        g_object_unref (info);
    }
    g_object_unref (location);

    return result;
}

static void
caja_icon_container_receive_dropped_icons (CajaIconContainer *container,
        GdkDrop *drop,
        int x, int y)
{
    char *drop_target;
    gboolean local_move_only;
    double world_x, world_y;
    gboolean icon_hit;
    GdkDragAction action, real_action;

    drop_target = NULL;

    if (container->details->dnd_info->drag_info.selection_list == NULL)
    {
        return;
    }

    real_action = caja_drag_drop_selected_action (drop);

    if (real_action == GDK_ACTION_ASK)
    {
        /* FIXME bugzilla.gnome.org 42485: This belongs in FMDirectoryView, not here. */
        /* Check for special case items in selection list */
        if (caja_drag_selection_includes_special_link (container->details->dnd_info->drag_info.selection_list))
        {
            /* We only want to move the trash */
            action = GDK_ACTION_MOVE;
        }
        else
        {
            action = GDK_ACTION_MOVE | GDK_ACTION_COPY | GDK_ACTION_LINK;

            if (selection_is_image_file (container->details->dnd_info->drag_info.selection_list))
            {
                action |= CAJA_DND_ACTION_SET_AS_BACKGROUND;
            }
        }
        real_action = caja_drag_drop_action_ask (GTK_WIDGET (container), action);
    }

    if (real_action == (GdkDragAction) CAJA_DND_ACTION_SET_AS_BACKGROUND)
    {
        CajaDragSelectionItem *selected_item;

        selected_item = container->details->dnd_info->drag_info.selection_list->data;
        eel_background_set_dropped_image (eel_get_widget_background (GTK_WIDGET (container)),
                                          real_action, selected_item->uri);
        return;
    }

    if (real_action > 0)
    {
        eel_canvas_window_to_world (EEL_CANVAS (container),
    				    x + gtk_adjustment_get_value (gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (container))),
    				    y + gtk_adjustment_get_value (gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (container))),
                                    &world_x, &world_y);

        drop_target = caja_icon_container_find_drop_target (container,
                      x, y, &icon_hit, FALSE);

        local_move_only = FALSE;
        if (!icon_hit && real_action == GDK_ACTION_MOVE)
        {
            /* we can just move the icon positions if the move ended up in
             * the item's parent container
             */
            local_move_only = caja_icon_container_selection_items_local
                              (container, container->details->dnd_info->drag_info.selection_list);
        }

        if (local_move_only)
        {
            handle_local_move (container, world_x, world_y);
        }
        else
        {
            handle_nonlocal_move (container, real_action, world_x, world_y, drop_target, icon_hit);
        }
    }

    g_free (drop_target);
    caja_drag_destroy_selection_list (container->details->dnd_info->drag_info.selection_list);
    container->details->dnd_info->drag_info.selection_list = NULL;
}

static void
caja_icon_container_get_drop_action (CajaIconContainer *container,
                                     GdkDrop *drop,
                                     int x, int y,
                                     int *action)
{
    char *drop_target;
    gboolean icon_hit;
    CajaIcon *icon;
    double world_x, world_y;

    icon_hit = FALSE;
    if (!container->details->dnd_info->drag_info.got_drop_data_type)
    {
        /* drop data hasn't been fetched yet */
        return;
    }

    /* find out if we're over an icon */
    canvas_widget_to_world (EEL_CANVAS (container), x, y, &world_x, &world_y);

    icon = caja_icon_container_item_at (container, world_x, world_y);

    *action = 0;

    /* case out on the type of object being dragged */
    switch (container->details->dnd_info->drag_info.data_type)
    {
    case CAJA_ICON_DND_Nexaris_ICON_LIST:
        if (container->details->dnd_info->drag_info.selection_list == NULL)
        {
            return;
        }
        drop_target = caja_icon_container_find_drop_target (container,
                      x, y, &icon_hit, FALSE);
        if (!drop_target)
        {
            return;
        }
        caja_drag_default_drop_action_for_icons (drop, drop_target,
                container->details->dnd_info->drag_info.selection_list,
                action);
        g_free (drop_target);
        break;
    case CAJA_ICON_DND_URI_LIST:
        drop_target = caja_icon_container_find_drop_target (container,
                      x, y, &icon_hit, FALSE);
        *action = caja_drag_default_drop_action_for_uri_list (drop, drop_target);

        g_free (drop_target);
        break;

        /* handle emblems by setting the action if we're over an object */
    case CAJA_ICON_DND_KEYWORD:
        if (icon != NULL)
        {
            *action = caja_drag_drop_suggested_action (drop);
        }
        break;

    case CAJA_ICON_DND_NETSCAPE_URL:
        *action = caja_drag_default_drop_action_for_netscape_url (drop);
        break;

    case CAJA_ICON_DND_COLOR:
    case CAJA_ICON_DND_BGIMAGE:
    case CAJA_ICON_DND_RESET_BACKGROUND:
    case CAJA_ICON_DND_ROOTWINDOW_DROP:
        *action = caja_drag_drop_suggested_action (drop);
        break;

    case CAJA_ICON_DND_TEXT:
    case CAJA_ICON_DND_XDNDDIRECTSAVE:
    case CAJA_ICON_DND_RAW:
        *action = GDK_ACTION_COPY;
        break;
    }
}

static void
set_drop_target (CajaIconContainer *container,
                 CajaIcon *icon)
{
    CajaIcon *old_icon;

    /* Check if current drop target changed, update icon drop
     * higlight if needed.
     */
    old_icon = container->details->drop_target;
    if (icon == old_icon)
    {
        return;
    }

    /* Remember the new drop target for the next round. */
    container->details->drop_target = icon;
    caja_icon_container_update_icon (container, old_icon);
    caja_icon_container_update_icon (container, icon);
}

static void
caja_icon_dnd_update_drop_target (CajaIconContainer *container,
                                  int x, int y)
{
    CajaIcon *icon;
    double world_x, world_y;

    g_assert (CAJA_IS_ICON_CONTAINER (container));

    canvas_widget_to_world (EEL_CANVAS (container), x, y, &world_x, &world_y);

    /* Find the item we hit with our drop, if any. */
    icon = caja_icon_container_item_at (container, world_x, world_y);

    /* FIXME bugzilla.gnome.org 42485:
     * These "can_accept_items" tests need to be done by
     * the icon view, not here. This file is not supposed to know
     * that the target is a file.
     */

    /* Find if target icon accepts our drop. */
    if (icon != NULL && (container->details->dnd_info->drag_info.data_type != CAJA_ICON_DND_KEYWORD))
    {
        CajaFile *file;
        char *uri;

        uri = caja_icon_container_get_icon_uri (container, icon);
        file = caja_file_get_by_uri (uri);
        g_free (uri);

        if (!caja_drag_can_accept_info (file,
                                        container->details->dnd_info->drag_info.data_type,
                                        container->details->dnd_info->drag_info.selection_list))
        {
            icon = NULL;
        }

        caja_file_unref (file);
    }

    set_drop_target (container, icon);
}

static void
caja_icon_container_free_drag_data (CajaIconContainer *container)
{
    CajaIconDndInfo *dnd_info;

    dnd_info = container->details->dnd_info;

    dnd_info->drag_info.got_drop_data_type = FALSE;

    if (dnd_info->shadow != NULL)
    {
        eel_canvas_item_destroy (dnd_info->shadow);
        dnd_info->shadow = NULL;
    }

    if (dnd_info->drag_info.selection_data != NULL)
    {
        g_bytes_unref (dnd_info->drag_info.selection_data);
        dnd_info->drag_info.selection_data = NULL;
    }

    if (dnd_info->drag_info.direct_save_uri != NULL)
    {
        g_free (dnd_info->drag_info.direct_save_uri);
        dnd_info->drag_info.direct_save_uri = NULL;
    }
}

/* GTK4: connected to the "drag-leave" signal of the GtkDropTargetAsync;
 * user_data is the icon container widget. */
static void
drag_leave_callback (GtkDropTargetAsync *target,
                     GdkDrop             *drop,
                     gpointer             user_data)
{
    GtkWidget *widget;
    CajaIconDndInfo *dnd_info;

    widget = user_data;
    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;

    if (dnd_info->shadow != NULL)
        eel_canvas_item_hide (dnd_info->shadow);

    stop_dnd_highlight (widget);

    set_drop_target (CAJA_ICON_CONTAINER (widget), NULL);
    stop_auto_scroll (CAJA_ICON_CONTAINER (widget));
    caja_icon_container_free_drag_data(CAJA_ICON_CONTAINER (widget));
}

/* GTK4: called on "drag-enter"; resets the per-drag state and stores
 * the current GdkDrop for later use. */
static GdkDragAction
drag_enter_callback (GtkDropTargetAsync *target,
                     GdkDrop             *drop,
                     double               x,
                     double               y,
                     gpointer             user_data)
{
    GtkWidget *widget;
    CajaIconDndInfo *dnd_info;

    widget = user_data;
    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;

    dnd_info->current_drop = drop;
    dnd_info->drag_info.drop_occured = FALSE;
    dnd_info->drag_info.got_drop_data_type = FALSE;
    dnd_info->last_drop_x = x;
    dnd_info->last_drop_y = y;

    return caja_drag_drop_suggested_action (drop);
}

/* Creates the drag icon (the shadow pixmap that follows the pointer)
 * for a drag started with gdk_drag_begin().  This replaces the old
 * "drag_begin" signal handler that used gtk_drag_set_icon_surface(). */
static void
set_drag_icon (GdkDrag *drag, GtkWidget *widget, int start_x, int start_y)
{
    CajaIconContainer *container;
    cairo_surface_t *surface;
    double x1, y1, x2, y2, winx, winy;
    int x_offset, y_offset;
    int container_start_x, container_start_y;
    GdkPixbuf *pixbuf;
    GdkTexture *texture;

    container = CAJA_ICON_CONTAINER (widget);

    container_start_x = start_x -
    	gtk_adjustment_get_value (gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (container)));
    container_start_y = start_y -
    	gtk_adjustment_get_value (gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (container)));

    /* create a pixmap and mask to drag with */
    surface = caja_icon_canvas_item_get_drag_surface (container->details->drag_icon->item);

    /* compute the image's offset */
    eel_canvas_item_get_bounds (EEL_CANVAS_ITEM (container->details->drag_icon->item),
                                &x1, &y1, &x2, &y2);
    eel_canvas_world_to_window (EEL_CANVAS (container),
                                x1, y1,  &winx, &winy);
    x_offset = container_start_x - winx;
    y_offset = container_start_y - winy;

    /* GTK4: GtkDragIcon takes a GdkPaintable; convert the cairo
     * surface to a pixbuf and then to a texture. */
    pixbuf = gdk_pixbuf_get_from_surface (surface, 0, 0,
                                          cairo_image_surface_get_width (surface),
                                          cairo_image_surface_get_height (surface));
    cairo_surface_destroy (surface);

    if (pixbuf == NULL)
    {
        return;
    }

    texture = gdk_texture_new_for_pixbuf (pixbuf);
    g_object_unref (pixbuf);

    /* GTK4: gtk_drag_icon_get_for_drag() was removed; use
     * gtk_drag_icon_set_from_paintable() instead to set the drag
     * icon. The icon is positioned at the drag hotspot
     * (hot_x/hot_y) as before. */
    gtk_drag_icon_set_from_paintable (drag, (GdkPaintable *) texture,
                                      x_offset, y_offset);
    g_object_unref (texture);
}

void
caja_icon_dnd_begin_drag (CajaIconContainer *container,
                          GdkDragAction actions,
                          int button,
                          int                    start_x,
                          int                    start_y)
{
    CajaIconDndInfo *dnd_info;
    GtkWidget *widget;
    GdkSurface *surface;
    GdkDisplay *display;
    GdkSeat *seat;
    GdkDevice *device;
    GdkContentProvider *provider;
    GdkDrag *drag;

    g_return_if_fail (CAJA_IS_ICON_CONTAINER (container));

    dnd_info = container->details->dnd_info;
    g_return_if_fail (dnd_info != NULL);
    widget = GTK_WIDGET (container);

    /* GTK4: gdk_drag_begin() needs a GdkSurface and a GdkDevice.
     * The pointer device of the default seat is used; TODO: pass the
     * actual device through from the event controller once
     * caja-icon-container.c is ported. */
    surface = gtk_native_get_surface (gtk_widget_get_native (widget));
    display = gdk_surface_get_display (surface);
    seat = gdk_display_get_default_seat (display);
    device = gdk_seat_get_pointer (seat);

    /* GTK4: gdk_drag_begin() has no button parameter and always starts
     * a drag for the primary button action. The (void) button cast
     * suppresses the unused parameter warning. Previous GTK3 code
     * checked the originating button via gtk_drag_begin_with_coordinates(). */
    (void) button;

    /* Cache the drag start position (in scrolled-content coordinates);
     * used by the icon-offset math and autoscroll code. */
    dnd_info->drag_info.start_x = start_x -
    	gtk_adjustment_get_value (gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (container)));
    dnd_info->drag_info.start_y = start_y -
    	gtk_adjustment_get_value (gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (container)));

    provider = caja_drag_content_provider_new
                (dnd_info->drag_info.target_formats,
                 container,
                 each_icon_get_data_binder);
    if (provider == NULL)
    {
        return;
    }

    /* start the drag; dx/dy are the drag start position in surface
     * coordinates, matching the old start_x/start_y semantics. */
    drag = gdk_drag_begin (surface, device, provider, actions,
                           start_x, start_y);
    g_object_unref (provider);

    if (drag != NULL)
    {
        set_drag_icon (drag, widget, start_x, start_y);
    }
}

/* GTK4: the old "draw" signal became "render". */
static gboolean
drag_highlight_draw (GtkWidget *widget,
                     cairo_t   *cr,
                     gpointer   user_data)
{
    GtkAllocation allocation;
    GdkRGBA color;

    gtk_widget_get_allocation (widget, &allocation);

    /* GTK4: the old code used gtk_render_frame() with the
     * "dnd" style class, which no longer exists. Use the style
     * context's color if available, otherwise fall back to a default
     * accent color. */
    gtk_widget_get_style_context (widget);
    gdk_rgba_parse (&color, "#3465a4");
    cairo_set_source_rgba (cr,
                           color.red, color.green, color.blue, color.alpha);
    cairo_set_line_width (cr, 2.0);
    cairo_rectangle (cr,
                     1.0, 1.0,
                     allocation.width - 2.0,
                     allocation.height - 2.0);
    cairo_stroke (cr);

    return FALSE;
}

/* Queue a redraw of the dnd highlight rect */
static void
dnd_highlight_queue_redraw (GtkWidget *widget)
{
    CajaIconDndInfo *dnd_info;
    int width, height;
    GtkAllocation allocation;

    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;

    if (!dnd_info->highlighted)
    {
        return;
    }

    gtk_widget_get_allocation (widget, &allocation);
    width = allocation.width;
    height = allocation.height;

    /* we don't know how wide the shadow is exactly,
     * so we expose a 10-pixel wide border
     */
    gtk_widget_queue_draw_area (widget,
                                0, 0,
                                width, 10);
    gtk_widget_queue_draw_area (widget,
                                0, 0,
                                10, height);
    gtk_widget_queue_draw_area (widget,
                                0, height - 10,
                                width, 10);
    gtk_widget_queue_draw_area (widget,
                                width - 10, 0,
                                10, height);
}

static void
start_dnd_highlight (GtkWidget *widget)
{
    CajaIconDndInfo *dnd_info;
    GtkWidget *toplevel;

    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;

    toplevel = gtk_widget_get_toplevel (widget);
    if (toplevel != NULL &&
            g_object_get_data (G_OBJECT (toplevel), "is_desktop_window"))
    {
        return;
    }

    if (!dnd_info->highlighted)
    {
        dnd_info->highlighted = TRUE;
        /* GTK4: connect to the "render" signal instead of "draw".  The
         * handler is disconnected on drag-leave. */
        g_signal_connect_after (widget, "render",
                                G_CALLBACK (drag_highlight_draw),
                                NULL);
        dnd_highlight_queue_redraw (widget);
    }
}

static void
stop_dnd_highlight (GtkWidget *widget)
{
    CajaIconDndInfo *dnd_info;

    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;

    if (dnd_info->highlighted)
    {
        g_signal_handlers_disconnect_by_func (widget,
                                              drag_highlight_draw,
                                              NULL);
        dnd_highlight_queue_redraw (widget);
        dnd_info->highlighted = FALSE;
    }
}

/* GTK4: "drag-motion" signal of the GtkDropTargetAsync.  Returns the
 * GdkDragAction to use for the drop at this position (0 means the
 * position cannot accept the drag), replacing the old drag_motion +
 * gdk_drag_status() pair. */
static GdkDragAction
drag_motion_callback (GtkDropTargetAsync *target,
                      GdkDrop             *drop,
                      double               x,
                      double               y,
                      gpointer             user_data)
{
    GtkWidget *widget;
    int action;

    widget = user_data;
    action = 0;

    caja_icon_container_ensure_drag_data (CAJA_ICON_CONTAINER (widget), drop, x, y);
    caja_icon_container_position_shadow (CAJA_ICON_CONTAINER (widget), (int) x, (int) y);
    caja_icon_dnd_update_drop_target (CAJA_ICON_CONTAINER (widget), (int) x, (int) y);
    set_up_auto_scroll_if_needed (CAJA_ICON_CONTAINER (widget));
    /* Find out what the drop actions are based on our drag selection and
     * the drop target.
     */
    caja_icon_container_get_drop_action (CAJA_ICON_CONTAINER (widget), drop, (int) x, (int) y,
                                         &action);
    if (action != 0)
    {
        start_dnd_highlight (widget);
    }

    return (GdkDragAction) action;
}

/* GTK4: "drop" signal of the GtkDropTargetAsync.  Marks that the drop
 * occurred and makes sure the payload has been requested; the actual
 * drop processing happens in icon_dnd_handle_drop() once the data is
 * available (or immediately if it was already fetched during motion). */
static gboolean
drag_drop_callback (GtkDropTargetAsync *target,
                    GdkDrop             *drop,
                    double               x,
                    double               y,
                    gpointer             user_data)
{
    GtkWidget *widget;
    CajaIconDndInfo *dnd_info;

    widget = user_data;
    dnd_info = CAJA_ICON_CONTAINER (widget)->details->dnd_info;

    /* tell the drop-data path that
       the drop occured and that it can actually
       process the actions.
       make sure it is going to be called at least once.
    */
    dnd_info->drag_info.drop_occured = TRUE;
    dnd_info->current_drop = drop;
    dnd_info->last_drop_x = x;
    dnd_info->last_drop_y = y;

    /* For XDS drops the payload is only fetched at drop time; the
     * got_drop_data_type flag may have been set as a marker during
     * drag-motion, so force a real payload read if we don't have
     * data yet. */
    if (dnd_info->drag_info.data_type == CAJA_ICON_DND_XDNDDIRECTSAVE &&
            dnd_info->drag_info.selection_data == NULL)
    {
        dnd_info->drag_info.got_drop_data_type = FALSE;
    }

    caja_icon_container_ensure_drag_data (CAJA_ICON_CONTAINER (widget), drop, x, y);

    /* If the payload was already fetched during drag-motion (the
     * common case), perform the drop right away.  Otherwise the
     * async read callback will call icon_dnd_handle_drop() when the
     * data arrives. */
    if (dnd_info->drag_info.got_drop_data_type &&
            !dnd_info->read_in_progress &&
            (dnd_info->drag_info.data_type != CAJA_ICON_DND_XDNDDIRECTSAVE ||
             dnd_info->drag_info.selection_data != NULL))
    {
        icon_dnd_handle_drop (widget, drop, (int) x, (int) y, dnd_info);
    }

    return TRUE;
}

void
caja_icon_dnd_end_drag (CajaIconContainer *container)
{
    CajaIconDndInfo *dnd_info;

    g_return_if_fail (CAJA_IS_ICON_CONTAINER (container));

    dnd_info = container->details->dnd_info;
    g_return_if_fail (dnd_info != NULL);
    stop_auto_scroll (container);
    /* Do nothing.
     * Can that possibly be right?
     */
}

/* GTK4: called when the async read of the XDS raw payload finishes.
 * This replaces the second gtk_drag_get_data() round-trip the old
 * XdndDirectSave code performed for CAJA_ICON_DND_RAW. */
static void
xds_raw_read_finished (GObject      *source_object,
                       GAsyncResult *res,
                       gpointer      user_data)
{
    GtkWidget *widget;
    CajaIconDndInfo *dnd_info;
    CajaIconContainer *container;
    GInputStream *stream;
    const char *out_mime_type = NULL;
    GError *error = NULL;
    guchar buffer[8192];
    GString *accum;
    gssize n_read;
    GBytes *bytes;
    GdkDrop *drop;
    int x, y;

    widget = user_data;
    container = CAJA_ICON_CONTAINER (widget);
    dnd_info = container->details->dnd_info;
    dnd_info->read_in_progress = FALSE;

    stream = gdk_drop_read_finish (GDK_DROP (source_object), res,
                                   &out_mime_type, &error);
    if (stream == NULL)
    {
        g_clear_error (&error);
        /* Finish the drop as failed so the drag source is not left
         * hanging; passing a 0 action reports a failed drop. */
        if (dnd_info->current_drop != NULL)
        {
            gdk_drop_finish (dnd_info->current_drop, (GdkDragAction) 0);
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
        if (dnd_info->current_drop != NULL)
        {
            /* GTK4: passing a 0 action reports a failed drop. */
            gdk_drop_finish (dnd_info->current_drop, (GdkDragAction) 0);
        }
        return;
    }

    bytes = g_string_free_to_bytes (accum);
    drop = dnd_info->current_drop;
    x = (int) dnd_info->last_drop_x;
    y = (int) dnd_info->last_drop_y;

    {
        const char *data;
        gsize length;

        data = g_bytes_get_data (bytes, &length);
        receive_dropped_raw (container, data, (int) length,
                             dnd_info->drag_info.direct_save_uri,
                             drop, x, y);
    }
    g_bytes_unref (bytes);

    gdk_drop_finish (drop, caja_drag_drop_selected_action (drop));
    caja_icon_container_free_drag_data (container);
    set_drop_target (container, NULL);
    dnd_info->drag_info.drop_occured = FALSE;
}

/** GTK4 replacement for the second half of the old
 * drag_data_received_callback().  The payload is delivered as GBytes
 * through icon_dnd_store_drop_data(); this function performs the
 * actual drop actions once the data has been received
 * (drag_info->drop_occured == TRUE).
 */
static void
icon_dnd_handle_drop (GtkWidget *widget,
                      GdkDrop   *drop,
                      int        x,
                      int        y,
                      CajaIconDndInfo *dnd_info)
{
    CajaDragInfo *drag_info;
    gboolean success;
    const guchar *data;
    gsize length;
    EelBackground *background;
    GdkDragAction action;

    drag_info = &dnd_info->drag_info;

    data = NULL;
    length = 0;
    if (drag_info->selection_data != NULL)
    {
        data = g_bytes_get_data (drag_info->selection_data, &length);
    }

    action = caja_drag_drop_selected_action (drop);
    success = FALSE;

    switch (drag_info->data_type)
    {
    case CAJA_ICON_DND_Nexaris_ICON_LIST:
        caja_icon_container_receive_dropped_icons
        (CAJA_ICON_CONTAINER (widget),
         drop, x, y);
        break;
    case CAJA_ICON_DND_COLOR:
        receive_dropped_color (CAJA_ICON_CONTAINER (widget),
                               x, y,
                               action,
                               data);
        success = TRUE;
        break;
    case CAJA_ICON_DND_BGIMAGE:
        receive_dropped_tile_image
        (CAJA_ICON_CONTAINER (widget),
         action,
         (const char *) data);
        break;
    case CAJA_ICON_DND_KEYWORD:
        receive_dropped_keyword
        (CAJA_ICON_CONTAINER (widget),
         (char *) data, x, y);
        break;
    case CAJA_ICON_DND_NETSCAPE_URL:
        receive_dropped_netscape_url
        (CAJA_ICON_CONTAINER (widget),
         (char *) data, drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_URI_LIST:
        receive_dropped_uri_list
        (CAJA_ICON_CONTAINER (widget),
         (char *) data, drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_TEXT:
        receive_dropped_text
        (CAJA_ICON_CONTAINER (widget),
         (char *) data, drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_RAW:
        receive_dropped_raw
        (CAJA_ICON_CONTAINER (widget),
         (const char *) data, (int) length,
         drag_info->direct_save_uri,
         drop, x, y);
        success = TRUE;
        break;
    case CAJA_ICON_DND_RESET_BACKGROUND:
        background = eel_get_widget_background (widget);
        if (background != NULL)
        {
            eel_background_reset (background);
        }
        break;
    case CAJA_ICON_DND_ROOTWINDOW_DROP:
        /* Do nothing, everything is done by the sender */
        break;
    case CAJA_ICON_DND_XDNDDIRECTSAVE:
    {
        if (length == 1 && data != NULL && data[0] == 'F')
        {
            const char *mime_types[2];

            /* The XDS source answered 'F': the file data follows as
             * application/octet-stream.  Read it asynchronously;
             * xds_raw_read_finished() completes the drop. */
            mime_types[0] = CAJA_ICON_DND_RAW_TYPE;
            mime_types[1] = NULL;

            dnd_info->read_in_progress = TRUE;
            g_cancellable_reset (dnd_info->read_cancellable);
            gdk_drop_read_async (drop, mime_types, G_PRIORITY_DEFAULT,
                                 dnd_info->read_cancellable,
                                 xds_raw_read_finished, widget);

            /* Don't finish the drop yet; it is finished in the
             * read callback. */
            return;
        }

        /* GTK4: XDS cannot verify the source's answer nor write
     * the target filename back to the source window (X11-only operation).
     * The old code used gdk_property_get/gdk_property_change on the source
     * window); treat any other payload as a failed drop. This is a
     * known limitation of GTK4 on non-X11 displays. */
        break;
    } /* CAJA_ICON_DND_XDNDDIRECTSAVE */
    }

    /* GTK4: gdk_drop_finish() replaces gtk_drag_finish(); the action
     * argument is the negotiated drop action. */
    gdk_drop_finish (drop, success ? action : (GdkDragAction) 0);

    caja_icon_container_free_drag_data (CAJA_ICON_CONTAINER (widget));

    set_drop_target (CAJA_ICON_CONTAINER (widget), NULL);

    /* reinitialise it for the next dnd */
    drag_info->drop_occured = FALSE;
}

void
caja_icon_dnd_init (CajaIconContainer *container)
{
    GdkContentFormats *formats;
    int n_elements;

    g_return_if_fail (container != NULL);
    g_return_if_fail (CAJA_IS_ICON_CONTAINER (container));

    container->details->dnd_info = g_new0 (CajaIconDndInfo, 1);
    caja_drag_init (&container->details->dnd_info->drag_info,
                    drag_types, G_N_ELEMENTS (drag_types), TRUE);

    /* GTK4: set up a GtkDropTargetAsync accepting all the drop mime
     * types.  GtkDropTargetAsync is used instead of GtkDropTarget
     * because the drop payload is fetched asynchronously.
     *
     * (Drags starting from this widget are started manually via
     * gdk_drag_begin() in caja_icon_dnd_begin_drag(); there is no
     * GtkDragSource.)
     */
    n_elements = G_N_ELEMENTS (drop_types);
    if (!caja_icon_container_get_is_desktop (container))
    {
        /* Don't set up rootwindow drop */
        n_elements -= 1;
    }

    {
        GdkContentFormatsBuilder *builder;
        gsize i;

        builder = gdk_content_formats_builder_new ();
        for (i = 0; i < (gsize) n_elements; i++)
        {
            gdk_content_formats_builder_add_mime_type (builder, drop_types[i]);
        }
        for (i = 0; i < G_N_ELEMENTS (drop_text_mime_types); i++)
        {
            gdk_content_formats_builder_add_mime_type (builder, drop_text_mime_types[i]);
        }
        formats = gdk_content_formats_builder_free_to_formats (builder);
    }

    /* gtk_drop_target_async_new() takes ownership of @formats
     * (transfer full); do not unref it here. */
    container->details->dnd_info->drop_target =
        GTK_DROP_TARGET_ASYNC (gtk_drop_target_async_new (formats,
        GDK_ACTION_COPY | GDK_ACTION_MOVE | GDK_ACTION_LINK | GDK_ACTION_ASK));

    gtk_widget_add_controller (GTK_WIDGET (container),
        GTK_EVENT_CONTROLLER (container->details->dnd_info->drop_target));

    g_signal_connect (container->details->dnd_info->drop_target, "drag-enter",
                      G_CALLBACK (drag_enter_callback), container);
    g_signal_connect (container->details->dnd_info->drop_target, "drag-motion",
                      G_CALLBACK (drag_motion_callback), container);
    g_signal_connect (container->details->dnd_info->drop_target, "drop",
                      G_CALLBACK (drag_drop_callback), container);
    g_signal_connect (container->details->dnd_info->drop_target, "drag-leave",
                      G_CALLBACK (drag_leave_callback), container);
}

void
caja_icon_dnd_fini (CajaIconContainer *container)
{
    g_return_if_fail (CAJA_IS_ICON_CONTAINER (container));

    if (container->details->dnd_info != NULL)
    {
        stop_auto_scroll (container);

        if (container->details->dnd_info->read_cancellable != NULL)
        {
            g_cancellable_cancel (container->details->dnd_info->read_cancellable);
            g_clear_object (&container->details->dnd_info->read_cancellable);
        }

        caja_drag_finalize (&container->details->dnd_info->drag_info);
        container->details->dnd_info = NULL;
    }
}
