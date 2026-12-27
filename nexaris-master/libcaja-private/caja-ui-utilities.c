/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* caja-ui-utilities.c - helper functions for GtkUIManager stuff

   Copyright (C) 2004 Red Hat, Inc.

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

   Authors: Alexander Larsson <alexl@redhat.com>
*/

#include <config.h>

#include <gtk/gtk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gio.h>

#include "caja-gtk4-compat.h"

#include <eel/eel-debug.h>
#include <eel/eel-graphic-effects.h>

#include "caja-ui-utilities.h"
#include "caja-file-utilities.h"
#include "caja-icon-info.h"

/* GTK4: GtkUIManager/GtkAction/GtkActionGroup are provided by the
 * compat layer in caja-ui-manager-gtk4.c; these helpers map onto its
 * merge-id + action-group API. */

void
caja_ui_unmerge_ui (GtkUIManager *ui_manager,
                    guint *merge_id,
                    GtkActionGroup **action_group)
{
    if (ui_manager == NULL)
        return;

    if (*merge_id != 0)
    {
        gtk_ui_manager_remove_ui (ui_manager, *merge_id);
        *merge_id = 0;
    }
    if (*action_group != NULL)
    {
        /* gtk_ui_manager_remove_action_group() drops the manager's
         * ref, which is the last one: prepare_merge_ui hands ownership
         * to the manager (same convention as real_merge_menus, which
         * unrefs right after insert).  No extra unref here — the group
         * may already be freed. */
        gtk_ui_manager_remove_action_group (ui_manager, *action_group);
        *action_group = NULL;
    }
}

void
caja_ui_prepare_merge_ui (GtkUIManager *ui_manager,
                          const char *name,
                          guint *merge_id,
                          GtkActionGroup **action_group)
{
    *merge_id = gtk_ui_manager_new_merge_id (ui_manager);
    *action_group = gtk_action_group_new (name);
    gtk_ui_manager_insert_action_group (ui_manager, *action_group, -1);
    /* The manager holds the only ref from here on (GTK3 convention:
     * callers unref after insert, e.g. real_merge_menus). */
    g_object_unref (*action_group);
}

char *
caja_get_ui_directory (void)
{
    return g_strdup (DATADIR "/caja/ui");
}

char *
caja_ui_file (const char *partial_path)
{
    char *path;

    path = g_build_filename (DATADIR "/caja/ui", partial_path, NULL);
    if (g_file_test (path, G_FILE_TEST_EXISTS))
    {
        return path;
    }
    g_free (path);
    return NULL;
}

const char *
caja_ui_string_get (const char *filename)
{
    static GHashTable *ui_cache = NULL;
    char *ui;

    if (ui_cache == NULL)
    {
        ui_cache = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
        eel_debug_call_at_shutdown_with_data ((GFreeFunc)g_hash_table_destroy, ui_cache);
    }

    ui = g_hash_table_lookup (ui_cache, filename);
    if (ui == NULL)
    {
        char *path;

        path = caja_ui_file (filename);
        if (path == NULL || !g_file_get_contents (path, &ui, NULL, NULL))
        {
            g_warning ("Unable to load ui file %s\n", filename);
        }
        g_free (path);
        g_hash_table_insert (ui_cache,
                             g_strdup (filename),
                             ui);
    }

    return ui;
}

static void
extension_menu_item_activate (GtkAction *action,
                              gpointer   user_data)
{
    CajaMenuItem *item;

    item = g_object_get_data (G_OBJECT (action), "caja-extension-menu-item");
    if (item != NULL)
    {
        caja_menu_item_activate (item);
    }
}

/* GTK4: GtkAction was removed; build a compat GtkAction (bridged to a
 * GSimpleAction by caja-ui-manager-gtk4.c) that activates the
 * CajaMenuItem. The item is owned by the caller's list, so the action
 * keeps its own reference and drops it when the action is finalized. */
GtkAction *
caja_action_from_menu_item (CajaMenuItem *item,
                            GtkWidget    *parent_widget)
{
    GtkAction *action;
    char *name;
    char *label;
    char *tip;
    char *icon;
    gboolean sensitive;

    g_return_val_if_fail (CAJA_MENU_IS_ITEM (item), NULL);

    (void) parent_widget;

    g_object_get (item,
                  "name", &name,
                  "label", &label,
                  "tip", &tip,
                  "icon", &icon,
                  "sensitive", &sensitive,
                  NULL);

    action = gtk_action_new (name, label, tip, NULL,
                             G_CALLBACK (extension_menu_item_activate), NULL);
    g_object_set (action, "icon-name", icon, "sensitive", sensitive, NULL);
    g_object_set_data_full (G_OBJECT (action), "caja-extension-menu-item",
                            g_object_ref (item), g_object_unref);

    g_free (name);
    g_free (label);
    g_free (tip);
    g_free (icon);

    return action;
}

GtkAction *
caja_toolbar_action_from_menu_item (CajaMenuItem *item, GtkWidget *parent_widget)
{
    GtkAction *action;
    gboolean priority;

    action = caja_action_from_menu_item (item, parent_widget);
    if (action == NULL)
    {
        return NULL;
    }

    /* High-priority items always show their label text in the toolbar. */
    g_object_get (item, "priority", &priority, NULL);
    g_object_set (action, "is-important", priority, NULL);

    return action;
}

static GdkPixbuf *
caja_get_thumbnail_frame (void)
{
    static GdkPixbuf *thumbnail_frame = NULL;

    if (thumbnail_frame == NULL)
    {
        char *image_path;

        image_path = caja_pixmap_file ("thumbnail_frame.png");
        if (image_path != NULL)
        {
            thumbnail_frame = gdk_pixbuf_new_from_file (image_path, NULL);
        }
        g_free (image_path);
    }

    return thumbnail_frame;
}

#define CAJA_THUMBNAIL_FRAME_LEFT 3
#define CAJA_THUMBNAIL_FRAME_TOP 3
#define CAJA_THUMBNAIL_FRAME_RIGHT 3
#define CAJA_THUMBNAIL_FRAME_BOTTOM 3

void
caja_ui_frame_image (GdkPixbuf **pixbuf)
{
    GdkPixbuf *pixbuf_with_frame, *frame;
    int left_offset, top_offset, right_offset, bottom_offset;

    frame = caja_get_thumbnail_frame ();
    if (frame == NULL) {
        return;
    }

    left_offset = CAJA_THUMBNAIL_FRAME_LEFT;
    top_offset = CAJA_THUMBNAIL_FRAME_TOP;
    right_offset = CAJA_THUMBNAIL_FRAME_RIGHT;
    bottom_offset = CAJA_THUMBNAIL_FRAME_BOTTOM;

    pixbuf_with_frame = eel_embed_image_in_frame
        (*pixbuf, frame,
         left_offset, top_offset, right_offset, bottom_offset);
    g_object_unref (*pixbuf);

    *pixbuf = pixbuf_with_frame;
}
