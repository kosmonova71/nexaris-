/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/*
 *  Caja:  Bookmarks sidebar
 *
 *  Copyright (C) 2020 Gordon N. Squash.
 *  Copyright (C) 2012-2021 The Nexaris developers
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation; either version 2 of the
 *  License, or (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this library; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 *  Authors: Gordon N. Squash
 *
 *  Based largely on the Caja Places sidebar and the Caja History sidebar.
 *  GTK4 port: Nexaris Desktop Team
 */

#include <config.h>

#include <gtk/gtk.h>
#include <glib/gi18n.h>
#include <cairo-gobject.h>

#include "caja-gtk4-compat.h"

#include <eel/eel-gtk-extensions.h>

#include <libcaja-private/caja-file.h>
#include <libcaja-private/caja-file-utilities.h>
#include <libcaja-private/caja-file-operations.h>

#include <libcaja-private/caja-bookmark.h>
#include <libcaja-private/caja-global-preferences.h>
#include <libcaja-private/caja-sidebar-provider.h>
#include <libcaja-private/caja-module.h>
#include <libcaja-private/caja-signaller.h>
#include <libcaja-private/caja-window-info.h>
#include <libcaja-private/caja-window-slot-info.h>

#include "caja-bookmark-list.h"
#include "caja-window.h"

#include "caja-bookmarks-sidebar.h"

static void caja_bookmarks_sidebar_iface_init (CajaSidebarIface *iface);
static void sidebar_provider_iface_init (CajaSidebarProviderIface *iface);
static GType caja_bookmarks_sidebar_provider_get_type (void);

G_DEFINE_TYPE_WITH_CODE (CajaBookmarksSidebar, caja_bookmarks_sidebar, GTK_TYPE_WIDGET,
                         G_IMPLEMENT_INTERFACE (CAJA_TYPE_SIDEBAR,
                                 caja_bookmarks_sidebar_iface_init))

G_DEFINE_TYPE_WITH_CODE (CajaBookmarksSidebarProvider, caja_bookmarks_sidebar_provider, G_TYPE_OBJECT,
                         G_IMPLEMENT_INTERFACE (CAJA_TYPE_SIDEBAR_PROVIDER,
                                 sidebar_provider_iface_init))

struct _CajaBookmarksSidebar
{
  GtkWidget parent_instance;
  GtkWidget *list_view;
  GtkWidget *scrolled_window;
  GListModel *model;
  GtkSingleSelection *selection_model;
  CajaWindowInfo *window;
  CajaBookmarkList *bookmarks;
  char *current_uri;
};

struct _CajaBookmarksSidebarClass
{
  GtkWidgetClass parent_class;
};

static gboolean
is_built_in_bookmark (CajaFile *file)
{
    gboolean built_in;
    gint idx;

    built_in = FALSE;

    for (idx = 0; idx < G_USER_N_DIRECTORIES; idx++) {
        if (caja_file_is_user_special_directory (file, idx)) {
            if (idx != G_USER_DIRECTORY_PUBLIC_SHARE && idx != G_USER_DIRECTORY_TEMPLATES) {
                built_in = TRUE;
            }
            break;
        }
    }

    return built_in;
}

static void
update_bookmarks (CajaBookmarksSidebar *sidebar)
{
    GListStore *store;
    CajaBookmark *bookmark = NULL;
    int bookmark_count = 0;
    int index = 0;
    GFile *root;
    CajaFile *file;
    cairo_surface_t *surface = NULL;
    char *name;
    gboolean bookmarks_list_empty = TRUE;
    guint select_position = GTK_INVALID_LIST_POSITION;

    store = g_list_store_new (G_TYPE_OBJECT);
    g_clear_object (&sidebar->model);
    sidebar->model = G_LIST_MODEL (store);

    bookmark_count = caja_bookmark_list_length (sidebar->bookmarks);

    for (index = 0; index < bookmark_count; index++)
    {
        bookmark = caja_bookmark_list_item_at (sidebar->bookmarks, index);

        if (caja_bookmark_uri_known_not_to_exist (bookmark)) {
            g_object_unref (bookmark);
            continue;
        }

        root = caja_bookmark_get_location (bookmark);
        file = caja_file_get (root);

        if (is_built_in_bookmark (file)) {
            g_object_unref (root);
            caja_file_unref (file);
            g_object_unref (bookmark);
            continue;
        }

        bookmarks_list_empty = FALSE;
        surface = caja_bookmark_get_surface (bookmark, GTK_ICON_SIZE_NORMAL);
        name = caja_bookmark_get_name (bookmark);

        /* Create item object */
        GObject *item = g_object_new (G_TYPE_OBJECT, NULL);
        g_object_set_data_full (item, "surface", surface, (GDestroyNotify) cairo_surface_destroy);
        g_object_set_data_full (item, "name", name, g_free);
        g_object_set_data_full (item, "bookmark", bookmark, g_object_unref);
        g_object_set_data_full (item, "index", GINT_TO_POINTER (index), NULL);

        g_list_store_append (store, item);
        g_object_unref (item);

        /* Select if this bookmark matches current URI */
        char *bookmark_uri = caja_bookmark_get_uri (bookmark);
        if (g_strcmp0 (bookmark_uri, sidebar->current_uri) == 0)
        {
            select_position = index;
        }
        g_free (bookmark_uri);
    }

    /* If the user has no user-defined bookmarks, add a placeholder row */
    if (bookmarks_list_empty)
    {
        GObject *item = g_object_new (G_TYPE_OBJECT, NULL);
        g_object_set_data (item, "name", g_strdup (_("No bookmarks defined")));
        g_object_set_data (item, "bookmark", NULL);
        g_object_set_data (item, "index", GINT_TO_POINTER (-1));
        g_list_store_append (store, item);
        g_object_unref (item);
        select_position = 0;
    }

    if (select_position != GTK_INVALID_LIST_POSITION)
    {
        gtk_single_selection_set_selected (sidebar->selection_model, select_position);
    }
}

static void
open_selected_item (CajaBookmarksSidebar *sidebar,
                    guint position,
                    CajaWindowOpenFlags flags)
{
    CajaWindowSlotInfo *slot;
    GObject *item = g_list_model_get_item (sidebar->model, position);
    if (!item)
        return;

    CajaBookmark *bookmark = g_object_get_data (item, "bookmark");
    g_object_unref (item);

    if (bookmark == NULL)
        return;

    GFile *location = caja_bookmark_get_location (bookmark);

    slot = caja_window_info_get_active_slot (sidebar->window);

    caja_window_slot_info_open_location (slot, location,
                                         CAJA_WINDOW_OPEN_ACCORDING_TO_MODE,
                                         flags, NULL);

    g_object_unref (location);
}

static void
row_activated_callback (GtkListView *list_view,
                        guint position,
                        gpointer user_data)
{
    CajaBookmarksSidebar *sidebar = CAJA_BOOKMARKS_SIDEBAR (user_data);
    open_selected_item (sidebar, position, 0);
}

static void
tree_view_button_press_cb (GtkGestureClick *gesture,
                           int n_press,
                           double x,
                           double y,
                           gpointer user_data)
{
    int open_flags = 0;
    CajaBookmarksSidebar *sidebar;
    GtkListItem *list_item;

    if (gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture)) == GDK_BUTTON_MIDDLE)
        open_flags = CAJA_WINDOW_OPEN_FLAG_NEW_TAB;
    else
        return;

    sidebar = CAJA_BOOKMARKS_SIDEBAR (user_data);

    list_item = gtk_widget_get_child_at (GTK_WIDGET (sidebar->list_view), x, y);
    while (list_item && !GTK_IS_LIST_ITEM (list_item))
    {
        list_item = gtk_widget_get_parent (GTK_WIDGET (list_item));
    }

    if (list_item)
    {
        guint position = gtk_list_item_get_position (list_item);
        open_selected_item (sidebar, position, open_flags);
    }
}

static void
loading_uri_callback (CajaWindowInfo *window,
                      char *location,
                      CajaBookmarksSidebar *sidebar)
{
    if (strcmp (sidebar->current_uri, location) != 0)
    {
        GObject *item;
        CajaBookmark *bookmark;
        char *uri;

        g_free (sidebar->current_uri);
        sidebar->current_uri = g_strdup (location);

        gtk_single_selection_unselect_all (sidebar->selection_model);

        guint n_items = g_list_model_get_n_items (sidebar->model);
        for (guint i = 0; i < n_items; i++)
        {
            item = g_list_model_get_item (sidebar->model, i);
            bookmark = g_object_get_data (item, "bookmark");
            if (bookmark && ((uri = caja_bookmark_get_uri (bookmark)) != NULL))
            {
                if (strcmp (uri, location) == 0)
                {
                    g_free (uri);
                    gtk_single_selection_set_selected (sidebar->selection_model, i);
                    g_object_unref (item);
                    break;
                }
                g_free (uri);
            }
            g_object_unref (item);
        }
    }
}

static gboolean
is_row_selectable (GtkSelectionModel *selection,
                   guint position,
                   gpointer user_data)
{
    GObject *item = g_list_model_get_item (GTK_SELECTION_MODEL (selection)->model, position);
    if (!item)
        return FALSE;

    CajaBookmark *bookmark = g_object_get_data (item, "bookmark");
    g_object_unref (item);

    if (bookmark == NULL)
        return FALSE;

    return TRUE;
}

static void
caja_bookmarks_sidebar_init (CajaBookmarksSidebar *sidebar)
{
    sidebar->scrolled_window = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (sidebar->scrolled_window),
                                    GTK_POLICY_AUTOMATIC,
                                    GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_has_frame (GTK_SCROLLED_WINDOW (sidebar->scrolled_window), TRUE);
    gtk_scrolled_window_set_overlay_scrolling (GTK_SCROLLED_WINDOW (sidebar->scrolled_window), FALSE);

    sidebar->model = g_list_store_new (G_TYPE_OBJECT);
    sidebar->selection_model = gtk_single_selection_new (sidebar->model);
    g_signal_connect (sidebar->selection_model, "selection-changed",
                      NULL, NULL);

    sidebar->list_view = gtk_list_view_new (GTK_SELECTION_MODEL (sidebar->selection_model),
                                             gtk_signal_list_item_factory_new ());
    gtk_list_view_set_activate_on_single_click (GTK_LIST_VIEW (sidebar->list_view), TRUE);

    g_signal_connect (gtk_column_view_column_get_factory (gtk_list_view_get_column (GTK_LIST_VIEW (sidebar->list_view), 0)),
                      "setup", G_CALLBACK (caja_bookmarks_sidebar_list_setup_cb), sidebar);
    g_signal_connect (gtk_column_view_column_get_factory (gtk_list_view_get_column (GTK_LIST_VIEW (sidebar->list_view), 0)),
                      "bind", G_CALLBACK (caja_bookmarks_sidebar_list_bind_cb), sidebar);

    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (sidebar->scrolled_window),
                                   GTK_WIDGET (sidebar->list_view));
    gtk_widget_set_parent (sidebar->scrolled_window, GTK_WIDGET (sidebar));
    gtk_widget_set_visible (GTK_WIDGET (sidebar), TRUE);

    GtkEventControllerKey *key_controller = gtk_event_controller_key_new ();
    g_signal_connect (key_controller, "key-pressed",
                      G_CALLBACK (caja_bookmarks_sidebar_key_pressed_cb), sidebar);
    gtk_widget_add_controller (GTK_WIDGET (sidebar->list_view),
                               GTK_EVENT_CONTROLLER (key_controller));

    GtkGesture *click_gesture = gtk_gesture_click_new ();
    g_signal_connect (click_gesture, "pressed",
                      G_CALLBACK (tree_view_button_press_cb), sidebar);
    gtk_widget_add_controller (GTK_WIDGET (sidebar->list_view),
                               GTK_EVENT_CONTROLLER (click_gesture));

    GtkGesture *gesture_activate = gtk_gesture_click_new ();
    g_signal_connect (gesture_activate, "released",
                      G_CALLBACK (row_activated_callback), sidebar);
    gtk_widget_add_controller (GTK_WIDGET (sidebar->list_view),
                               GTK_EVENT_CONTROLLER (gesture_activate));

    update_bookmarks (sidebar);
}

static void
caja_bookmarks_sidebar_list_setup_cb (GtkSignalListItemFactory *factory,
                                      GtkListItem *list_item,
                                      gpointer user_data)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *image = gtk_image_new ();
    GtkWidget *label = gtk_label_new (NULL);

    gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_widget_set_hexpand (label, TRUE);

    gtk_box_append (GTK_BOX (box), image);
    gtk_box_append (GTK_BOX (box), label);
    gtk_list_item_set_child (list_item, box);
}

static void
caja_bookmarks_sidebar_list_bind_cb (GtkSignalListItemFactory *factory,
                                     GtkListItem *list_item,
                                     gpointer user_data)
{
    CajaBookmarksSidebar *sidebar = CAJA_BOOKMARKS_SIDEBAR (user_data);
    GtkWidget *box = gtk_list_item_get_child (list_item);
    GtkWidget *image = gtk_widget_get_first_child (box);
    GtkWidget *label = gtk_widget_get_next_sibling (image);

    GObject *item = gtk_list_item_get_item (list_item);
    if (!item)
        return;

    cairo_surface_t *surface = g_object_get_data (item, "surface");
    char *name = g_object_get_data (item, "name");
    CajaBookmark *bookmark = g_object_get_data (item, "bookmark");

    if (surface)
    {
        GdkTexture *texture = gdk_texture_new_for_pixbuf (
            gdk_pixbuf_get_from_surface (surface, 0, 0,
                                         cairo_image_surface_get_width (surface),
                                         cairo_image_surface_get_height (surface)));
        gtk_image_set_from_paintable (GTK_IMAGE (image), GDK_PAINTABLE (texture));
        g_object_unref (texture);
    }
    else
    {
        gtk_image_clear (GTK_IMAGE (image));
    }

    if (name)
    {
        gtk_label_set_text (GTK_LABEL (label), name);
    }

    if (bookmark == NULL)
    {
        PangoAttrList *attrs = pango_attr_list_new ();
        PangoAttribute *attr = pango_attr_style_new (PANGO_STYLE_ITALIC);
        pango_attr_list_insert (attrs, attr);
        gtk_label_set_attributes (GTK_LABEL (label), attrs);
        pango_attr_list_unref (attrs);
    }
    else
    {
        gtk_label_set_attributes (GTK_LABEL (label), NULL);
    }
}

static gboolean
caja_bookmarks_sidebar_key_pressed_cb (GtkEventControllerKey *controller,
                                       guint keyval,
                                       guint keycode,
                                       GdkModifierType state,
                                       CajaBookmarksSidebar *sidebar)
{
    guint modifiers = gtk_accelerator_get_default_mod_mask ();

    if (keyval == GDK_KEY_Return ||
        keyval == GDK_KEY_KP_Enter ||
        keyval == GDK_KEY_ISO_Enter ||
        keyval == GDK_KEY_space)
    {
        CajaWindowOpenFlags flags = 0;

        if ((state & modifiers) == GDK_SHIFT_MASK)
            flags = CAJA_WINDOW_OPEN_FLAG_NEW_TAB;
        else if ((state & modifiers) == GDK_CONTROL_MASK)
            flags = CAJA_WINDOW_OPEN_FLAG_NEW_WINDOW;

        guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
        if (pos != GTK_INVALID_LIST_POSITION)
        {
            open_selected_item (sidebar, pos, flags);
        }
        return TRUE;
    }

    if ((keyval == GDK_KEY_Delete || keyval == GDK_KEY_KP_Delete) && (state & modifiers) == 0)
    {
        /* Could add delete functionality here */
        return TRUE;
    }

    return FALSE;
}

static void
caja_bookmarks_sidebar_finalize (GObject *object)
{
    CajaBookmarksSidebar *sidebar;

    sidebar = CAJA_BOOKMARKS_SIDEBAR (object);

    g_free (sidebar->current_uri);

    G_OBJECT_CLASS (caja_bookmarks_sidebar_parent_class)->finalize (object);
}

static void
caja_bookmarks_sidebar_css_changed (GtkWidget *widget,
                                    GtkCssStyleChange *change)
{
    CajaBookmarksSidebar *sidebar;

    sidebar = CAJA_BOOKMARKS_SIDEBAR (widget);

    update_bookmarks (sidebar);
}

static void
caja_bookmarks_sidebar_measure (GtkWidget *widget,
                                GtkOrientation orientation,
                                int for_size,
                                int *minimum,
                                int *natural,
                                int *minimum_baseline,
                                int *natural_baseline)
{
    gtk_widget_measure (CAJA_BOOKMARKS_SIDEBAR (widget)->scrolled_window,
                        orientation, for_size,
                        minimum, natural, minimum_baseline, natural_baseline);
}

static void
caja_bookmarks_sidebar_size_allocate (GtkWidget *widget,
                                      int width,
                                      int height,
                                      int baseline)
{
    GtkAllocation alloc = { 0, 0, width, height };

    gtk_widget_size_allocate (CAJA_BOOKMARKS_SIDEBAR (widget)->scrolled_window,
                              &alloc, baseline);
}

static void
caja_bookmarks_sidebar_snapshot (GtkWidget *widget,
                                 GtkSnapshot *snapshot)
{
    gtk_widget_snapshot_child (widget,
                               CAJA_BOOKMARKS_SIDEBAR (widget)->scrolled_window,
                               snapshot);
}

static void
caja_bookmarks_sidebar_class_init (CajaBookmarksSidebarClass *class)
{
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (class);

    G_OBJECT_CLASS (class)->finalize = caja_bookmarks_sidebar_finalize;

    widget_class->css_changed = caja_bookmarks_sidebar_css_changed;
    widget_class->measure = caja_bookmarks_sidebar_measure;
    widget_class->size_allocate = caja_bookmarks_sidebar_size_allocate;
    widget_class->snapshot = caja_bookmarks_sidebar_snapshot;
}

static const char *
caja_bookmarks_sidebar_get_sidebar_id (CajaSidebar *sidebar)
{
    return CAJA_BOOKMARKS_SIDEBAR_ID;
}

static char *
caja_bookmarks_sidebar_get_tab_label (CajaSidebar *sidebar)
{
    return g_strdup (_("Bookmarks"));
}

static char *
caja_bookmarks_sidebar_get_tab_tooltip (CajaSidebar *sidebar)
{
    return g_strdup (_("Show a list of your personal bookmarks"));
}

static GdkPixbuf *
caja_bookmarks_sidebar_get_tab_icon (CajaSidebar *sidebar)
{
    return NULL;
}

static void
caja_bookmarks_sidebar_is_visible_changed (CajaSidebar *sidebar,
                                           gboolean is_visible)
{
}

static void
caja_bookmarks_sidebar_iface_init (CajaSidebarIface *iface)
{
    iface->get_sidebar_id = caja_bookmarks_sidebar_get_sidebar_id;
    iface->get_tab_label = caja_bookmarks_sidebar_get_tab_label;
    iface->get_tab_tooltip = caja_bookmarks_sidebar_get_tab_tooltip;
    iface->get_tab_icon = caja_bookmarks_sidebar_get_tab_icon;
    iface->is_visible_changed = caja_bookmarks_sidebar_is_visible_changed;
}

static void
caja_bookmarks_sidebar_set_parent_window (CajaBookmarksSidebar *sidebar,
                                          CajaWindowInfo *window)
{
    CajaWindowSlotInfo *slot;

    sidebar->window = window;

    slot = caja_window_info_get_active_slot (window);

    sidebar->bookmarks = caja_bookmark_list_new ();
    sidebar->current_uri = caja_window_slot_info_get_current_location (slot);

    g_signal_connect_object (sidebar->bookmarks, "contents_changed",
                             G_CALLBACK (update_bookmarks),
                             sidebar, G_CONNECT_SWAPPED);

    g_signal_connect_object (window, "loading_uri",
                             G_CALLBACK (loading_uri_callback),
                             sidebar, 0);

    update_bookmarks (sidebar);
}

static CajaSidebar *
caja_bookmarks_sidebar_create (CajaSidebarProvider *provider,
                               CajaWindowInfo *window)
{
    CajaBookmarksSidebar *sidebar;

    sidebar = g_object_new (caja_bookmarks_sidebar_get_type (), NULL);
    caja_bookmarks_sidebar_set_parent_window (sidebar, window);
    g_object_ref_sink (sidebar);

    return CAJA_SIDEBAR (sidebar);
}

static void
sidebar_provider_iface_init (CajaSidebarProviderIface *iface)
{
    iface->create = caja_bookmarks_sidebar_create;
}

static void
caja_bookmarks_sidebar_provider_init (CajaBookmarksSidebarProvider *sidebar)
{
}

static void
caja_bookmarks_sidebar_provider_class_init (CajaBookmarksSidebarProviderClass *class)
{
}

void
caja_bookmarks_sidebar_register (void)
{
    caja_module_add_type (caja_bookmarks_sidebar_provider_get_type ());
}