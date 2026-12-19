/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* fm-list-view.c - GTK4 port using GtkColumnView

   Copyright (C) 2000 Eazel, Inc.
   Copyright (C) 2001 Anders Carlsson <andersca@gnu.org>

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

   Authors: John Sullivan <sullivan@eazel.com>
            Anders Carlsson <andersca@gnu.org>
            GTK4 port: Nexaris Desktop Team
*/

#include <config.h>

#include "fm-list-view.h"
#include "fm-list-model.h"
#include "fm-directory-view.h"
#include "../caja-application.h"
#include "caja-file-operations.h"
#include "caja-marshal.h"
#include "../caja-window.h"
#include "../caja-window-slot.h"
#include "caja-file.h"
#include "eel/eel-background.h"
#include "eel/eel-gtk-extensions.h"
#include "eel/eel-string.h"
#include "eel/eel-vfs-extensions.h"
#include <gio/gio.h>
#include <glib/gi18n.h>
#include <gdk/gdk.h>
#include <gtk/gtk.h>
#include "caja-gtk4-compat.h"
#include <libcaja-private/caja-icon-dnd.h>
#include <libcaja-private/caja-icon-container.h>
#include <libcaja-private/caja-directory.h>
#include <libcaja-private/caja-file.h>
#include <libcaja-private/caja-icon-info.h>

#include <string.h>

#define FM_LIST_VIEW_GET_PRIVATE(obj) \
  (G_TYPE_INSTANCE_GET_PRIVATE ((obj), FM_TYPE_LIST_VIEW, FMListViewDetails))

#define COLUMN_NAME 0
#define COLUMN_SIZE 1
#define COLUMN_TYPE 2
#define COLUMN_MODIFIED 3
#define COLUMN_OWNER 4
#define COLUMN_GROUP 5
#define COLUMN_PERMISSIONS 6
#define COLUMN_MIME_TYPE 7
#define COLUMN_WHERE 8
#define COLUMN_OCTAL_PERMISSIONS 9
#define NUM_COLUMNS 10

struct FMListViewDetails
{
  GtkWidget *column_view;
  GtkWidget *header_controller;
  GtkSelectionModel *selection_model;
  GtkSingleSelection *single_selection;
  GListModel *sort_model;
  GtkTreeListModel *tree_list_model;
  FMListModel *list_model;

  GtkColumnViewColumn *name_column;
  GtkColumnViewColumn *size_column;
  GtkColumnViewColumn *type_column;
  GtkColumnViewColumn *modified_column;
  GtkColumnViewColumn *owner_column;
  GtkColumnViewColumn *group_column;
  GtkColumnViewColumn *permissions_column;
  GtkColumnViewColumn *mime_type_column;
  GtkColumnViewColumn *where_column;
  GtkColumnViewColumn *octal_permissions_column;

  GtkDragSource *drag_source;
  GtkDropTarget *drop_target;

  gboolean loading;
  gboolean show_hidden_files;
  gboolean directories_first;
  gboolean use_manual_layout;
  gboolean is_editable;
  gboolean click_policy_single;

  gint sort_column_id;
  GtkSortType sort_order;

  CajaDirectory *directory;

  gulong directory_changed_id;
  gulong directory_file_added_id;
  gulong directory_file_removed_id;
  gulong directory_file_changed_id;

  GtkWidget *popup_menu;
  GtkWidget *new_folder_menu_item;
  GtkWidget *new_file_menu_item;
  GtkWidget *cut_menu_item;
  GtkWidget *copy_menu_item;
  GtkWidget *paste_menu_item;
  GtkWidget *select_all_menu_item;
  GtkWidget *invert_selection_menu_item;
  GtkWidget *properties_menu_item;
  GtkWidget *open_menu_item;
  GtkWidget *open_with_menu_item;
  GtkWidget *trash_menu_item;
  GtkWidget *delete_menu_item;
  GtkWidget *rename_menu_item;
  GtkWidget *make_link_menu_item;

  GList *pending_files;
  GList *pending_renames;
  gboolean batching_selection;
};

enum
{
  PROP_0,
  PROP_DIRECTORY,
  PROP_SHOW_HIDDEN_FILES,
  PROP_DIRECTORIES_FIRST,
  PROP_USE_MANUAL_LAYOUT,
  PROP_IS_EDITABLE,
  PROP_CLICK_POLICY_SINGLE,
  PROP_ZOOM_LEVEL
};

enum
{
  SIGNAL_CLEAR,
  SIGNAL_BEGIN_FILE_CHANGES,
  SIGNAL_ADD_FILE,
  SIGNAL_REMOVE_FILE,
  SIGNAL_FILE_CHANGED,
  SIGNAL_END_FILE_CHANGES,
  SIGNAL_FLUSH_ADDED_FILES,
  SIGNAL_BEGIN_LOADING,
  SIGNAL_END_LOADING,
  SIGNAL_LOAD_ERROR,
  SIGNAL_LAST
};

static guint signals[SIGNAL_LAST] = { 0 };

static void fm_list_view_directory_view_iface_init (FMDirectoryViewIface *iface);
static void fm_list_view_drag_source_iface_init (CajaDragSourceIface *iface);
static void fm_list_view_drag_dest_iface_init (CajaDragDestIface *iface);

G_DEFINE_TYPE_WITH_CODE (FMListView, fm_list_view, GTK_TYPE_WIDGET,
                         G_IMPLEMENT_INTERFACE (FM_TYPE_DIRECTORY_VIEW,
                                                fm_list_view_directory_view_iface_init)
                         G_IMPLEMENT_INTERFACE (CAJA_TYPE_DRAG_SOURCE,
                                                fm_list_view_drag_source_iface_init)
                         G_IMPLEMENT_INTERFACE (CAJA_TYPE_DRAG_DEST,
                                                fm_list_view_drag_dest_iface_init))

static void
fm_list_view_finalize (GObject *object)
{
  FMListView *list_view = FM_LIST_VIEW (object);
  FMListViewDetails *details = list_view->details;

  if (details->directory)
    {
      g_signal_handler_disconnect (details->directory, details->directory_changed_id);
      g_signal_handler_disconnect (details->directory, details->directory_file_added_id);
      g_signal_handler_disconnect (details->directory, details->directory_file_removed_id);
      g_signal_handler_disconnect (details->directory, details->directory_file_changed_id);
      g_object_unref (details->directory);
    }

  g_clear_object (&details->column_view);
  g_clear_object (&details->selection_model);
  g_clear_object (&details->single_selection);
  g_clear_object (&details->sort_model);
  g_clear_object (&details->tree_list_model);
  g_clear_object (&details->list_model);
  g_clear_object (&details->drag_source);
  g_clear_object (&details->drop_target);
  g_clear_object (&details->popup_menu);

  g_list_free_full (details->pending_files, g_object_unref);
  g_list_free_full (details->pending_renames, g_object_unref);

  G_OBJECT_CLASS (fm_list_view_parent_class)->finalize (object);
}

static void
fm_list_view_get_property (GObject *object,
                           guint prop_id,
                           GValue *value,
                           GParamSpec *pspec)
{
  FMListView *list_view = FM_LIST_VIEW (object);
  FMListViewDetails *details = list_view->details;

  switch (prop_id)
    {
    case PROP_DIRECTORY:
      g_value_set_object (value, details->directory);
      break;
    case PROP_SHOW_HIDDEN_FILES:
      g_value_set_boolean (value, details->show_hidden_files);
      break;
    case PROP_DIRECTORIES_FIRST:
      g_value_set_boolean (value, details->directories_first);
      break;
    case PROP_USE_MANUAL_LAYOUT:
      g_value_set_boolean (value, details->use_manual_layout);
      break;
    case PROP_IS_EDITABLE:
      g_value_set_boolean (value, details->is_editable);
      break;
    case PROP_CLICK_POLICY_SINGLE:
      g_value_set_boolean (value, details->click_policy_single);
      break;
    case PROP_ZOOM_LEVEL:
      g_value_set_int (value, 0);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
fm_list_view_set_property (GObject *object,
                           guint prop_id,
                           const GValue *value,
                           GParamSpec *pspec)
{
  FMListView *list_view = FM_LIST_VIEW (object);
  FMListViewDetails *details = list_view->details;

  switch (prop_id)
    {
    case PROP_DIRECTORY:
      if (details->directory)
        {
          g_signal_handler_disconnect (details->directory, details->directory_changed_id);
          g_signal_handler_disconnect (details->directory, details->directory_file_added_id);
          g_signal_handler_disconnect (details->directory, details->directory_file_removed_id);
          g_signal_handler_disconnect (details->directory, details->directory_file_changed_id);
          g_object_unref (details->directory);
        }
      details->directory = g_value_dup_object (value);
      if (details->directory)
        {
          g_object_ref (details->directory);
          details->directory_changed_id = g_signal_connect (details->directory, "changed",
                                                            G_CALLBACK (fm_list_view_directory_changed_cb), list_view);
          details->directory_file_added_id = g_signal_connect (details->directory, "file-added",
                                                               G_CALLBACK (fm_list_view_file_added_cb), list_view);
          details->directory_file_removed_id = g_signal_connect (details->directory, "file-removed",
                                                                 G_CALLBACK (fm_list_view_file_removed_cb), list_view);
          details->directory_file_changed_id = g_signal_connect (details->directory, "file-changed",
                                                                 G_CALLBACK (fm_list_view_file_changed_cb), list_view);
        }
      break;
    case PROP_SHOW_HIDDEN_FILES:
      details->show_hidden_files = g_value_get_boolean (value);
      if (details->list_model)
        fm_list_model_set_show_hidden (details->list_model, details->show_hidden_files);
      break;
    case PROP_DIRECTORIES_FIRST:
      details->directories_first = g_value_get_boolean (value);
      if (details->list_model)
        fm_list_model_set_directories_first (details->list_model, details->directories_first);
      break;
    case PROP_USE_MANUAL_LAYOUT:
      details->use_manual_layout = g_value_get_boolean (value);
      break;
    case PROP_IS_EDITABLE:
      details->is_editable = g_value_get_boolean (value);
      break;
    case PROP_CLICK_POLICY_SINGLE:
      details->click_policy_single = g_value_get_boolean (value);
      break;
    case PROP_ZOOM_LEVEL:
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
    }
}

static void
fm_list_view_class_init (FMListViewClass *klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

  gobject_class->finalize = fm_list_view_finalize;
  gobject_class->get_property = fm_list_view_get_property;
  gobject_class->set_property = fm_list_view_set_property;

  g_object_class_install_property (gobject_class, PROP_DIRECTORY,
                                   g_param_spec_object ("directory", "Directory",
                                                        "The directory being viewed",
                                                        CAJA_TYPE_DIRECTORY,
                                                        G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
  g_object_class_install_property (gobject_class, PROP_SHOW_HIDDEN_FILES,
                                   g_param_spec_boolean ("show-hidden-files", "Show Hidden Files",
                                                         "Whether to show hidden files",
                                                         FALSE,
                                                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
  g_object_class_install_property (gobject_class, PROP_DIRECTORIES_FIRST,
                                   g_param_spec_boolean ("directories-first", "Directories First",
                                                         "Whether to show directories first",
                                                         TRUE,
                                                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
  g_object_class_install_property (gobject_class, PROP_USE_MANUAL_LAYOUT,
                                   g_param_spec_boolean ("use-manual-layout", "Use Manual Layout",
                                                         "Whether to use manual layout",
                                                         FALSE,
                                                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
  g_object_class_install_property (gobject_class, PROP_IS_EDITABLE,
                                   g_param_spec_boolean ("is-editable", "Is Editable",
                                                         "Whether the view is editable",
                                                         TRUE,
                                                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
  g_object_class_install_property (gobject_class, PROP_CLICK_POLICY_SINGLE,
                                   g_param_spec_boolean ("click-policy-single", "Click Policy Single",
                                                         "Whether single click policy is used",
                                                         FALSE,
                                                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
  g_object_class_install_property (gobject_class, PROP_ZOOM_LEVEL,
                                   g_param_spec_int ("zoom-level", "Zoom Level",
                                                     "The zoom level",
                                                     -1, 10, 0,
                                                     G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

  g_type_class_add_private (klass, sizeof (FMListViewDetails));

  signals[SIGNAL_CLEAR] = g_signal_new ("clear",
                                        G_TYPE_FROM_CLASS (klass),
                                        G_SIGNAL_RUN_LAST,
                                        G_STRUCT_OFFSET (FMListViewClass, clear),
                                        NULL, NULL, NULL,
                                        G_TYPE_NONE, 0);

  signals[SIGNAL_BEGIN_FILE_CHANGES] = g_signal_new ("begin-file-changes",
                                                     G_TYPE_FROM_CLASS (klass),
                                                     G_SIGNAL_RUN_LAST,
                                                     G_STRUCT_OFFSET (FMListViewClass, begin_file_changes),
                                                     NULL, NULL, NULL,
                                                     G_TYPE_NONE, 0);

  signals[SIGNAL_ADD_FILE] = g_signal_new ("add-file",
                                           G_TYPE_FROM_CLASS (klass),
                                           G_SIGNAL_RUN_LAST,
                                           G_STRUCT_OFFSET (FMListViewClass, add_file),
                                           NULL, NULL, NULL,
                                           G_TYPE_NONE, 2,
                                           CAJA_TYPE_FILE,
                                           CAJA_TYPE_DIRECTORY);

  signals[SIGNAL_REMOVE_FILE] = g_signal_new ("remove-file",
                                              G_TYPE_FROM_CLASS (klass),
                                              G_SIGNAL_RUN_LAST,
                                              G_STRUCT_OFFSET (FMListViewClass, remove_file),
                                              NULL, NULL, NULL,
                                              G_TYPE_NONE, 2,
                                              CAJA_TYPE_FILE,
                                              CAJA_TYPE_DIRECTORY);

  signals[SIGNAL_FILE_CHANGED] = g_signal_new ("file-changed",
                                               G_TYPE_FROM_CLASS (klass),
                                               G_SIGNAL_RUN_LAST,
                                               G_STRUCT_OFFSET (FMListViewClass, file_changed),
                                               NULL, NULL, NULL,
                                               G_TYPE_NONE, 2,
                                               CAJA_TYPE_FILE,
                                               CAJA_TYPE_DIRECTORY);

  signals[SIGNAL_END_FILE_CHANGES] = g_signal_new ("end-file-changes",
                                                   G_TYPE_FROM_CLASS (klass),
                                                   G_SIGNAL_RUN_LAST,
                                                   G_STRUCT_OFFSET (FMListViewClass, end_file_changes),
                                                   NULL, NULL, NULL,
                                                   G_TYPE_NONE, 0);

  signals[SIGNAL_FLUSH_ADDED_FILES] = g_signal_new ("flush-added-files",
                                                    G_TYPE_FROM_CLASS (klass),
                                                    G_SIGNAL_RUN_LAST,
                                                    G_STRUCT_OFFSET (FMListViewClass, flush_added_files),
                                                    NULL, NULL, NULL,
                                                    G_TYPE_NONE, 0);

  signals[SIGNAL_BEGIN_LOADING] = g_signal_new ("begin-loading",
                                                G_TYPE_FROM_CLASS (klass),
                                                G_SIGNAL_RUN_LAST,
                                                G_STRUCT_OFFSET (FMListViewClass, begin_loading),
                                                NULL, NULL, NULL,
                                                G_TYPE_NONE, 0);

  signals[SIGNAL_END_LOADING] = g_signal_new ("end-loading",
                                              G_TYPE_FROM_CLASS (klass),
                                              G_SIGNAL_RUN_LAST,
                                              G_STRUCT_OFFSET (FMListViewClass, end_loading),
                                              NULL, NULL, NULL,
                                              G_TYPE_NONE, 1,
                                              G_TYPE_BOOLEAN);

  signals[SIGNAL_LOAD_ERROR] = g_signal_new ("load-error",
                                             G_TYPE_FROM_CLASS (klass),
                                             G_SIGNAL_RUN_LAST,
                                             G_STRUCT_OFFSET (FMListViewClass, load_error),
                                             NULL, NULL, NULL,
                                             G_TYPE_NONE, 1,
                                             G_TYPE_ERROR);

  gtk_widget_class_set_layout_manager_type (widget_class, GTK_TYPE_BOX_LAYOUT);
  gtk_widget_class_set_css_name (widget_class, "fm-list-view");
}

static void
fm_list_view_init (FMListView *list_view)
{
  FMListViewDetails *details = FM_LIST_VIEW_GET_PRIVATE (list_view);
  list_view->details = details;

  details->list_model = fm_list_model_new ();
  details->tree_list_model = gtk_tree_list_model_new (G_LIST_MODEL (details->list_model),
                                                      FALSE,
                                                      FALSE,
                                                      NULL);
  details->sort_model = G_LIST_MODEL (gtk_sort_list_model_new (G_LIST_MODEL (details->tree_list_model), NULL));

  details->single_selection = GTK_SINGLE_SELECTION (gtk_single_selection_new (G_LIST_MODEL (details->sort_model)));
  details->selection_model = GTK_SELECTION_MODEL (details->single_selection);

  details->column_view = gtk_column_view_new (GTK_SELECTION_MODEL (details->single_selection));
  gtk_column_view_set_show_row_separators (GTK_COLUMN_VIEW (details->column_view), TRUE);
  gtk_column_view_set_show_column_separators (GTK_COLUMN_VIEW (details->column_view), TRUE);

  details->drag_source = gtk_drag_source_new ();
  gtk_drag_source_set_content (details->drag_source, gdk_content_formats_new_for_gtype (CAJA_TYPE_FILE));

  details->drop_target = gtk_drop_target_new (gdk_content_formats_new_for_gtype (CAJA_TYPE_FILE), GDK_ACTION_COPY | GDK_ACTION_MOVE | GDK_ACTION_LINK);
  gtk_drop_target_set_gtypes (details->drop_target, CAJA_TYPE_FILE, G_TYPE_INVALID);

  g_signal_connect (details->drag_source, "prepare", G_CALLBACK (fm_list_view_drag_prepare_cb), list_view);
  g_signal_connect (details->drag_source, "drag-begin", G_CALLBACK (fm_list_view_drag_begin_cb), list_view);
  g_signal_connect (details->drag_source, "drag-end", G_CALLBACK (fm_list_view_drag_end_cb), list_view);
  g_signal_connect (details->drop_target, "drop", G_CALLBACK (fm_list_view_drop_cb), list_view);

  gtk_widget_add_controller (GTK_WIDGET (details->column_view), GTK_EVENT_CONTROLLER (details->drag_source));
  gtk_widget_add_controller (GTK_WIDGET (details->column_view), GTK_EVENT_CONTROLLER (details->drop_target));

  fm_list_view_setup_columns (list_view);

  gtk_widget_set_parent (details->column_view, GTK_WIDGET (list_view));

  details->loading = FALSE;
  details->show_hidden_files = FALSE;
  details->directories_first = TRUE;
  details->use_manual_layout = FALSE;
  details->is_editable = TRUE;
  details->click_policy_single = FALSE;
  details->sort_column_id = COLUMN_NAME;
  details->sort_order = GTK_SORT_ASCENDING;
  details->directory = NULL;
  details->batching_selection = FALSE;
  details->pending_files = NULL;
  details->pending_renames = NULL;

  details->directory_changed_id = 0;
  details->directory_file_added_id = 0;
  details->directory_file_removed_id = 0;
  details->directory_file_changed_id = 0;
}

static void
fm_list_view_setup_columns (FMListView *list_view)
{
  FMListViewDetails *details = list_view->details;
  GtkColumnView *column_view = GTK_COLUMN_VIEW (details->column_view);

  details->name_column = gtk_column_view_column_new (_("Name"),
                                                     gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->name_column),
                    "setup", G_CALLBACK (fm_list_view_name_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->name_column),
                    "bind", G_CALLBACK (fm_list_view_name_column_bind_cb), list_view);

  details->size_column = gtk_column_view_column_new (_("Size"),
                                                     gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->size_column),
                    "setup", G_CALLBACK (fm_list_view_size_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->size_column),
                    "bind", G_CALLBACK (fm_list_view_size_column_bind_cb), list_view);

  details->type_column = gtk_column_view_column_new (_("Type"),
                                                     gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->type_column),
                    "setup", G_CALLBACK (fm_list_view_type_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->type_column),
                    "bind", G_CALLBACK (fm_list_view_type_column_bind_cb), list_view);

  details->modified_column = gtk_column_view_column_new (_("Modified"),
                                                         gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->modified_column),
                    "setup", G_CALLBACK (fm_list_view_modified_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->modified_column),
                    "bind", G_CALLBACK (fm_list_view_modified_column_bind_cb), list_view);

  details->owner_column = gtk_column_view_column_new (_("Owner"),
                                                      gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->owner_column),
                    "setup", G_CALLBACK (fm_list_view_owner_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->owner_column),
                    "bind", G_CALLBACK (fm_list_view_owner_column_bind_cb), list_view);

  details->group_column = gtk_column_view_column_new (_("Group"),
                                                      gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->group_column),
                    "setup", G_CALLBACK (fm_list_view_group_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->group_column),
                    "bind", G_CALLBACK (fm_list_view_group_column_bind_cb), list_view);

  details->permissions_column = gtk_column_view_column_new (_("Permissions"),
                                                            gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->permissions_column),
                    "setup", G_CALLBACK (fm_list_view_permissions_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->permissions_column),
                    "bind", G_CALLBACK (fm_list_view_permissions_column_bind_cb), list_view);

  details->mime_type_column = gtk_column_view_column_new (_("MIME Type"),
                                                          gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->mime_type_column),
                    "setup", G_CALLBACK (fm_list_view_mime_type_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->mime_type_column),
                    "bind", G_CALLBACK (fm_list_view_mime_type_column_bind_cb), list_view);

  details->where_column = gtk_column_view_column_new (_("Location"),
                                                      gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->where_column),
                    "setup", G_CALLBACK (fm_list_view_where_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->where_column),
                    "bind", G_CALLBACK (fm_list_view_where_column_bind_cb), list_view);

  details->octal_permissions_column = gtk_column_view_column_new (_("Octal Permissions"),
                                                                  gtk_signal_list_item_factory_new ());
  g_signal_connect (gtk_column_view_column_get_factory (details->octal_permissions_column),
                    "setup", G_CALLBACK (fm_list_view_octal_permissions_column_setup_cb), list_view);
  g_signal_connect (gtk_column_view_column_get_factory (details->octal_permissions_column),
                    "bind", G_CALLBACK (fm_list_view_octal_permissions_column_bind_cb), list_view);

  gtk_column_view_append_column (column_view, details->name_column);
  gtk_column_view_append_column (column_view, details->size_column);
  gtk_column_view_append_column (column_view, details->type_column);
  gtk_column_view_append_column (column_view, details->modified_column);
  gtk_column_view_append_column (column_view, details->owner_column);
  gtk_column_view_append_column (column_view, details->group_column);
  gtk_column_view_append_column (column_view, details->permissions_column);
  gtk_column_view_append_column (column_view, details->mime_type_column);
  gtk_column_view_append_column (column_view, details->where_column);
  gtk_column_view_append_column (column_view, details->octal_permissions_column);

  gtk_column_view_column_set_resizable (details->name_column, TRUE);
  gtk_column_view_column_set_expand (details->name_column, TRUE);
  gtk_column_view_column_set_fixed_width (details->size_column, 100);
  gtk_column_view_column_set_fixed_width (details->type_column, 150);
  gtk_column_view_column_set_fixed_width (details->modified_column, 150);
  gtk_column_view_column_set_fixed_width (details->owner_column, 100);
  gtk_column_view_column_set_fixed_width (details->group_column, 100);
  gtk_column_view_column_set_fixed_width (details->permissions_column, 120);
  gtk_column_view_column_set_fixed_width (details->mime_type_column, 150);
  gtk_column_view_column_set_fixed_width (details->where_column, 150);
  gtk_column_view_column_set_fixed_width (details->octal_permissions_column, 120);

  GtkSortListModel *sort_model = GTK_SORT_LIST_MODEL (details->sort_model);
  GtkColumnViewSorter *sorter = gtk_column_view_get_sorter (column_view);
  gtk_sort_list_model_set_sorter (sort_model, GTK_SORTER (sorter));
  gtk_column_view_set_sorter (column_view, GTK_SORTER (gtk_column_view_sorter_new ()));

  GtkColumnViewColumn *columns[] = {
    details->name_column,
    details->size_column,
    details->type_column,
    details->modified_column,
    details->owner_column,
    details->group_column,
    details->permissions_column,
    details->mime_type_column,
    details->where_column,
    details->octal_permissions_column,
    NULL
  };

  for (int i = 0; columns[i]; i++)
    {
      gtk_column_view_column_set_sorter (columns[i], GTK_SORTER (gtk_string_sorter_new (NULL)));
    }
}

static void
fm_list_view_name_column_setup_cb (GtkSignalListItemFactory *factory,
                                   GtkListItem *list_item,
                                   gpointer user_data)
{
  GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *image = gtk_image_new ();
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_box_append (GTK_BOX (box), image);
  gtk_box_append (GTK_BOX (box), label);
  gtk_list_item_set_child (list_item, box);
}

static void
fm_list_view_name_column_bind_cb (GtkSignalListItemFactory *factory,
                                   GtkListItem *list_item,
                                   gpointer user_data)
{
  FMListView *list_view = FM_LIST_VIEW (user_data);
  GtkWidget *box = gtk_list_item_get_child (list_item);
  GtkWidget *image = gtk_widget_get_first_child (box);
  GtkWidget *label = gtk_widget_get_next_sibling (image);
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;

  if (file)
    {
      CajaIconInfo *icon_info = caja_file_get_icon (file, CAJA_ICON_SIZE_STANDARD, 1, 0);
      if (icon_info)
        {
          GdkPixbuf *pixbuf = caja_icon_info_get_pixbuf (icon_info);
          if (pixbuf)
            {
              GdkTexture *texture = gdk_texture_new_for_pixbuf (pixbuf);
              if (texture)
                {
                  gtk_image_set_from_paintable (GTK_IMAGE (image), GDK_PAINTABLE (texture));
                  g_object_unref (texture);
                }
              else
                {
                  gtk_image_clear (GTK_IMAGE (image));
                }
            }
          else
            {
              gtk_image_clear (GTK_IMAGE (image));
            }
          g_object_unref (icon_info);
        }
      else
        {
          gtk_image_clear (GTK_IMAGE (image));
        }
    }
  else
    {
      gtk_image_clear (GTK_IMAGE (image));
    }

  if (file)
    {
      const char *name = caja_file_get_name (file);
      gtk_label_set_text (GTK_LABEL (label), name);
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static void
fm_list_view_size_column_setup_cb (GtkSignalListItemFactory *factory,
                                   GtkListItem *list_item,
                                   gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 1.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_size_column_bind_cb (GtkSignalListItemFactory *factory,
                                  GtkListItem *list_item,
                                  gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file && caja_file_is_regular_file (file))
    {
      goffset size = caja_file_get_size (file);
      char *size_str = g_format_size (size);
      gtk_label_set_text (GTK_LABEL (label), size_str);
      g_free (size_str);
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "--");
    }
}

static void
fm_list_view_type_column_setup_cb (GtkSignalListItemFactory *factory,
                                   GtkListItem *list_item,
                                   gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_type_column_bind_cb (GtkSignalListItemFactory *factory,
                                  GtkListItem *list_item,
                                  gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file)
    {
      const char *type = caja_file_get_type_as_string (file);
      gtk_label_set_text (GTK_LABEL (label), type);
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static void
fm_list_view_modified_column_setup_cb (GtkSignalListItemFactory *factory,
                                       GtkListItem *list_item,
                                       gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_modified_column_bind_cb (GtkSignalListItemFactory *factory,
                                      GtkListItem *list_item,
                                      gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file)
    {
      GDateTime *mtime = caja_file_get_modification_time (file);
      if (mtime)
        {
          char *str = g_date_time_format (mtime, "%c");
          gtk_label_set_text (GTK_LABEL (label), str);
          g_free (str);
          g_date_time_unref (mtime);
        }
      else
        {
          gtk_label_set_text (GTK_LABEL (label), "");
        }
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static void
fm_list_view_owner_column_setup_cb (GtkSignalListItemFactory *factory,
                                    GtkListItem *list_item,
                                    gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_owner_column_bind_cb (GtkSignalListItemFactory *factory,
                                   GtkListItem *list_item,
                                   gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file)
    {
      const char *owner = caja_file_get_owner (file);
      gtk_label_set_text (GTK_LABEL (label), owner ? owner : "");
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static void
fm_list_view_group_column_setup_cb (GtkSignalListItemFactory *factory,
                                    GtkListItem *list_item,
                                    gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_group_column_bind_cb (GtkSignalListItemFactory *factory,
                                   GtkListItem *list_item,
                                   gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file)
    {
      const char *group = caja_file_get_group (file);
      gtk_label_set_text (GTK_LABEL (label), group ? group : "");
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static void
fm_list_view_permissions_column_setup_cb (GtkSignalListItemFactory *factory,
                                          GtkListItem *list_item,
                                          gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_permissions_column_bind_cb (GtkSignalListItemFactory *factory,
                                         GtkListItem *list_item,
                                         gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file)
    {
      const char *perms = caja_file_get_permissions_as_string (file);
      gtk_label_set_text (GTK_LABEL (label), perms ? perms : "");
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static void
fm_list_view_mime_type_column_setup_cb (GtkSignalListItemFactory *factory,
                                        GtkListItem *list_item,
                                        gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_mime_type_column_bind_cb (GtkSignalListItemFactory *factory,
                                       GtkListItem *list_item,
                                       gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file)
    {
      const char *mime_type = caja_file_get_mime_type (file);
      gtk_label_set_text (GTK_LABEL (label), mime_type ? mime_type : "");
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static void
fm_list_view_where_column_setup_cb (GtkSignalListItemFactory *factory,
                                    GtkListItem *list_item,
                                    gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_where_column_bind_cb (GtkSignalListItemFactory *factory,
                                   GtkListItem *list_item,
                                   gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file)
    {
      const char *uri = caja_file_get_uri (file);
      char *parent_uri = g_path_get_dirname (uri);
      gtk_label_set_text (GTK_LABEL (label), parent_uri);
      g_free (parent_uri);
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static void
fm_list_view_octal_permissions_column_setup_cb (GtkSignalListItemFactory *factory,
                                                GtkListItem *list_item,
                                                gpointer user_data)
{
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_list_item_set_child (list_item, label);
}

static void
fm_list_view_octal_permissions_column_bind_cb (GtkSignalListItemFactory *factory,
                                               GtkListItem *list_item,
                                               gpointer user_data)
{
  CajaFile *file = GTK_LIST_ITEM (list_item)->item;
  GtkWidget *label = gtk_list_item_get_child (list_item);

  if (file)
    {
      mode_t mode = caja_file_get_mode (file);
      char *str = g_strdup_printf ("%04o", mode & 07777);
      gtk_label_set_text (GTK_LABEL (label), str);
      g_free (str);
    }
  else
    {
      gtk_label_set_text (GTK_LABEL (label), "");
    }
}

static GdkContentProvider *
fm_list_view_drag_prepare_cb (GtkDragSource *source,
                              double x, double y,
                              gpointer user_data)
{
  FMListView *list_view = FM_LIST_VIEW (user_data);
  FMListViewDetails *details = list_view->details;
  GtkSelectionModel *selection = details->selection_model;
  guint n_selected = gtk_selection_model_get_n_selected (selection);

  if (n_selected == 0)
    return NULL;

  GPtrArray *files = g_ptr_array_new_with_free_func (g_object_unref);
  for (guint i = 0; i < n_selected; i++)
    {
      guint pos = gtk_selection_model_get_selected (selection, i);
      CajaFile *file = g_list_model_get_item (G_LIST_MODEL (details->sort_model), pos);
      if (file)
        g_ptr_array_add (files, file);
    }

  if (files->len == 0)
    {
      g_ptr_array_unref (files);
      return NULL;
    }

  return gdk_content_provider_new_for_value (g_value_init (&files, G_TYPE_PTR_ARRAY));
}

static void
fm_list_view_drag_begin_cb (GtkDragSource *source,
                            GdkDrag *drag,
                            gpointer user_data)
{
}

static void
fm_list_view_drag_end_cb (GtkDragSource *source,
                          GdkDrag *drag,
                          gboolean success,
                          gpointer user_data)
{
}

static gboolean
fm_list_view_drop_cb (GtkDropTarget *target,
                      const GValue *value,
                      double x, double y,
                      gpointer user_data)
{
  return FALSE;
}

static void
fm_list_view_directory_changed_cb (CajaDirectory *directory,
                                   gpointer user_data)
{
  FMListView *list_view = FM_LIST_VIEW (user_data);
  FMListViewDetails *details = list_view->details;

  if (details->loading)
    return;

  fm_list_model_clear (details->list_model);
  fm_directory_view_begin_loading (FMDIRECTORY_VIEW (list_view));
  details->loading = TRUE;
}

static void
fm_list_view_file_added_cb (CajaDirectory *directory,
                            CajaFile *file,
                            gpointer user_data)
{
  FMListView *list_view = FM_LIST_VIEW (user_data);
  FMListViewDetails *details = list_view->details;

  if (!fm_directory_view_should_show_file (FMDIRECTORY_VIEW (list_view), file))
    return;

  fm_list_model_add_file (details->list_model, file);
}

static void
fm_list_view_file_removed_cb (CajaDirectory *directory,
                              CajaFile *file,
                              gpointer user_data)
{
  FMListView *list_view = FM_LIST_VIEW (user_data);
  FMListViewDetails *details = list_view->details;

  fm_list_model_remove_file (details->list_model, file);
}

static void
fm_list_view_file_changed_cb (CajaDirectory *directory,
                              CajaFile *file,
                              gpointer user_data)
{
  FMListView *list_view = FM_LIST_VIEW (user_data);
  FMListViewDetails *details = list_view->details;

  fm_list_model_file_changed (details->list_model, file);
}

static void
fm_list_view_clear (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  fm_list_model_clear (details->list_model);
}

static void
fm_list_view_begin_file_changes (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  details->pending_files = NULL;
}

static void
fm_list_view_add_file (FMDirectoryView *view,
                       CajaFile *file,
                       CajaDirectory *directory)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  if (!fm_directory_view_should_show_file (view, file))
    return;

  if (details->batching_selection)
    {
      details->pending_files = g_list_prepend (details->pending_files, g_object_ref (file));
    }
  else
    {
      fm_list_model_add_file (details->list_model, file);
    }
}

static void
fm_list_view_remove_file (FMDirectoryView *view,
                          CajaFile *file,
                          CajaDirectory *directory)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  fm_list_model_remove_file (details->list_model, file);
}

static void
fm_list_view_file_changed (FMDirectoryView *view,
                           CajaFile *file,
                           CajaDirectory *directory)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  fm_list_model_file_changed (details->list_model, file);
}

static void
fm_list_view_end_file_changes (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  if (details->pending_files)
    {
      for (GList *l = details->pending_files; l; l = l->next)
        {
          fm_list_model_add_file (details->list_model, CAJA_FILE (l->data));
        }
      g_list_free_full (details->pending_files, g_object_unref);
      details->pending_files = NULL;
    }
}

static void
fm_list_view_flush_added_files (FMDirectoryView *view)
{
}

static void
fm_list_view_begin_loading (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  details->loading = TRUE;
}

static void
fm_list_view_end_loading (FMDirectoryView *view,
                          gboolean all_files_seen)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  details->loading = FALSE;
}

static void
fm_list_view_load_error (FMDirectoryView *view,
                         GError *error)
{
}

static void
fm_list_view_reset_to_defaults (FMDirectoryView *view)
{
}

static GList *
fm_list_view_get_selection (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;
  GtkSelectionModel *selection = details->selection_model;
  guint n_selected = gtk_selection_model_get_n_selected (selection);
  GList *result = NULL;

  for (guint i = 0; i < n_selected; i++)
    {
      guint pos = gtk_selection_model_get_selected (selection, i);
      CajaFile *file = g_list_model_get_item (G_LIST_MODEL (details->sort_model), pos);
      if (file)
        result = g_list_prepend (result, file);
    }

  return g_list_reverse (result);
}

static GList *
fm_list_view_get_selection_for_file_transfer (FMDirectoryView *view)
{
  return fm_list_view_get_selection (view);
}

static void
fm_list_view_select_all (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;
  guint n_items = g_list_model_get_n_items (G_LIST_MODEL (details->sort_model));

  if (n_items > 0)
    {
      GtkBitset *bitset = gtk_bitset_new_full (0, n_items);
      gtk_bitset_set_range (bitset, 0, n_items, TRUE);
      gtk_selection_model_select (details->selection_model, GTK_SELECTION_MODEL (gtk_single_selection_new (G_LIST_MODEL (details->sort_model))));
      gtk_bitset_unref (bitset);
    }
}

static void
fm_list_view_set_selection (FMDirectoryView *view,
                            GList *selection)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  if (!selection)
    {
      gtk_selection_model_unselect_all (details->selection_model);
      return;
    }

  for (GList *l = selection; l; l = l->next)
    {
      CajaFile *file = CAJA_FILE (l->data);
      guint n_items = g_list_model_get_n_items (G_LIST_MODEL (details->sort_model));
      for (guint i = 0; i < n_items; i++)
        {
          CajaFile *item = g_list_model_get_item (G_LIST_MODEL (details->sort_model), i);
          if (item && caja_file_equal (item, file))
            {
              gtk_single_selection_set_selected (details->single_selection, i);
              g_object_unref (item);
              break;
            }
          if (item)
            g_object_unref (item);
        }
    }
}

static void
fm_list_view_invert_selection (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;
  guint n_items = g_list_model_get_n_items (G_LIST_MODEL (details->sort_model));

  for (guint i = 0; i < n_items; i++)
    {
      gboolean selected = gtk_selection_model_is_selected (details->selection_model, i);
      if (selected)
        gtk_single_selection_set_selected (details->single_selection, GTK_INVALID_LIST_POSITION);
      else
        gtk_single_selection_set_selected (details->single_selection, i);
    }
}

static GArray *
fm_list_view_get_selected_icon_locations (FMDirectoryView *view)
{
  return g_array_new (FALSE, FALSE, sizeof (GdkPoint));
}

static guint
fm_list_view_get_item_count (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  return g_list_model_get_n_items (G_LIST_MODEL (details->sort_model));
}

static void
fm_list_view_bump_zoom_level (FMDirectoryView *view,
                              int zoom_increment)
{
}

static void
fm_list_view_zoom_to_level (FMDirectoryView *view,
                            CajaZoomLevel level)
{
}

static CajaZoomLevel
fm_list_view_get_zoom_level (FMDirectoryView *view)
{
  return CAJA_ZOOM_LEVEL_STANDARD;
}

static void
fm_list_view_restore_default_zoom_level (FMDirectoryView *view)
{
}

static gboolean
fm_list_view_can_zoom_in (FMDirectoryView *view)
{
  return FALSE;
}

static gboolean
fm_list_view_can_zoom_out (FMDirectoryView *view)
{
  return FALSE;
}

static void
fm_list_view_reveal_selection (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;
  GtkSelectionModel *selection = details->selection_model;
  guint n_selected = gtk_selection_model_get_n_selected (selection);

  if (n_selected > 0)
    {
      guint pos = gtk_selection_model_get_selected (selection, 0);
      gtk_column_view_scroll_to (GTK_COLUMN_VIEW (details->column_view), pos,
                                 GTK_LIST_SCROLL_FOCUS, NULL);
    }
}

static gboolean
fm_list_view_is_empty (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  return g_list_model_get_n_items (G_LIST_MODEL (details->sort_model)) == 0;
}

static gboolean
fm_list_view_is_read_only (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  if (!details->directory)
    return TRUE;

  return caja_directory_is_read_only (details->directory);
}

static gboolean
fm_list_view_supports_creating_files (FMDirectoryView *view)
{
  return !fm_list_view_is_read_only (view);
}

static gboolean
fm_list_view_accepts_dragged_files (FMDirectoryView *view)
{
  return TRUE;
}

static gboolean
fm_list_view_can_rename_file (FMDirectoryView *view,
                              CajaFile *file)
{
  return TRUE;
}

static void
fm_list_view_start_renaming_file (FMDirectoryView *view,
                                  CajaFile *file,
                                  gboolean select_all)
{
}

static gboolean
fm_list_view_file_still_belongs (FMDirectoryView *view,
                                 CajaFile *file,
                                 CajaDirectory *directory)
{
  return TRUE;
}

static void
fm_list_view_widget_to_file_operation_position (FMDirectoryView *view,
                                                GdkPoint *position)
{
}

static void
fm_list_view_text_attribute_names_changed (FMDirectoryView *view)
{
}

static void
fm_list_view_embedded_text_policy_changed (FMDirectoryView *view)
{
}

static void
fm_list_view_image_display_policy_changed (FMDirectoryView *view)
{
}

static void
fm_list_view_click_policy_changed (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  details->click_policy_single = caja_window_get_click_policy (CAJA_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (view), CAJA_TYPE_WINDOW))) == CAJA_CLICK_POLICY_SINGLE;
}

static void
fm_list_view_sort_directories_first_changed (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  details->directories_first = fm_directory_view_should_sort_directories_first (view);
  fm_list_model_set_directories_first (details->list_model, details->directories_first);
}

static void
fm_list_view_emblems_changed (FMDirectoryView *view)
{
}

static void
fm_list_view_set_is_active (FMDirectoryView *view,
                            gboolean is_active)
{
}

static gboolean
fm_list_view_trash (FMDirectoryView *view)
{
  return FALSE;
}

static gboolean
fm_list_view_delete (FMDirectoryView *view)
{
  return FALSE;
}

static int
fm_list_view_compare_files (FMDirectoryView *view,
                            CajaFile *a,
                            CajaFile *b)
{
  return g_strcmp0 (caja_file_get_name (a), caja_file_get_name (b));
}

static char **
fm_list_view_get_emblem_names_to_exclude (FMDirectoryView *view)
{
  return NULL;
}

static gboolean
fm_list_view_supports_properties (FMDirectoryView *view)
{
  return TRUE;
}

static gboolean
fm_list_view_supports_zooming (FMDirectoryView *view)
{
  return FALSE;
}

static gboolean
fm_list_view_using_manual_layout (FMDirectoryView *view)
{
  FMListView *list_view = FM_LIST_VIEW (view);
  FMListViewDetails *details = list_view->details;

  return details->use_manual_layout;
}

static void
fm_list_view_directory_view_iface_init (FMDirectoryViewIface *iface)
{
  iface->clear = fm_list_view_clear;
  iface->begin_file_changes = fm_list_view_begin_file_changes;
  iface->add_file = fm_list_view_add_file;
  iface->remove_file = fm_list_view_remove_file;
  iface->file_changed = fm_list_view_file_changed;
  iface->end_file_changes = fm_list_view_end_file_changes;
  iface->flush_added_files = fm_list_view_flush_added_files;
  iface->begin_loading = fm_list_view_begin_loading;
  iface->end_loading = fm_list_view_end_loading;
  iface->load_error = fm_list_view_load_error;
  iface->reset_to_defaults = fm_list_view_reset_to_defaults;
  iface->get_selection = fm_list_view_get_selection;
  iface->get_selection_for_file_transfer = fm_list_view_get_selection_for_file_transfer;
  iface->select_all = fm_list_view_select_all;
  iface->set_selection = fm_list_view_set_selection;
  iface->invert_selection = fm_list_view_invert_selection;
  iface->get_selected_icon_locations = fm_list_view_get_selected_icon_locations;
  iface->get_item_count = fm_list_view_get_item_count;
  iface->bump_zoom_level = fm_list_view_bump_zoom_level;
  iface->zoom_to_level = fm_list_view_zoom_to_level;
  iface->get_zoom_level = fm_list_view_get_zoom_level;
  iface->restore_default_zoom_level = fm_list_view_restore_default_zoom_level;
  iface->can_zoom_in = fm_list_view_can_zoom_in;
  iface->can_zoom_out = fm_list_view_can_zoom_out;
  iface->reveal_selection = fm_list_view_reveal_selection;
  iface->get_background_widget = fm_directory_view_get_background_widget;
  iface->is_empty = fm_list_view_is_empty;
  iface->is_read_only = fm_list_view_is_read_only;
  iface->supports_creating_files = fm_list_view_supports_creating_files;
  iface->accepts_dragged_files = fm_list_view_accepts_dragged_files;
  iface->can_rename_file = fm_list_view_can_rename_file;
  iface->start_renaming_file = fm_list_view_start_renaming_file;
  iface->file_still_belongs = fm_list_view_file_still_belongs;
  iface->widget_to_file_operation_position = fm_list_view_widget_to_file_operation_position;
  iface->text_attribute_names_changed = fm_list_view_text_attribute_names_changed;
  iface->embedded_text_policy_changed = fm_list_view_embedded_text_policy_changed;
  iface->image_display_policy_changed = fm_list_view_image_display_policy_changed;
  iface->click_policy_changed = fm_list_view_click_policy_changed;
  iface->sort_directories_first_changed = fm_list_view_sort_directories_first_changed;
  iface->emblems_changed = fm_list_view_emblems_changed;
  iface->set_is_active = fm_list_view_set_is_active;
  iface->trash = fm_list_view_trash;
  iface->delete = fm_list_view_delete;
  iface->compare_files = fm_list_view_compare_files;
  iface->get_emblem_names_to_exclude = fm_list_view_get_emblem_names_to_exclude;
  iface->supports_properties = fm_list_view_supports_properties;
  iface->supports_zooming = fm_list_view_supports_zooming;
  iface->using_manual_layout = fm_list_view_using_manual_layout;
}

static void
fm_list_view_drag_source_iface_init (CajaDragSourceIface *iface)
{
}

static void
fm_list_view_drag_dest_iface_init (CajaDragDestIface *iface)
{
}

void
fm_list_view_register (void)
{
  g_type_class_ref (fm_list_view_get_type ());
}

GtkTreeView *
fm_list_view_get_tree_view (FMListView *list_view)
{
  return NULL;
}