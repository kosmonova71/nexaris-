/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */
/*
 * Copyright (C) 2005 Red Hat, Inc.
 *
 * Caja is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * Caja is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program; see the file COPYING.  If not,
 * write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Author: Alexander Larsson <alexl@redhat.com>
 *
 */

#include <config.h>
#include <string.h>

#include <glib/gi18n.h>
#include <gio/gio.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#include "caja-gtk4-compat.h"

#include <eel/eel-gtk-macros.h>
#include <eel/eel-glib-extensions.h>
#include <eel/eel-stock-dialogs.h>

#include <libcaja-private/caja-global-preferences.h>

#include "caja-query-editor.h"
#include "caja-src-marshal.h"
#include "caja-window-slot.h"

enum
{
        DURATION_INVALID,
        DURATION_ONE_HOUR,
        DURATION_ONE_DAY,
        DURATION_ONE_WEEK,
        DURATION_ONE_MONTH,
        DURATION_SIX_MONTHS,
        DURATION_ONE_YEAR,
};

typedef enum
{
    CAJA_QUERY_EDITOR_ROW_LOCATION,
    CAJA_QUERY_EDITOR_ROW_TYPE,
    CAJA_QUERY_EDITOR_ROW_TAGS,
    CAJA_QUERY_EDITOR_ROW_TIME_MODIFIED,
    CAJA_QUERY_EDITOR_ROW_SIZE,
    CAJA_QUERY_EDITOR_ROW_CONTAINED_TEXT,

    CAJA_QUERY_EDITOR_ROW_LAST
} CajaQueryEditorRowType;

typedef struct
{
    CajaQueryEditorRowType type;
    CajaQueryEditor *editor;
    GtkWidget *hbox;
    GtkWidget *combo;

    GtkWidget *type_widget;

    void *data;
} CajaQueryEditorRow;

typedef struct
{
    const char *name;
    GtkWidget * (*create_widgets)      (CajaQueryEditorRow *row);
    void        (*add_to_query)        (CajaQueryEditorRow *row,
                                        CajaQuery          *query);
    void        (*free_data)           (CajaQueryEditorRow *row);
    void        (*add_rows_from_query) (CajaQueryEditor *editor,
                                        CajaQuery *query);
} CajaQueryEditorRowOps;

struct CajaQueryEditorDetails
{
    gboolean is_indexed;
    GtkWidget *entry;
    gboolean change_frozen;
    guint typing_timeout_id;
    gboolean is_visible;
    GtkWidget *invisible_vbox;
    GtkWidget *visible_vbox;

    GList *rows;
    char *last_set_query_text;

    CajaSearchBar *bar;
    CajaWindowSlot *slot;
};

enum
{
    CHANGED,
    CANCEL,
    LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

static void  caja_query_editor_class_init       (CajaQueryEditorClass *class);
static void  caja_query_editor_init             (CajaQueryEditor      *editor);

static void go_search_cb (GtkButton *clicked_button, CajaQueryEditor *editor);

static void entry_activate_cb (GtkWidget *entry, CajaQueryEditor *editor);
static void entry_changed_cb  (GtkWidget *entry, CajaQueryEditor *editor);
static void caja_query_editor_changed_force (CajaQueryEditor *editor,
        gboolean             force);
static void caja_query_editor_changed (CajaQueryEditor *editor);
static CajaQueryEditorRow * caja_query_editor_add_row (CajaQueryEditor *editor,
        CajaQueryEditorRowType type);

static GtkWidget *location_row_create_widgets  (CajaQueryEditorRow *row);
static void       location_row_add_to_query    (CajaQueryEditorRow *row,
        CajaQuery          *query);
static void       location_row_free_data       (CajaQueryEditorRow *row);
static void       location_add_rows_from_query (CajaQueryEditor    *editor,
        CajaQuery          *query);

static GtkWidget *tags_row_create_widgets      (CajaQueryEditorRow *row);
static void       tags_row_add_to_query        (CajaQueryEditorRow *row,
                                                CajaQuery          *query);
static void       tags_row_free_data           (CajaQueryEditorRow *row);
static void       tags_add_rows_from_query     (CajaQueryEditor    *editor,
                                                CajaQuery          *query);

static GtkWidget *type_row_create_widgets      (CajaQueryEditorRow *row);
static void       type_row_add_to_query        (CajaQueryEditorRow *row,
        CajaQuery          *query);
static void       type_row_free_data           (CajaQueryEditorRow *row);
static void       type_add_rows_from_query     (CajaQueryEditor    *editor,
        CajaQuery          *query);
static GtkWidget   *modtime_row_create_widgets(CajaQueryEditorRow *row);
static void         modtime_row_add_to_query(CajaQueryEditorRow *row,
                                             CajaQuery *query);
static void         modtime_row_free_data(CajaQueryEditorRow *row);
static void         modtime_add_rows_from_query(CajaQueryEditor *editor,
                                                CajaQuery *query);
static GtkWidget   *size_row_create_widgets(CajaQueryEditorRow *row);
static void         size_row_add_to_query(CajaQueryEditorRow *row,
                                          CajaQuery *query);
static void         size_row_free_data(CajaQueryEditorRow *row);
static void         size_add_rows_from_query(CajaQueryEditor *editor,
                                             CajaQuery *query);

static GtkWidget   *contained_text_row_create_widgets(CajaQueryEditorRow *row);
static void         contained_text_row_add_to_query(CajaQueryEditorRow *row,
                                             CajaQuery *query);
static void         contained_text_row_free_data(CajaQueryEditorRow *row);
static void         contained_text_add_rows_from_query(CajaQueryEditor *editor,
                                                CajaQuery *query);

static CajaQueryEditorRowOps row_type[] =
{
    {
        N_("Location"),
        location_row_create_widgets,
        location_row_add_to_query,
        location_row_free_data,
        location_add_rows_from_query
    },
    {
        N_("File Type"),
        type_row_create_widgets,
        type_row_add_to_query,
        type_row_free_data,
        type_add_rows_from_query
    },
    {
        N_("Tags"),
        tags_row_create_widgets,
        tags_row_add_to_query,
        tags_row_free_data,
        tags_add_rows_from_query
    },
    {
        N_("Modification Time"),
        modtime_row_create_widgets,
        modtime_row_add_to_query,
        modtime_row_free_data,
        modtime_add_rows_from_query
    },
    {
        N_("Size"),
        size_row_create_widgets,
        size_row_add_to_query,
        size_row_free_data,
        size_add_rows_from_query
    },
    {
        N_("Contained text"),
        contained_text_row_create_widgets,
        contained_text_row_add_to_query,
        contained_text_row_free_data,
        contained_text_add_rows_from_query
    }
};

EEL_CLASS_BOILERPLATE (CajaQueryEditor,
                       caja_query_editor,
                       GTK_TYPE_BOX)

static void
caja_query_editor_finalize (GObject *object)
{
    CajaQueryEditor *editor;

    editor = CAJA_QUERY_EDITOR (object);

    g_free (editor->details);

    EEL_CALL_PARENT (G_OBJECT_CLASS, finalize, (object));
}

static void
caja_query_editor_dispose (GObject *object)
{
    CajaQueryEditor *editor;

    editor = CAJA_QUERY_EDITOR (object);

    if (editor->details->typing_timeout_id)
    {
        g_source_remove (editor->details->typing_timeout_id);
        editor->details->typing_timeout_id = 0;
    }

    if (editor->details->bar != NULL)
    {
        g_signal_handlers_disconnect_by_func (editor->details->entry,
                                              entry_activate_cb,
                                              editor);
        g_signal_handlers_disconnect_by_func (editor->details->entry,
                                              entry_changed_cb,
                                              editor);

        caja_search_bar_return_entry (editor->details->bar);
        eel_remove_weak_pointer (&editor->details->bar);
    }

    EEL_CALL_PARENT (G_OBJECT_CLASS, dispose, (object));
}

static void
caja_query_editor_class_init (CajaQueryEditorClass *class)
{
    GObjectClass *gobject_class;

    gobject_class = G_OBJECT_CLASS (class);
    gobject_class->finalize = caja_query_editor_finalize;
    gobject_class->dispose = caja_query_editor_dispose;

    signals[CHANGED] =
        g_signal_new ("changed",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaQueryEditorClass, changed),
                      NULL, NULL,
                      caja_src_marshal_VOID__OBJECT_BOOLEAN,
                      G_TYPE_NONE, 2, CAJA_TYPE_QUERY, G_TYPE_BOOLEAN);

    signals[CANCEL] =
        g_signal_new ("cancel",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
                      G_STRUCT_OFFSET (CajaQueryEditorClass, cancel),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__VOID,
                      G_TYPE_NONE, 0);
}

/* GTK4: GtkBindingSet is gone; handle Escape with a key controller. */
static gboolean
caja_query_editor_escape_key_cb (GtkEventControllerKey *controller,
                                 guint                  keyval,
                                 guint                  keycode,
                                 GdkModifierType        state,
                                 gpointer                user_data)
{
    if (keyval == GDK_KEY_Escape)
    {
        g_signal_emit (user_data, signals[CANCEL], 0);
        return TRUE;
    }

    return FALSE;
}

static void
entry_activate_cb (GtkWidget *entry, CajaQueryEditor *editor)
{
    if (editor->details->typing_timeout_id)
    {
        g_source_remove (editor->details->typing_timeout_id);
        editor->details->typing_timeout_id = 0;
    }

    caja_query_editor_changed_force (editor, TRUE);
}

static gboolean
typing_timeout_cb (gpointer user_data)
{
    CajaQueryEditor *editor;

    editor = CAJA_QUERY_EDITOR (user_data);

    caja_query_editor_changed (editor);

    editor->details->typing_timeout_id = 0;

    return FALSE;
}

#define TYPING_TIMEOUT 750

static void
entry_changed_cb (GtkWidget *entry, CajaQueryEditor *editor)
{
    if (editor->details->change_frozen)
    {
        return;
    }

    if (editor->details->typing_timeout_id)
    {
        g_source_remove (editor->details->typing_timeout_id);
    }

    editor->details->typing_timeout_id =
        g_timeout_add (TYPING_TIMEOUT,
                       typing_timeout_cb,
                       editor);
}

static void
edit_clicked (GtkButton *button, CajaQueryEditor *editor)
{
    caja_query_editor_set_visible (editor, TRUE);
    caja_query_editor_grab_focus (editor);
}

/* Location */

/* GTK4: GtkFileChooserButton was removed.  Use a GtkEntry plus a browse
 * button that opens a GtkFileChooserDialog for folder selection. */
static void
location_row_browse_response_cb (GtkDialog *dialog,
                                 gint       response_id,
                                 gpointer   user_data)
{
    CajaQueryEditorRow *row = user_data;
    GFile *file;

    if (response_id == GTK_RESPONSE_ACCEPT)
    {
        file = gtk_file_chooser_get_file (GTK_FILE_CHOOSER (dialog));
        if (file != NULL)
        {
            char *path = g_file_get_path (file);
            if (path != NULL)
            {
                gtk_editable_set_text (GTK_EDITABLE (row->type_widget), path);
                g_free (path);
            }
            g_object_unref (file);
        }

        caja_query_editor_changed (row->editor);
    }

    gtk_window_destroy (GTK_WINDOW (dialog));
}

static void
location_row_browse_cb (GtkButton          *button,
                        CajaQueryEditorRow *row)
{
    GtkWidget *dialog;
    GtkWidget *toplevel;

    dialog = gtk_file_chooser_dialog_new (_("Select folder to search in"),
                                          NULL,
                                          GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
                                          _("_Cancel"), GTK_RESPONSE_CANCEL,
                                          _("_Select"), GTK_RESPONSE_ACCEPT,
                                          NULL);

    toplevel = gtk_widget_get_toplevel (GTK_WIDGET (button));
    if (GTK_IS_WINDOW (toplevel))
        gtk_window_set_transient_for (GTK_WINDOW (dialog), GTK_WINDOW (toplevel));

    g_signal_connect (dialog, "response",
                      G_CALLBACK (location_row_browse_response_cb), row);
    gtk_window_present (GTK_WINDOW (dialog));
}

static GtkWidget *
location_row_create_widgets (CajaQueryEditorRow *row)
{
    GtkWidget *entry, *button;

    entry = gtk_entry_new ();
    gtk_entry_set_text (GTK_ENTRY (entry), g_get_home_dir ());
    gtk_widget_set_tooltip_text (entry,
                                 _("Select folder to search in"));
    gtk_widget_set_visible (entry, TRUE);

    g_signal_connect_swapped (entry, "changed",
                              G_CALLBACK (caja_query_editor_changed),
                              row->editor);

    gtk_box_pack_start (GTK_BOX (row->hbox), entry, TRUE, TRUE, 0);

    button = gtk_button_new_with_label (_("Browse…"));
    gtk_widget_set_visible (button, TRUE);
    g_signal_connect (button, "clicked",
                      G_CALLBACK (location_row_browse_cb), row);
    gtk_box_pack_start (GTK_BOX (row->hbox), button, FALSE, FALSE, 0);

    return entry;
}

static void
location_row_add_to_query (CajaQueryEditorRow *row,
                           CajaQuery          *query)
{
    char *folder, *uri;

    folder = g_strdup (gtk_editable_get_text (GTK_EDITABLE (row->type_widget)));
    if (folder == NULL || folder[0] == '\0')
    {
        /* I don't know why, but i got NULL here on initial search in browser mode
           even with the location set to the homedir in create_widgets... */
        g_free (folder);
        folder = g_strdup (g_get_home_dir ());
    }

    uri = g_filename_to_uri (folder, NULL, NULL);
    g_free (folder);

    caja_query_set_location (query, uri);
    g_free (uri);
}

static void
location_row_free_data (CajaQueryEditorRow *row)
{
}

static void
location_add_rows_from_query (CajaQueryEditor    *editor,
                              CajaQuery          *query)
{
    CajaQueryEditorRow *row;
    char *uri, *folder;

    uri = caja_query_get_location (query);

    if (uri == NULL)
    {
        return;
    }
    folder = g_filename_from_uri (uri, NULL, NULL);
    g_free (uri);
    if (folder == NULL)
    {
        return;
    }

    row = caja_query_editor_add_row (editor,
                                     CAJA_QUERY_EDITOR_ROW_LOCATION);
    gtk_editable_set_text (GTK_EDITABLE (row->type_widget), folder);

    g_free (folder);
}

/* Tags */
static void
tags_entry_changed_cb (GtkWidget *entry, gpointer *data)
{
  /* remove commas from string */
  const gchar *text = gtk_entry_get_text ( GTK_ENTRY (entry));
  if (g_strrstr (text, ",") == NULL) {
    return;
  }

  gchar **words = g_strsplit (text, ",", -1);
  gchar *sanitized = g_strjoinv ("", words);
  g_strfreev (words);

  gtk_entry_set_text (GTK_ENTRY (entry), sanitized);
  g_free(sanitized);
}

#define MAX_TAGS_ENTRY_LEN 4096 // arbitrary value.

static GtkWidget *
tags_row_create_widgets (CajaQueryEditorRow *row)
{
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_max_length (GTK_ENTRY (entry), MAX_TAGS_ENTRY_LEN);
    gtk_widget_set_tooltip_text (entry,
        _("Tags separated by spaces. "
          "Matches files that contains ALL specified tags."));

    gtk_entry_set_placeholder_text (GTK_ENTRY (entry),
        _("Tags separated by spaces. "
          "Matches files that contains ALL specified tags."));

    gtk_widget_set_visible (entry, TRUE);
    gtk_box_pack_start (GTK_BOX (row->hbox), entry, TRUE, TRUE, 0);
    g_signal_connect (entry, "changed", G_CALLBACK (tags_entry_changed_cb), entry);
    g_signal_connect (entry, "activate", G_CALLBACK (go_search_cb), row->editor);

    return entry;
}

static void
tags_row_add_to_query (CajaQueryEditorRow *row,
                           CajaQuery      *query)
{
    GtkEntry *entry = GTK_ENTRY (row->type_widget);
    const gchar *tags = gtk_entry_get_text (entry);

    char **strv = g_strsplit (tags, " ", -1);
    guint len = g_strv_length (strv);
    guint i;

    for (i = 0; i < len; ++i) {
        strv[i] = g_strstrip (strv[i]);
        if (strlen (strv[i]) > 0) {
            caja_query_add_tag (query, strv[i]);
        }
    }
    g_strfreev (strv);
}

static void
tags_row_free_data (CajaQueryEditorRow *row)
{
}

static gchar *
xattr_tags_list_to_str (const GList *tags)
{
    gchar *result = NULL;

    const GList *tags_iter = NULL;
    for (tags_iter = tags; tags_iter; tags_iter = tags_iter->next) {
        gchar *tmp;

        if (result != NULL) {
            tmp = g_strconcat (result, ",", tags_iter->data, NULL);
            g_free (result);
        } else {
            tmp = g_strdup (tags_iter->data);
        }

        result = tmp;
    }

    return result;
}

static void
tags_add_rows_from_query (CajaQueryEditor *editor,
                              CajaQuery   *query)
{
    GList *tags = caja_query_get_tags (query);
    if (tags == NULL) {
        return;
    }

    CajaQueryEditorRow *row;
    row = caja_query_editor_add_row (editor, CAJA_QUERY_EDITOR_ROW_TAGS);

    gchar *tags_str = xattr_tags_list_to_str (tags);
    g_list_free_full (tags, g_free);

    gtk_entry_set_text (GTK_ENTRY (row->type_widget), tags_str);
    g_free (tags_str);
}

/* Type */

struct
{
    char *name;
    char *mimetypes[20];
} mime_type_groups[] =

typedef struct
{
    GtkStringList *display_list;
    GArray *mime_data;
} TypeComboData;

static void
type_combo_data_free (TypeComboData *data)
{
    if (data->display_list)
        g_object_unref (data->display_list);
    if (data->mime_data)
        g_array_free (data->mime_data, TRUE);
    g_free (data);
}
{
    {
        N_("Documents"),
        {
            "application/rtf",
            "application/msword",
            "application/vnd.sun.xml.writer",
            "application/vnd.sun.xml.writer.global",
            "application/vnd.sun.xml.writer.template",
            "application/vnd.oasis.opendocument.text",
            "application/vnd.oasis.opendocument.text-template",
            "application/x-abiword",
            "application/x-applix-word",
            "application/x-mswrite",
            "application/docbook+xml",
            "application/x-kword",
            "application/x-kword-crypt",
            "application/x-lyx",
            NULL
        }
    },
    {
        N_("Music"),
        {
            "application/ogg",
            "audio/ac3",
            "audio/basic",
            "audio/midi",
            "audio/x-flac",
            "audio/mp4",
            "audio/mpeg",
            "audio/x-mpeg",
            "audio/x-ms-asx",
            "audio/x-pn-realaudio",
            NULL
        }
    },
    {
        N_("Video"),
        {
            "video/mp4",
            "video/3gpp",
            "video/mpeg",
            "video/quicktime",
            "video/vivo",
            "video/x-avi",
            "video/x-mng",
            "video/x-ms-asf",
            "video/x-ms-wmv",
            "video/x-msvideo",
            "video/x-nsv",
            "video/x-real-video",
            NULL
        }
    },
    {
        N_("Picture"),
        {
            "application/vnd.oasis.opendocument.image",
            "application/x-krita",
            "image/bmp",
            "image/cgm",
            "image/gif",
            "image/jpeg",
            "image/jpeg2000",
            "image/png",
            "image/svg+xml",
            "image/tiff",
            "image/x-compressed-xcf",
            "image/x-pcx",
            "image/x-photo-cd",
            "image/x-psd",
            "image/x-tga",
            "image/x-xcf",
            NULL
        }
    },
    {
        N_("Illustration"),
        {
            "application/illustrator",
            "application/vnd.corel-draw",
            "application/vnd.stardivision.draw",
            "application/vnd.oasis.opendocument.graphics",
            "application/x-dia-diagram",
            "application/x-karbon",
            "application/x-killustrator",
            "application/x-kivio",
            "application/x-kontour",
            "application/x-wpg",
            NULL
        }
    },
    {
        N_("Spreadsheet"),
        {
            "application/vnd.lotus-1-2-3",
            "application/vnd.ms-excel",
            "application/vnd.stardivision.calc",
            "application/vnd.sun.xml.calc",
            "application/vnd.oasis.opendocument.spreadsheet",
            "application/x-applix-spreadsheet",
            "application/x-gnumeric",
            "application/x-kspread",
            "application/x-kspread-crypt",
            "application/x-quattropro",
            "application/x-sc",
            "application/x-siag",
            NULL
        }
    },
    {
        N_("Presentation"),
        {
            "application/vnd.ms-powerpoint",
            "application/vnd.sun.xml.impress",
            "application/vnd.oasis.opendocument.presentation",
            "application/x-magicpoint",
            "application/x-kpresenter",
            NULL
        }
    },
    {
        N_("Pdf / Postscript"),
        {
            "application/pdf",
            "application/postscript",
            "application/x-dvi",
            "image/x-eps",
            NULL
        }
    },
    {
        N_("Text File"),
        {
            "text/plain",
            NULL
        }
    }
};

static void
type_add_custom_type (CajaQueryEditorRow *row,
                      const char *mime_type,
                      const char *description,
                      GtkTreeIter *iter)
{
    TypeComboData *data;
    GtkDropDown *dropdown;
    guint n_items;

    dropdown = GTK_DROP_DOWN (row->type_widget);
    data = g_object_get_data (G_OBJECT (dropdown), "type-combo-data");

    if (!data)
        return;

    /* Insert before "Other Type..." (last item) */
    n_items = gtk_string_list_get_n_items (data->display_list);
    gtk_string_list_insert (data->display_list, n_items - 1, description);
    g_array_insert_val (data->mime_data, n_items - 1, (char **) g_strdup (mime_type));

    /* Return an iterator-like value for compatibility */
    if (iter)
        iter->user_data = GUINT_TO_POINTER (n_items - 1);
}

static void
type_combo_changed (GtkDropDown *dropdown, GParamSpec *pspec, CajaQueryEditorRow *row)
{
    guint selected = gtk_drop_down_get_selected (dropdown);
    TypeComboData *data = g_object_get_data (G_OBJECT (dropdown), "type-combo-data");

    /* Check if "Other Type..." was selected (last item) */
    if (data && selected == (guint) (gtk_string_list_get_n_items (data->display_list) - 1))
    {
        GList *mime_infos, *l;
        GtkWidget *dialog;
        GtkWidget *scrolled, *column_view;
        GtkListStore *store;
        GtkColumnViewColumn *column;
        GtkSignalListItemFactory *factory;
        GtkSingleSelection *selection_model;
        GtkWidget *toplevel;

        mime_infos = g_content_types_get_registered ();

        store = gtk_list_store_new (2, G_TYPE_STRING, G_TYPE_STRING);
        for (l = mime_infos; l != NULL; l = l->next)
        {
            GtkTreeIter iter;
            char *mime_type = l->data;
            char *description;

            description = g_content_type_get_description (mime_type);
            if (description == NULL)
            {
                description = g_strdup (mime_type);
            }

            gtk_list_store_append (store, &iter);
            gtk_list_store_set (store, &iter,
                                0, description,
                                1, mime_type,
                                -1);

            g_free (mime_type);
            g_free (description);
        }
        g_list_free (mime_infos);

        toplevel = gtk_widget_get_toplevel (GTK_WIDGET (dropdown));

        dialog = gtk_window_new ();
        gtk_window_set_title (GTK_WINDOW (dialog), _("Select type"));
        gtk_window_set_transient_for (GTK_WINDOW (dialog), GTK_WINDOW (toplevel));
        gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
        gtk_window_set_default_size (GTK_WINDOW (dialog), 400, 600);
        gtk_window_set_hide_on_close (GTK_WINDOW (dialog), TRUE);

        scrolled = gtk_scrolled_window_new ();
        gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                        GTK_POLICY_AUTOMATIC,
                                        GTK_POLICY_AUTOMATIC);
        gtk_scrolled_window_set_has_frame (GTK_SCROLLED_WINDOW (scrolled), TRUE);

        factory = gtk_signal_list_item_factory_new ();
        g_signal_connect (factory, "setup", G_CALLBACK (type_dialog_setup_cb), NULL);
        g_signal_connect (factory, "bind", G_CALLBACK (type_dialog_bind_cb), NULL);

        column = gtk_column_view_column_new (_("Name"), GTK_LIST_ITEM_FACTORY (factory));

        selection_model = gtk_single_selection_new (G_LIST_MODEL (store));
        column_view = gtk_column_view_new (GTK_SELECTION_MODEL (selection_model), GTK_COLUMN_VIEW_COLUMN (column));
        gtk_column_view_set_show_row_separators (GTK_COLUMN_VIEW (column_view), TRUE);
        gtk_column_view_set_show_column_separators (GTK_COLUMN_VIEW (column_view), FALSE);

        gtk_widget_set_visible (column_view, TRUE);
        gtk_widget_set_visible (scrolled, TRUE);
        gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled), column_view);
        gtk_window_set_child (GTK_WINDOW (dialog), scrolled);

        g_object_set_data_full (G_OBJECT (dialog), "type-combo-store", store, (GDestroyNotify) g_object_unref);
        g_object_set_data (G_OBJECT (dialog), "type-combo-dropdown", dropdown);
        g_object_set_data (G_OBJECT (dialog), "type-combo-row", row);
        g_object_set_data (G_OBJECT (dialog), "type-combo-selection", selection_model);

        gtk_widget_show (dialog);

        /* Connect response handler */
        g_signal_connect (dialog, "close-request", G_CALLBACK (type_dialog_close_cb), NULL);
    }
    else
    {
        caja_query_editor_changed (row->editor);
    }
}

static void
type_dialog_setup_cb (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer user_data)
{
    GtkWidget *label = gtk_label_new (NULL);
    gtk_label_set_xalign (GTK_LABEL (label), 0);
    gtk_list_item_set_child (list_item, label);
}

static void
type_dialog_bind_cb (GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer user_data)
{
    GtkWidget *label = gtk_list_item_get_child (list_item);
    GtkTreeModel *model = gtk_list_item_get_model (list_item);
    guint position = gtk_list_item_get_position (list_item);
    GtkTreeIter iter;
    char *description;

    if (gtk_tree_model_iter_nth_child (model, &iter, NULL, position))
    {
        gtk_tree_model_get (model, &iter, 0, &description, -1);
        if (description)
        {
            gtk_label_set_text (GTK_LABEL (label), description);
            g_free (description);
        }
    }
}
    {
        gtk_label_set_text (GTK_LABEL (label), description);
        g_free (description);
    }
}

static void
type_dialog_close_cb (GtkWindow *window, gpointer user_data)
{
    GtkListStore *store = g_object_get_data (G_OBJECT (window), "type-combo-store");
    GtkDropDown *dropdown = g_object_get_data (G_OBJECT (window), "type-combo-dropdown");
    CajaQueryEditorRow *row = g_object_get_data (G_OBJECT (window), "type-combo-row");
    GtkSingleSelection *selection_model = g_object_get_data (G_OBJECT (window), "type-combo-selection");
    GtkTreeIter iter;

    if (gtk_single_selection_get_selected (selection_model) != GTK_INVALID_LIST_POSITION)
    {
        guint selected = gtk_single_selection_get_selected (selection_model);
        char *mimetype, *description;

        if (gtk_tree_model_iter_nth_child (GTK_TREE_MODEL (store), &iter, NULL, selected))
        {
            gtk_tree_model_get (GTK_TREE_MODEL (store), &iter,
                                0, &description,
                                1, &mimetype,
                                -1);

            type_add_custom_type (row, mimetype, description, &iter);
            g_free (description);
            g_free (mimetype);

            /* Select the newly added item */
            guint n_items = gtk_string_list_get_n_items (GTK_STRING_LIST (gtk_drop_down_get_model (dropdown)));
            gtk_drop_down_set_selected (dropdown, n_items - 2); /* -2 because last is "Other Type..." */
        }
    }
    else
    {
        gtk_drop_down_set_selected (dropdown, 0);
    }

    caja_query_editor_changed (row->editor);
    gtk_window_destroy (window);
}

static GtkWidget *
type_row_create_widgets (CajaQueryEditorRow *row)
{
    GtkWidget *dropdown;
    GtkStringList *string_list;
    TypeComboData *data;
    gsize i;

    data = g_new0 (TypeComboData, 1);
    data->display_list = gtk_string_list_new (NULL);
    data->mime_data = g_array_new (FALSE, FALSE, sizeof (char **));

    string_list = data->display_list;

    /* Add "Any" */
    gtk_string_list_append (string_list, _("Any"));
    g_array_append_val (data->mime_data, (char **) NULL);

    /* Add separator */
    gtk_string_list_append (string_list, "---");
    g_array_append_val (data->mime_data, (char **) NULL);

    /* Add mime type groups */
    for (i = 0; i < G_N_ELEMENTS (mime_type_groups); i++)
    {
        gtk_string_list_append (string_list, gettext (mime_type_groups[i].name));
        g_array_append_val (data->mime_data, mime_type_groups[i].mimetypes);
    }

    /* Add separator */
    gtk_string_list_append (string_list, "---");
    g_array_append_val (data->mime_data, (char **) NULL);

    /* Add "Other Type..." */
    gtk_string_list_append (string_list, _("Other Type..."));
    g_array_append_val (data->mime_data, (char **) (intptr_t) TRUE); /* Use TRUE as marker */

    dropdown = gtk_drop_down_new (G_LIST_MODEL (string_list), NULL);
    g_object_set_data_full (G_OBJECT (dropdown), "type-combo-data", data, (GDestroyNotify) type_combo_data_free);

    g_signal_connect (dropdown, "notify::selected", G_CALLBACK (type_combo_changed), row);

    gtk_widget_set_visible (dropdown, TRUE);
    gtk_box_pack_start (GTK_BOX (row->hbox), dropdown, FALSE, FALSE, 0);

    return dropdown;
}

static void
type_row_add_to_query (CajaQueryEditorRow *row,
                       CajaQuery          *query)
{
    guint selected;
    TypeComboData *data;
    char **mimetypes;
    char *mimetype;

    selected = gtk_drop_down_get_selected (GTK_DROP_DOWN (row->type_widget));
    data = g_object_get_data (G_OBJECT (row->type_widget), "type-combo-data");

    if (!data || selected >= gtk_string_list_get_n_items (data->display_list))
        return;

    mimetypes = g_array_index (data->mime_data, char **, selected);

    /* Check if it's the "Other Type..." marker */
    if (mimetypes == (char **) (intptr_t) TRUE)
    {
        /* Custom type - need to get from the model */
        /* This case is handled when user selects "Other Type..." and adds a custom type */
        return;
    }

    if (mimetypes != NULL)
    {
        while (*mimetypes != NULL)
        {
            caja_query_add_mime_type (query, *mimetypes);
            mimetypes++;
        }
    }
}

static void
type_row_free_data (CajaQueryEditorRow *row)
{
}

static gboolean
all_group_types_in_list (char **group_types, GList *mime_types)
{
    GList *l;
    char **group_type;
    char *mime_type;
    gboolean found;

    group_type = group_types;
    while (*group_type != NULL)
    {
        found = FALSE;

        for (l = mime_types; l != NULL; l = l->next)
        {
            mime_type = l->data;

            if (strcmp (mime_type, *group_type) == 0)
            {
                found = TRUE;
                break;
            }
        }

        if (!found)
        {
            return FALSE;
        }
        group_type++;
    }
    return TRUE;
}

static GList *
remove_group_types_from_list (char **group_types, GList *mime_types)
{
    GList *l, *next;
    char **group_type;
    char *mime_type;

    group_type = group_types;
    while (*group_type != NULL)
    {
        for (l = mime_types; l != NULL; l = next)
        {
            mime_type = l->data;
            next = l->next;

            if (strcmp (mime_type, *group_type) == 0)
            {
                mime_types = g_list_remove_link (mime_types, l);
                g_free (mime_type);
                break;
            }
        }

        group_type++;
    }
    return mime_types;
}

static void
type_add_rows_from_query (CajaQueryEditor    *editor,
                          CajaQuery          *query)
{
    GList *mime_types;
    char *mime_type;
    CajaQueryEditorRow *row;
    gsize i;
    GList *l;

    mime_types = caja_query_get_mime_types (query);

    if (mime_types == NULL)
    {
        return;
    }

    for (i = 0; i < G_N_ELEMENTS (mime_type_groups); i++)
    {
        if (all_group_types_in_list (mime_type_groups[i].mimetypes,
                                     mime_types))
        {
            mime_types = remove_group_types_from_list (mime_type_groups[i].mimetypes,
                         mime_types);

            row = caja_query_editor_add_row (editor,
                                             CAJA_QUERY_EDITOR_ROW_TYPE);

            /* Select the corresponding group in the dropdown (index = i + 2 for "Any" + separator) */
            gtk_drop_down_set_selected (GTK_DROP_DOWN (row->type_widget), i + 2);
        }
    }

    for (l = mime_types; l != NULL; l = l->next)
    {
        const char *desc;
        GtkTreeIter iter;

        mime_type = l->data;

        desc = g_content_type_get_description (mime_type);
        if (desc == NULL)
        {
            desc = mime_type;
        }

        row = caja_query_editor_add_row (editor,
                                         CAJA_QUERY_EDITOR_ROW_TYPE);

        type_add_custom_type (row, mime_type, desc, &iter);
        /* Select the newly added custom type (second to last, before "Other Type...") */
        guint n_items = gtk_string_list_get_n_items (GTK_STRING_LIST (gtk_drop_down_get_model (GTK_DROP_DOWN (row->type_widget))));
        gtk_drop_down_set_selected (GTK_DROP_DOWN (row->type_widget), n_items - 2);
    }

    g_list_free_full (mime_types, g_free);
}

/* End of row types */

typedef struct
{
    GtkStringList *display_list;
    GArray *bool_data;
} ModTimeComboData;

static void
modtime_combo_data_free (ModTimeComboData *data)
{
    if (data->display_list)
        g_object_unref (data->display_list);
    if (data->bool_data)
        g_array_free (data->bool_data, TRUE);
    g_free (data);
}

static GtkWidget *modtime_row_create_widgets(CajaQueryEditorRow *row)
{
    GtkWidget *hbox = NULL;
    GtkWidget *combo = NULL;
    GtkWidget *duration_combo = NULL;
    GtkStringList *string_list = NULL;
    GtkStringList *duration_string_list = NULL;
    ModTimeComboData *combo_data = NULL;
    GArray *duration_data = NULL;

    hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7);

    /* First combo: Less than or equal to / Greater than or equal to */
    combo_data = g_new0 (ModTimeComboData, 1);
    combo_data->display_list = gtk_string_list_new (NULL);
    combo_data->bool_data = g_array_new (FALSE, FALSE, sizeof (gboolean));

    string_list = combo_data->display_list;
    gtk_string_list_append (string_list, _("Less than or equal to"));
    g_array_append_val (combo_data->bool_data, FALSE);
    gtk_string_list_append (string_list, _("Greater than or equal to"));
    g_array_append_val (combo_data->bool_data, TRUE);

    combo = gtk_drop_down_new (G_LIST_MODEL (string_list), NULL);
    g_object_set_data_full (G_OBJECT (combo), "modtime-combo-data", combo_data, (GDestroyNotify) modtime_combo_data_free);
    gtk_drop_down_set_selected (GTK_DROP_DOWN (combo), 0);

    /* Duration combo */
    duration_string_list = gtk_string_list_new (NULL);
    duration_data = g_array_new (FALSE, FALSE, sizeof (gint));

    gtk_string_list_append (duration_string_list, _("1 Hour"));
    g_array_append_val (duration_data, DURATION_ONE_HOUR);
    gtk_string_list_append (duration_string_list, _("1 Day"));
    g_array_append_val (duration_data, DURATION_ONE_DAY);
    gtk_string_list_append (duration_string_list, _("1 Week"));
    g_array_append_val (duration_data, DURATION_ONE_WEEK);
    gtk_string_list_append (duration_string_list, _("1 Month"));
    g_array_append_val (duration_data, DURATION_ONE_MONTH);
    gtk_string_list_append (duration_string_list, _("6 Months"));
    g_array_append_val (duration_data, DURATION_SIX_MONTHS);
    gtk_string_list_append (duration_string_list, _("1 Year"));
    g_array_append_val (duration_data, DURATION_ONE_YEAR);

    duration_combo = gtk_drop_down_new (G_LIST_MODEL (duration_string_list), NULL);
    g_object_set_data_full (G_OBJECT (duration_combo), "modtime-duration-data", duration_data, (GDestroyNotify) g_array_free);
    g_object_unref (duration_string_list);
    gtk_drop_down_set_selected (GTK_DROP_DOWN (duration_combo), 0);

    gtk_box_pack_start(GTK_BOX(hbox), combo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hbox), duration_combo, FALSE, FALSE, 0);
    gtk_widget_set_visible (hbox, TRUE);

    gtk_box_pack_start(GTK_BOX(row->hbox), hbox, FALSE, FALSE, 0);

    return hbox;
}

static void modtime_row_add_to_query(CajaQueryEditorRow *row, CajaQuery *query)
{
    GList *children = NULL;
    GtkWidget *combo = NULL;
    GtkWidget *duration_combo = NULL;
    ModTimeComboData *combo_data = NULL;
    GArray *duration_data = NULL;
    guint selected, duration_selected;
    gboolean is_greater = FALSE;
    gint duration;
    GDateTime *now, *datetime;
    gint64 timestamp;

    if (!GTK_IS_BOX (row->type_widget))
        return;

    children = NULL;
    {
        GtkWidget *child;

        for (child = gtk_widget_get_first_child (row->type_widget);
             child != NULL;
             child = gtk_widget_get_next_sibling (child))
        {
            children = g_list_prepend (children, child);
        }
        children = g_list_reverse (children);
    }
    if (g_list_length(children) != 2)
    {
        g_list_free (children);
        return;
    }

    combo = GTK_WIDGET(g_list_nth(children, 0)->data);
    duration_combo = GTK_WIDGET(g_list_nth(children, 1)->data);
    if (!combo || !duration_combo)
    {
        g_list_free (children);
        return;
    }
    g_list_free (children);

    selected = gtk_drop_down_get_selected (GTK_DROP_DOWN (combo));
    combo_data = g_object_get_data (G_OBJECT (combo), "modtime-combo-data");
    if (!combo_data || selected >= gtk_string_list_get_n_items (combo_data->display_list))
        return;
    is_greater = g_array_index (combo_data->bool_data, gboolean, selected);

    duration_selected = gtk_drop_down_get_selected (GTK_DROP_DOWN (duration_combo));
    duration_data = g_object_get_data (G_OBJECT (duration_combo), "modtime-duration-data");
    if (!duration_data || duration_selected >= duration_data->len)
        return;
    duration = g_array_index (duration_data, gint, duration_selected);

    now = g_date_time_new_now_local ();
    datetime = now;
    switch (duration)
    {
        case DURATION_ONE_HOUR:
            datetime = g_date_time_add_hours (now, -1);
            break;
        case DURATION_ONE_DAY:
            datetime = g_date_time_add_days (now, -1);
            break;
        case DURATION_ONE_WEEK:
            datetime = g_date_time_add_weeks (now, -1);
            break;
        case DURATION_ONE_MONTH:
            datetime = g_date_time_add_months (now, -1);
            break;
        case DURATION_SIX_MONTHS:
            datetime = g_date_time_add_months (now, -6);
            break;
        case DURATION_ONE_YEAR:
            datetime = g_date_time_add_years (now, -1);
            break;
        default:
            g_assert_not_reached ();
    }

    g_date_time_unref (now);
    timestamp = g_date_time_to_unix (datetime);
    g_date_time_unref (datetime);

    caja_query_set_timestamp(query, is_greater ? timestamp: -timestamp);
}

static void modtime_row_free_data(CajaQueryEditorRow *row)
{
}

static void modtime_add_rows_from_query(CajaQueryEditor *editor, CajaQuery *query)
{
}

typedef struct
{
    GtkStringList *display_list;
    GArray *size_data;
} SizeComboData;

static void
size_combo_data_free (SizeComboData *data)
{
    if (data->display_list)
        g_object_unref (data->display_list);
    if (data->size_data)
        g_array_free (data->size_data, TRUE);
    g_free (data);
}

static GtkWidget *size_row_create_widgets(CajaQueryEditorRow *row)
{
    GtkWidget *hbox = NULL;
    GtkWidget *combo = NULL;
    GtkWidget *size_combo = NULL;
    GtkStringList *string_list = NULL;
    GtkStringList *size_string_list = NULL;
    SizeComboData *combo_data = NULL;
    GArray *size_data = NULL;
    GtkTreeIter iter;

    hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7);

    /* First combo: Less than or equal to / Greater than or equal to */
    combo_data = g_new0 (SizeComboData, 1);
    combo_data->display_list = gtk_string_list_new (NULL);
    combo_data->size_data = g_array_new (FALSE, FALSE, sizeof (gboolean));

    string_list = combo_data->display_list;
    gtk_string_list_append (string_list, _("Less than or equal to"));
    g_array_append_val (combo_data->size_data, FALSE);
    gtk_string_list_append (string_list, _("Greater than or equal to"));
    g_array_append_val (combo_data->size_data, TRUE);

    combo = gtk_drop_down_new (G_LIST_MODEL (string_list), NULL);
    g_object_set_data_full (G_OBJECT (combo), "size-combo-data", combo_data, (GDestroyNotify) size_combo_data_free);
    gtk_drop_down_set_selected (GTK_DROP_DOWN (combo), 0);

    /* Size combo */
    size_string_list = gtk_string_list_new (NULL);
    size_data = g_array_new (FALSE, FALSE, sizeof (gint64));

    if (g_settings_get_boolean (caja_preferences, CAJA_PREFERENCES_USE_IEC_UNITS))
    {
        gtk_string_list_append (size_string_list, _("10 KiB"));
        g_array_append_val (size_data, (gint64) 10240);
        gtk_string_list_append (size_string_list, _("100 KiB"));
        g_array_append_val (size_data, (gint64) 102400);
        gtk_string_list_append (size_string_list, _("500 KiB"));
        g_array_append_val (size_data, (gint64) 512000);
        gtk_string_list_append (size_string_list, _("1 MiB"));
        g_array_append_val (size_data, (gint64) 1048576);
        gtk_string_list_append (size_string_list, _("5 MiB"));
        g_array_append_val (size_data, (gint64) 5242880);
        gtk_string_list_append (size_string_list, _("10 MiB"));
        g_array_append_val (size_data, (gint64) 10485760);
        gtk_string_list_append (size_string_list, _("100 MiB"));
        g_array_append_val (size_data, (gint64) 104857600);
        gtk_string_list_append (size_string_list, _("500 MiB"));
        g_array_append_val (size_data, (gint64) 524288000);
        gtk_string_list_append (size_string_list, _("1 GiB"));
        g_array_append_val (size_data, (gint64) 1073741824);
        gtk_string_list_append (size_string_list, _("2 GiB"));
        g_array_append_val (size_data, (gint64) 2147483648);
        gtk_string_list_append (size_string_list, _("4 GiB"));
        g_array_append_val (size_data, (gint64) 4294967296);
    }
    else
    {
        gtk_string_list_append (size_string_list, _("10 KB"));
        g_array_append_val (size_data, (gint64) 10000);
        gtk_string_list_append (size_string_list, _("100 KB"));
        g_array_append_val (size_data, (gint64) 100000);
        gtk_string_list_append (size_string_list, _("500 KB"));
        g_array_append_val (size_data, (gint64) 500000);
        gtk_string_list_append (size_string_list, _("1 MB"));
        g_array_append_val (size_data, (gint64) 1000000);
        gtk_string_list_append (size_string_list, _("5 MB"));
        g_array_append_val (size_data, (gint64) 5000000);
        gtk_string_list_append (size_string_list, _("10 MB"));
        g_array_append_val (size_data, (gint64) 10000000);
        gtk_string_list_append (size_string_list, _("100 MB"));
        g_array_append_val (size_data, (gint64) 100000000);
        gtk_string_list_append (size_string_list, _("500 MB"));
        g_array_append_val (size_data, (gint64) 500000000);
        gtk_string_list_append (size_string_list, _("1 GB"));
        g_array_append_val (size_data, (gint64) 1000000000);
        gtk_string_list_append (size_string_list, _("2 GB"));
        g_array_append_val (size_data, (gint64) 2000000000);
        gtk_string_list_append (size_string_list, _("4 GB"));
        g_array_append_val (size_data, (gint64) 4000000000);
    }

    size_combo = gtk_drop_down_new (G_LIST_MODEL (size_string_list), NULL);
    g_object_set_data_full (G_OBJECT (size_combo), "size-data", size_data, (GDestroyNotify) g_array_free);
    g_object_unref (size_string_list);
    gtk_drop_down_set_selected (GTK_DROP_DOWN (size_combo), 0);

    gtk_box_pack_start(GTK_BOX(hbox), combo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hbox), size_combo, FALSE, FALSE, 0);
    gtk_widget_set_visible (hbox, TRUE);

    gtk_box_pack_start(GTK_BOX(row->hbox), hbox, FALSE, FALSE, 0);

    return hbox;
}

static void size_row_add_to_query(CajaQueryEditorRow *row, CajaQuery *query)
{
    GList *children = NULL;
    GtkWidget *combo = NULL;
    GtkWidget *size_combo = NULL;
    SizeComboData *combo_data = NULL;
    GArray *size_data = NULL;
    guint selected, size_selected;
    gboolean is_greater = FALSE;
    gint64 size;

    if (!GTK_IS_BOX (row->type_widget))
        return;

    children = NULL;
    {
        GtkWidget *child;

        for (child = gtk_widget_get_first_child (row->type_widget);
             child != NULL;
             child = gtk_widget_get_next_sibling (child))
        {
            children = g_list_prepend (children, child);
        }
        children = g_list_reverse (children);
    }
    if (g_list_length(children) != 2)
    {
        g_list_free (children);
        return;
    }

    combo = GTK_WIDGET(g_list_nth(children, 0)->data);
    size_combo = GTK_WIDGET(g_list_nth(children, 1)->data);
    if (!combo || !size_combo)
    {
        g_list_free (children);
        return;
    }
    g_list_free (children);

    selected = gtk_drop_down_get_selected (GTK_DROP_DOWN (combo));
    combo_data = g_object_get_data (G_OBJECT (combo), "size-combo-data");
    if (!combo_data || selected >= gtk_string_list_get_n_items (combo_data->display_list))
        return;
    is_greater = g_array_index (combo_data->size_data, gboolean, selected);

    size_selected = gtk_drop_down_get_selected (GTK_DROP_DOWN (size_combo));
    size_data = g_object_get_data (G_OBJECT (size_combo), "size-data");
    if (!size_data || size_selected >= size_data->len)
        return;
    size = g_array_index (size_data, gint64, size_selected);

    caja_query_set_size(query, is_greater ? size : -size);
}

static void size_row_free_data(CajaQueryEditorRow *row)
{
}

static void size_add_rows_from_query(CajaQueryEditor *editor, CajaQuery *query)
{
}

static GtkWidget *
contained_text_row_create_widgets (CajaQueryEditorRow *row)
{
    GtkWidget *entry = gtk_entry_new();
    gtk_widget_set_tooltip_text (entry,
        _("Matches files that contains specified text."));

    gtk_entry_set_placeholder_text (GTK_ENTRY (entry),
        _("Matches files that contains specified text."));

    gtk_widget_set_visible (entry, TRUE);
    gtk_box_pack_start (GTK_BOX (row->hbox), entry, TRUE, TRUE, 0);
    g_signal_connect (entry, "activate", G_CALLBACK (go_search_cb), row->editor);

    return entry;
}

static void
contained_text_row_add_to_query (CajaQueryEditorRow *row, CajaQuery *query)
{
    GtkEntry *entry = GTK_ENTRY (row->type_widget);
    const gchar *text = gtk_entry_get_text (entry);

    caja_query_set_contained_text (query, text);
}

static void
contained_text_row_free_data (CajaQueryEditorRow *row)
{
}

static void
contained_text_add_rows_from_query (CajaQueryEditor *editor, CajaQuery *query)
{
}

static CajaQueryEditorRowType
get_next_free_type (CajaQueryEditor *editor)
{
    CajaQueryEditorRow *row;
    CajaQueryEditorRowType type;
    gboolean found;
    GList *l;

    for (type = 0; type < CAJA_QUERY_EDITOR_ROW_LAST; type++)
    {
        found = FALSE;
        for (l = editor->details->rows; l != NULL; l = l->next)
        {
            row = l->data;
            if (row->type == type)
            {
                found = TRUE;
                break;
            }
        }
        if (!found)
        {
            return type;
        }
    }
    return CAJA_QUERY_EDITOR_ROW_TYPE;
}

static void
remove_row_cb (GtkButton *clicked_button, CajaQueryEditorRow *row)
{
    CajaQueryEditor *editor;

    editor = row->editor;
    gtk_box_remove (GTK_BOX (editor->details->visible_vbox), row->hbox);

    editor->details->rows = g_list_remove (editor->details->rows, row);

    row_type[row->type].free_data (row);
    g_free (row);

    caja_query_editor_changed (editor);
}

static void
create_type_widgets (CajaQueryEditorRow *row)
{
    row->type_widget = row_type[row->type].create_widgets (row);
}

static void
row_type_combo_changed_cb (GtkDropDown *dropdown, GParamSpec *pspec, CajaQueryEditorRow *row)
{
    CajaQueryEditorRowType type;

    type = gtk_drop_down_get_selected (dropdown);

    if (type == row->type)
    {
        return;
    }

    if (row->type_widget != NULL)
    {
        gtk_widget_destroy (row->type_widget);
        row->type_widget = NULL;
    }

    row_type[row->type].free_data (row);
    row->data = NULL;

    row->type = type;

    create_type_widgets (row);

    caja_query_editor_changed (row->editor);
}

static CajaQueryEditorRow *
caja_query_editor_add_row (CajaQueryEditor *editor,
                           CajaQueryEditorRowType type)
{
    GtkWidget *hbox, *button, *image, *dropdown;
    CajaQueryEditorRow *row;
    GtkStringList *string_list;
    int i;

    row = g_new0 (CajaQueryEditorRow, 1);
    row->editor = editor;
    row->type = type;

    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    row->hbox = hbox;
    gtk_widget_set_visible (hbox, TRUE);
    gtk_box_pack_start (GTK_BOX (editor->details->visible_vbox), hbox, FALSE, FALSE, 0);

    string_list = gtk_string_list_new (NULL);
    for (i = 0; i < CAJA_QUERY_EDITOR_ROW_LAST; i++)
    {
        gtk_string_list_append (string_list, gettext (row_type[i].name));
    }

    dropdown = gtk_drop_down_new (G_LIST_MODEL (string_list), NULL);
    g_object_unref (string_list);
    row->combo = dropdown;
    gtk_widget_set_visible (dropdown, TRUE);
    gtk_box_pack_start (GTK_BOX (hbox), dropdown, FALSE, FALSE, 0);

    gtk_drop_down_set_selected (GTK_DROP_DOWN (dropdown), row->type);

    editor->details->rows = g_list_append (editor->details->rows, row);

    g_signal_connect (dropdown, "notify::selected", G_CALLBACK (row_type_combo_changed_cb), row);

    create_type_widgets (row);

    button = gtk_button_new ();
    image = gtk_image_new_from_icon_name ("remove");
    gtk_image_set_pixel_size (GTK_IMAGE (image), 18);
    gtk_button_set_child (GTK_BUTTON (button), image);
    gtk_widget_set_visible (image, TRUE);
    gtk_widget_set_visible (button, TRUE);

    g_signal_connect (button, "clicked",
                      G_CALLBACK (remove_row_cb), row);
    gtk_widget_set_tooltip_text (button,
                                 _("Remove this criterion from the search"));

    gtk_box_pack_end (GTK_BOX (hbox), button, FALSE, FALSE, 0);

    return row;
}

static void
go_search_cb (GtkButton *clicked_button, CajaQueryEditor *editor)
{
    caja_query_editor_changed_force (editor, TRUE);
}

static void
add_new_row_cb (GtkButton *clicked_button, CajaQueryEditor *editor)
{
    caja_query_editor_add_row (editor, get_next_free_type (editor));
    caja_query_editor_changed (editor);
}

static void
caja_query_editor_init (CajaQueryEditor *editor)
{
    GtkWidget *hbox, *label, *button;
    char *label_markup;

    editor->details = g_new0 (CajaQueryEditorDetails, 1);
    editor->details->is_visible = TRUE;

    editor->details->invisible_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_orientable_set_orientation (GTK_ORIENTABLE (editor), GTK_ORIENTATION_VERTICAL);
    gtk_box_pack_start (GTK_BOX (editor), editor->details->invisible_vbox,
                        FALSE, FALSE, 0);
    editor->details->visible_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_orientable_set_orientation (GTK_ORIENTABLE (editor), GTK_ORIENTATION_VERTICAL);
    gtk_box_pack_start (GTK_BOX (editor), editor->details->visible_vbox,
                        FALSE, FALSE, 0);
    /* Only show visible vbox */
    gtk_widget_set_visible (editor->details->visible_vbox, TRUE);

    /* Create invisible part: */
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start (GTK_BOX (editor->details->invisible_vbox),
                        hbox, FALSE, FALSE, 0);
    gtk_widget_set_visible (hbox, TRUE);

    label = gtk_label_new ("");
    label_markup = g_strconcat ("<b>", _("Search Folder"), "</b>", NULL);
    gtk_label_set_markup (GTK_LABEL (label), label_markup);
    g_free (label_markup);
    gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);
    gtk_widget_set_visible (label, TRUE);

    button = gtk_button_new_with_label (_("Edit"));
    gtk_box_pack_end (GTK_BOX (hbox), button, FALSE, FALSE, 0);
    gtk_widget_set_visible (button, TRUE);

    g_signal_connect (button, "clicked",
                      G_CALLBACK (edit_clicked), editor);

    gtk_widget_set_tooltip_text (button,
                                 _("Edit the saved search"));
}

void
caja_query_editor_set_default_query (CajaQueryEditor *editor)
{
    if (!editor->details->is_indexed)
    {
        caja_query_editor_add_row (editor, CAJA_QUERY_EDITOR_ROW_LOCATION);
        caja_query_editor_changed (editor);
    }
}

static void
finish_first_line (CajaQueryEditor *editor, GtkWidget *hbox, gboolean use_go)
{
    GtkWidget *button, *image;

    button = gtk_button_new ();
    image = gtk_image_new_from_icon_name ("add");
    gtk_image_set_pixel_size (GTK_IMAGE (image), 18);
    gtk_button_set_child (GTK_BUTTON (button), image);
    gtk_widget_set_visible (image, TRUE);
    gtk_widget_set_visible (button, TRUE);

    g_signal_connect (button, "clicked",
                      G_CALLBACK (add_new_row_cb), editor);

    gtk_box_pack_end (GTK_BOX (hbox), button, FALSE, FALSE, 0);

    gtk_widget_set_tooltip_text (button,
                                 _("Add a new criterion to this search"));

    if (!editor->details->is_indexed)
    {
        if (use_go)
        {
            button = gtk_button_new_with_label (_("Go"));
        }
        else
        {
            button = gtk_button_new_with_label (_("Reload"));
        }
        gtk_widget_set_visible (button, TRUE);

        gtk_widget_set_tooltip_text (button,
                                     _("Perform or update the search"));

        g_signal_connect (button, "clicked",
                          G_CALLBACK (go_search_cb), editor);

        gtk_box_pack_end (GTK_BOX (hbox), button, FALSE, FALSE, 0);
    }
}

static void
setup_internal_entry (CajaQueryEditor *editor)
{
    GtkWidget *hbox, *label;
    char *label_markup;

    /* Create visible part: */
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_visible (hbox, TRUE);
    gtk_box_pack_start (GTK_BOX (editor->details->visible_vbox), hbox, FALSE, FALSE, 0);

    label = gtk_label_new ("");
    label_markup = g_strconcat ("<b>", _("_Search for:"), "</b>", NULL);
    gtk_label_set_markup_with_mnemonic (GTK_LABEL (label), label_markup);
    g_free (label_markup);
    gtk_widget_set_visible (label, TRUE);
    gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);

    editor->details->entry = gtk_entry_new ();
    gtk_label_set_mnemonic_widget (GTK_WIDGET (label), GTK_WIDGET (editor->details->entry));
    gtk_box_pack_start (GTK_BOX (hbox), editor->details->entry, TRUE, TRUE, 0);

    g_signal_connect (editor->details->entry, "activate",
                      G_CALLBACK (entry_activate_cb), editor);
    g_signal_connect (editor->details->entry, "changed",
                      G_CALLBACK (entry_changed_cb), editor);
    gtk_widget_set_visible (editor->details->entry, TRUE);

    finish_first_line (editor, hbox, TRUE);
}

static void
setup_external_entry (CajaQueryEditor *editor, GtkWidget *entry)
{
    GtkWidget *hbox, *label;

    /* Create visible part: */
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_visible (hbox, TRUE);
    gtk_box_pack_start (GTK_BOX (editor->details->visible_vbox), hbox, FALSE, FALSE, 0);

    label = gtk_label_new (_("Search results"));
    gtk_widget_set_visible (label, TRUE);
    gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);

    editor->details->entry = entry;
    g_signal_connect (editor->details->entry, "activate",
                      G_CALLBACK (entry_activate_cb), editor);
    g_signal_connect (editor->details->entry, "changed",
                      G_CALLBACK (entry_changed_cb), editor);

    finish_first_line (editor, hbox, FALSE);

}

void
caja_query_editor_set_visible (CajaQueryEditor *editor,
                               gboolean visible)
{
    editor->details->is_visible = visible;
    if (visible)
    {
        gtk_widget_set_visible (editor->details->visible_vbox, TRUE);
        gtk_widget_set_visible (editor->details->invisible_vbox, FALSE);
    }
    else
    {
        gtk_widget_set_visible (editor->details->visible_vbox, FALSE);
        gtk_widget_set_visible (editor->details->invisible_vbox, TRUE);
    }
}

static gboolean
query_is_valid (CajaQueryEditor *editor)
{
    const char *text;

    text = gtk_entry_get_text (GTK_ENTRY (editor->details->entry));

    return text != NULL && text[0] != '\0';
}

static void
caja_query_editor_changed_force (CajaQueryEditor *editor, gboolean force_reload)
{
    if (editor->details->change_frozen)
    {
        return;
    }

    if (query_is_valid (editor))
    {
        CajaQuery *query;

        query = caja_query_editor_get_query (editor);
        g_signal_emit (editor, signals[CHANGED], 0,
                       query, editor->details->is_indexed || force_reload);
        g_object_unref (query);
    }
}

static void
caja_query_editor_changed (CajaQueryEditor *editor)
{
    caja_query_editor_changed_force (editor, FALSE);
}

void
caja_query_editor_grab_focus (CajaQueryEditor *editor)
{
    if (editor->details->is_visible)
    {
        gtk_widget_grab_focus (editor->details->entry);
    }
}

CajaQuery *
caja_query_editor_get_query (CajaQueryEditor *editor)
{
    const char *query_text;
    CajaQuery *query;
    GList *l;
    CajaQueryEditorRow *row = NULL;

    if (editor == NULL || editor->details == NULL || editor->details->entry == NULL)
    {
        return NULL;
    }

    query_text = gtk_entry_get_text (GTK_ENTRY (editor->details->entry));

    /* Empty string is a NULL query */
    if (query_text && query_text[0] == '\0')
    {
        return NULL;
    }

    query = caja_query_new ();
    caja_query_set_text (query, query_text);

    for (l = editor->details->rows; l != NULL; l = l->next)
    {
        row = l->data;

        row_type[row->type].add_to_query (row, query);
    }

    return query;
}

void
caja_query_editor_clear_query (CajaQueryEditor *editor)
{
    editor->details->change_frozen = TRUE;
    gtk_entry_set_text (GTK_ENTRY (editor->details->entry), "");

    g_free (editor->details->last_set_query_text);
    editor->details->last_set_query_text = g_strdup ("");

    editor->details->change_frozen = FALSE;
}

GtkWidget *
caja_query_editor_new (gboolean start_hidden,
                       gboolean is_indexed)
{
    GtkWidget *editor;

    editor = g_object_new (CAJA_TYPE_QUERY_EDITOR, NULL);

    CAJA_QUERY_EDITOR (editor)->details->is_indexed = is_indexed;

    caja_query_editor_set_visible (CAJA_QUERY_EDITOR (editor),
                                   !start_hidden);

    setup_internal_entry (CAJA_QUERY_EDITOR (editor));

    return editor;
}

static void
detach_from_external_entry (CajaQueryEditor *editor)
{
    if (editor->details->bar != NULL)
    {
        caja_search_bar_return_entry (editor->details->bar);
        g_signal_handlers_block_by_func (editor->details->entry,
                                         entry_activate_cb,
                                         editor);
        g_signal_handlers_block_by_func (editor->details->entry,
                                         entry_changed_cb,
                                         editor);
    }
}

static void
attach_to_external_entry (CajaQueryEditor *editor)
{
    if (editor->details->bar != NULL)
    {
        caja_search_bar_borrow_entry (editor->details->bar);
        g_signal_handlers_unblock_by_func (editor->details->entry,
                                           entry_activate_cb,
                                           editor);
        g_signal_handlers_unblock_by_func (editor->details->entry,
                                           entry_changed_cb,
                                           editor);

        editor->details->change_frozen = TRUE;
        gtk_entry_set_text (GTK_ENTRY (editor->details->entry),
                            editor->details->last_set_query_text);
        editor->details->change_frozen = FALSE;
    }
}

GtkWidget*
caja_query_editor_new_with_bar (gboolean start_hidden,
                                gboolean is_indexed,
                                gboolean start_attached,
                                CajaSearchBar *bar,
                                CajaWindowSlot *slot)
{
    GtkWidget *entry;
    CajaQueryEditor *editor;

    editor = CAJA_QUERY_EDITOR (g_object_new (CAJA_TYPE_QUERY_EDITOR, NULL));
    editor->details->is_indexed = is_indexed;

    caja_query_editor_set_visible (editor, !start_hidden);

    editor->details->bar = bar;
    eel_add_weak_pointer (&editor->details->bar);

    editor->details->slot = slot;

    entry = caja_search_bar_borrow_entry (bar);
    setup_external_entry (editor, entry);
    if (!start_attached)
    {
        detach_from_external_entry (editor);
    }

    g_signal_connect_object (slot, "active",
                             G_CALLBACK (attach_to_external_entry),
                             editor, G_CONNECT_SWAPPED);
    g_signal_connect_object (slot, "inactive",
                             G_CALLBACK (detach_from_external_entry),
                             editor, G_CONNECT_SWAPPED);

    return GTK_WIDGET (editor);
}

void
caja_query_editor_set_query (CajaQueryEditor *editor, CajaQuery *query)
{
    CajaQueryEditorRowType type;
    char *text;

    if (!query)
    {
        caja_query_editor_clear_query (editor);
        return;
    }

    text = caja_query_get_text (query);

    if (!text)
    {
        text = g_strdup ("");
    }

    editor->details->change_frozen = TRUE;
    gtk_entry_set_text (GTK_ENTRY (editor->details->entry), text);

    for (type = 0; type < CAJA_QUERY_EDITOR_ROW_LAST; type++)
    {
        row_type[type].add_rows_from_query (editor, query);
    }

    editor->details->change_frozen = FALSE;

    g_free (editor->details->last_set_query_text);
    editor->details->last_set_query_text = text;
}
