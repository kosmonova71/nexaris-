/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* caja-dnd.h - Common Drag & drop handling code shared by the icon container
   and the list view.

   Copyright (C) 2000 Eazel, Inc.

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

#ifndef CAJA_DND_H
#define CAJA_DND_H

#include <gtk/gtk.h>

#include "caja-window-slot-info.h"

/* Drag & Drop target mime type names.  In GTK4 the old GtkTargetEntry
 * "target" strings are plain mime type strings. */
#define CAJA_ICON_DND_Nexaris_ICON_LIST_TYPE	"x-special/nexaris-icon-list"
#define CAJA_ICON_DND_URI_LIST_TYPE		"text/uri-list"
#define CAJA_ICON_DND_NETSCAPE_URL_TYPE	"_NETSCAPE_URL"
#define CAJA_ICON_DND_COLOR_TYPE		"application/x-color"
#define CAJA_ICON_DND_BGIMAGE_TYPE		"property/bgimage"
#define CAJA_ICON_DND_KEYWORD_TYPE		"property/keyword"
#define CAJA_ICON_DND_RESET_BACKGROUND_TYPE "x-special/nexaris-reset-background"
#define CAJA_ICON_DND_ROOTWINDOW_DROP_TYPE	"application/x-rootwindow-drop"
#define CAJA_ICON_DND_XDNDDIRECTSAVE_TYPE	"XdndDirectSave0" /* XDS Protocol Type */
#define CAJA_ICON_DND_RAW_TYPE	"application/octet-stream"
#define CAJA_ICON_DND_TEXT_TYPE	"text/plain;charset=utf-8"

/* Item of the drag selection list */
typedef struct
{
    char *uri;
    gboolean got_icon_position;
    int icon_x, icon_y;
    int icon_width, icon_height;
} CajaDragSelectionItem;

/* Standard Drag & Drop types. */
typedef enum
{
    CAJA_ICON_DND_Nexaris_ICON_LIST,
    CAJA_ICON_DND_URI_LIST,
    CAJA_ICON_DND_NETSCAPE_URL,
    CAJA_ICON_DND_COLOR,
    CAJA_ICON_DND_BGIMAGE,
    CAJA_ICON_DND_KEYWORD,
    CAJA_ICON_DND_TEXT,
    CAJA_ICON_DND_RESET_BACKGROUND,
    CAJA_ICON_DND_XDNDDIRECTSAVE,
    CAJA_ICON_DND_RAW,
    CAJA_ICON_DND_ROOTWINDOW_DROP
} CajaIconDndTargetType;

typedef enum
{
    CAJA_DND_ACTION_FIRST = GDK_ACTION_ASK << 1,
    CAJA_DND_ACTION_SET_AS_BACKGROUND = CAJA_DND_ACTION_FIRST << 0,
    CAJA_DND_ACTION_SET_AS_FOLDER_BACKGROUND = CAJA_DND_ACTION_FIRST << 1,
    CAJA_DND_ACTION_SET_AS_GLOBAL_BACKGROUND = CAJA_DND_ACTION_FIRST << 2
} CajaDndAction;

/* drag&drop-related information. */
typedef struct
{
    /* Mime types the drag source offers / the drop target accepts,
     * built by caja_drag_init().  Replaces the GTK3 GtkTargetList. */
    GdkContentFormats *target_formats;

    /* Stuff saved at "receive data" time needed later in the drag. */
    gboolean got_drop_data_type;
    CajaIconDndTargetType data_type;

    /* Raw payload of the most recently received drop for data_type.
     * For the text-like targets (uri list, netscape url, keyword, raw)
     * the bytes are NUL-terminated so they can be used as plain C
     * strings, matching the old GtkSelectionData behavior.
     * Replaces GtkSelectionData *. */
    GBytes *selection_data;

    char *direct_save_uri;

    /* Start of the drag, in window coordinates. */
    int start_x, start_y;

    /* List of CajaDragSelectionItems, representing items being dragged, or NULL
     * if data about them has not been received from the source yet.
     */
    GList *selection_list;

    /* has the drop occured ? */
    gboolean drop_occured;

    /* whether or not need to clean up the previous dnd data */
    gboolean need_to_destroy;

    /* autoscrolling during dragging */
    int auto_scroll_timeout_id;
    gboolean waiting_to_autoscroll;
    gint64 start_auto_scroll_in;

} CajaDragInfo;

typedef struct
{
    /* NB: the following elements are managed by us */
    gboolean have_data;
    gboolean have_valid_data;

    gboolean drop_occured;

    /* The CAJA_ICON_DND_* target type of the received data. */
    unsigned int info;
    union
    {
        GList *selection_list;
        GList *uri_list;
        char *netscape_url;
    } data;

    /* NB: the following elements are managed by the caller of
     *   caja_drag_slot_proxy_init() */

    /* a fixed location, or NULL to use slot's location */
    GFile *target_location;
    /* a fixed slot, or NULL to use the window's active slot */
    CajaWindowSlotInfo *target_slot;

    /* GTK4 async drop state, managed internally by caja-dnd.c.
     * current_drop is a borrowed pointer that is only valid while the
     * drag operation is in progress over the widget. */
    GtkWidget *widget;
    GdkDrop *current_drop;
    GCancellable *read_cancellable;
    int read_in_progress;
} CajaDragSlotProxyInfo;

typedef void		(* CajaDragEachSelectedItemDataGet)	(const char *url,
        int x, int y, int w, int h,
        gpointer data);
typedef void		(* CajaDragEachSelectedItemIterator)	(CajaDragEachSelectedItemDataGet iteratee,
        gpointer iterator_context,
        gpointer data);

void			    caja_drag_init				(CajaDragInfo		      *drag_info,
        const char			     * const *mime_types,
        int				       mime_type_count,
        gboolean			       add_text_targets);
void			    caja_drag_finalize			(CajaDragInfo		      *drag_info);
CajaDragSelectionItem  *caja_drag_selection_item_new		(void);
void			    caja_drag_destroy_selection_list	(GList				      *selection_list);
GList			   *caja_drag_build_selection_list		(const char			      *data,
        gsize				      length);

/* GTK4 replacement for the old drag_data_get callback: builds the raw
 * payload for the given mime type by iterating the selected items.
 * Returns NULL if the mime type is not provided by Caja. */
GBytes			   *caja_drag_data_get_bytes		(const char			      *mime_type,
        gpointer			      container_context,
        CajaDragEachSelectedItemIterator  each_selected_item_iterator);

/* Builds a GdkContentProvider offering all mime types in formats,
 * using caja_drag_data_get_bytes() to produce the payloads.
 * Returns NULL if no payload could be produced.  This is the GTK4
 * replacement for the old drag_data_get + gtk_drag_begin_with_coordinates
 * combination on the source side. */
GdkContentProvider	   *caja_drag_content_provider_new	(GdkContentFormats	     *formats,
        gpointer			      container_context,
        CajaDragEachSelectedItemIterator  each_selected_item_iterator);

/* Returns the mime type from the drop's formats that is also in
 * accepted_formats, in the order preferred by the drag source.
 * Returns NULL if there is no common mime type. */
const char		   *caja_drag_find_drop_mime_type	(GdkDrop			      *drop,
        GdkContentFormats		     *accepted_formats);

/* Maps a mime type string to the corresponding CAJA_ICON_DND_*
 * target type, or -1 if the mime type is not handled by Caja. */
int			    caja_drag_target_type_for_mime_type	(const char			      *mime_type);

/* Best-effort replacement for gdk_drag_context_get_suggested_action():
 * GTK4 does not expose the source's suggested action, so prefer MOVE,
 * then COPY, then LINK among the actions the drop accepts. */
GdkDragAction		    caja_drag_drop_suggested_action	(GdkDrop			      *drop);

/* The action negotiated for the drop so far (replaces
 * gdk_drag_context_get_selected_action()). */
GdkDragAction		    caja_drag_drop_selected_action	(GdkDrop			      *drop);

GList *			    caja_drag_uri_list_from_selection_list	(const GList			      *selection_list);

GList *			    caja_drag_uri_list_from_array		(const char			     **uris);

gboolean		    caja_drag_items_local			(const char			      *target_uri,
        const GList			      *selection_list);
gboolean		    caja_drag_uris_local			(const char			      *target_uri,
        const GList			      *source_uri_list);
gboolean		    caja_drag_items_on_desktop		(const GList			      *selection_list);
void			    caja_drag_default_drop_action_for_icons (GdkDrop			      *drop,
        const char			      *target_uri,
        const GList			      *items,
        int				      *action);
GdkDragAction		    caja_drag_default_drop_action_for_netscape_url (GdkDrop			     *drop);
GdkDragAction		    caja_drag_default_drop_action_for_uri_list     (GdkDrop			     *drop,
        const char			     *target_uri_string);
int			    caja_drag_modifier_based_action		(int				      default_action,
        int				      non_default_action);

GdkDragAction		    caja_drag_drop_action_ask		(GtkWidget			      *widget,
        GdkDragAction			       possible_actions);
GdkDragAction		    caja_drag_drop_background_ask		(GtkWidget			      *widget,
        GdkDragAction			       possible_actions);

gboolean		    caja_drag_autoscroll_in_scroll_region	(GtkWidget			      *widget);
void			    caja_drag_autoscroll_calculate_delta	(GtkWidget			      *widget,
        float				      *x_scroll_delta,
        float				      *y_scroll_delta);
void			    caja_drag_autoscroll_start		(CajaDragInfo		      *drag_info,
        GtkWidget			      *widget,
        GSourceFunc			       callback,
        gpointer			       user_data);
void			    caja_drag_autoscroll_stop		(CajaDragInfo		      *drag_info);

gboolean		    caja_drag_selection_includes_special_link (GList			      *selection_list);

void                        caja_drag_slot_proxy_init               (GtkWidget *widget,
        CajaDragSlotProxyInfo *drag_info);

#endif
