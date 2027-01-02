/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/*
 * Caja
 *
 * Copyright (C) 2008 Red Hat, Inc.
 *
 * Caja is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Author: David Zeuthen <davidz@redhat.com>
 */

#include <config.h>
#include <string.h>
#include <glib/gi18n.h>
#include <gio/gio.h>
#include <gtk/gtk.h>
#include <gio-unix-2.0/gio/gdesktopappinfo.h>
/* Caja is built without X11: drop GDK_WINDOWING_X11 so no X11 code
 * paths compile and no libX11 symbols are referenced. */
#undef GDK_WINDOWING_X11
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#include <X11/XKBlib.h>
#endif /* GDK_WINDOWING_X11 */
#include <gdk/gdkkeysyms.h>
#include <cairo-gobject.h>

#include <eel/eel-glib-extensions.h>
#include <eel/eel-stock-dialogs.h>

#include "caja-icon-info.h"
#include "caja-global-preferences.h"
#include "caja-file-operations.h"
#include "caja-autorun.h"
#include "caja-program-choosing.h"
#include "caja-open-with-dialog.h"
#include "caja-desktop-icon-file.h"
#include "caja-file-utilities.h"

/* GTK4: gtk_icon_theme_load_surface() was removed along with
 * GtkIconInfo.  Look up a GtkIconPaintable and rasterize the
 * underlying icon file to a cairo surface.
 * TODO: replace with a GdkPaintable/GtkPicture-based approach. */
static cairo_surface_t *
caja_autorun_icon_theme_load_surface (GtkIconTheme          *icon_theme,
                                      const gchar           *icon_name,
                                      gint                   size,
                                      gint                   scale,
                                      gpointer              direction,
                                      GtkIconLookupFlags     flags,
                                      GError               **error)
{
    GtkIconPaintable *paintable;
    GdkPixbuf *pixbuf = NULL;
    cairo_surface_t *surface = NULL;
    GFile *file;
    char *path;

    (void) direction;
    (void) error;

    paintable = gtk_icon_theme_lookup_icon (icon_theme,
                                            icon_name,
                                            NULL,
                                            size,
                                            scale,
                                            GTK_TEXT_DIR_NONE,
                                            flags);
    if (paintable == NULL)
        return NULL;

    file = gtk_icon_paintable_get_file (paintable);
    if (file != NULL)
    {
        path = g_file_get_path (file);
        if (path != NULL)
        {
            pixbuf = gdk_pixbuf_new_from_file_at_scale (path,
                                                        size * scale,
                                                        size * scale,
                                                        TRUE,
                                                        NULL);
            g_free (path);
        }
    }

    if (pixbuf != NULL)
    {
        surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, 1, NULL);
        g_object_unref (pixbuf);
    }

    g_object_unref (paintable);
    return surface;
}

#define gtk_icon_theme_load_surface caja_autorun_icon_theme_load_surface

enum
{
    AUTORUN_ASK,
    AUTORUN_IGNORE,
    AUTORUN_APP,
    AUTORUN_OPEN_FOLDER,
    AUTORUN_SEP,
    AUTORUN_OTHER_APP,
};

/* GListStore items must be GObjects; a boxed type makes
 * g_list_store_new() fail its g_type_is_a(item_type, G_TYPE_OBJECT)
 * assertion, leaving a NULL store. */
typedef struct
{
    GObject parent;
    GdkPaintable *icon;
    char *name;
    GAppInfo *app_info;
    char *x_content_type;
    int type;
} CajaAutorunItem;

typedef struct
{
    GObjectClass parent_class;
} CajaAutorunItemClass;

GType caja_autorun_item_get_type (void);

static void caja_autorun_item_init (CajaAutorunItem *item);
static void caja_autorun_item_class_init (CajaAutorunItemClass *klass);

G_DEFINE_TYPE (CajaAutorunItem, caja_autorun_item, G_TYPE_OBJECT)

static void
caja_autorun_item_dispose (GObject *object)
{
    CajaAutorunItem *item = (CajaAutorunItem *) object;

    g_clear_object (&item->icon);
    g_clear_object (&item->app_info);
    g_free (item->x_content_type);

    G_OBJECT_CLASS (caja_autorun_item_parent_class)->dispose (object);
}

static void
caja_autorun_item_finalize (GObject *object)
{
    CajaAutorunItem *item = (CajaAutorunItem *) object;

    g_free (item->name);

    G_OBJECT_CLASS (caja_autorun_item_parent_class)->finalize (object);
}

static void
caja_autorun_item_init (CajaAutorunItem *item)
{
}

static void
caja_autorun_item_class_init (CajaAutorunItemClass *klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

    gobject_class->dispose = caja_autorun_item_dispose;
    gobject_class->finalize = caja_autorun_item_finalize;
}

static CajaAutorunItem *
caja_autorun_item_new (GdkPaintable *icon,
                       const char *name,
                       GAppInfo *app_info,
                       const char *x_content_type,
                       int type)
{
    CajaAutorunItem *item = g_object_new (caja_autorun_item_get_type (), NULL);

    item->icon = icon ? g_object_ref (icon) : NULL;
    item->name = g_strdup (name);
    item->app_info = app_info ? g_object_ref (app_info) : NULL;
    item->x_content_type = g_strdup (x_content_type);
    item->type = type;

    return item;
}

static gboolean should_autorun_mount (GMount *mount);

static void caja_autorun_rebuild_combo_box (GtkWidget *combo_box);

void
caja_autorun_get_preferences (const char *x_content_type,
                              gboolean *pref_start_app,
                              gboolean *pref_ignore,
                              gboolean *pref_open_folder)
{
    char **x_content_start_app;
    char **x_content_ignore;
    char **x_content_open_folder;

    g_return_if_fail (pref_start_app != NULL);
    g_return_if_fail (pref_ignore != NULL);
    g_return_if_fail (pref_open_folder != NULL);

    *pref_start_app = FALSE;
    *pref_ignore = FALSE;
    *pref_open_folder = FALSE;
    x_content_start_app = g_settings_get_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_START_APP);
    x_content_ignore = g_settings_get_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_IGNORE);
    x_content_open_folder = g_settings_get_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_OPEN_FOLDER);
    if (x_content_start_app != NULL)
    {
        *pref_start_app = eel_g_strv_find (x_content_start_app, x_content_type) != -1;
    }
    if (x_content_ignore != NULL)
    {
        *pref_ignore = eel_g_strv_find (x_content_ignore, x_content_type) != -1;
    }
    if (x_content_open_folder != NULL)
    {
        *pref_open_folder = eel_g_strv_find (x_content_open_folder, x_content_type) != -1;
    }
    g_strfreev (x_content_ignore);
    g_strfreev (x_content_start_app);
    g_strfreev (x_content_open_folder);
}

static void
remove_elem_from_str_array (char **v, const char *s)
{
    int n, m;

    if (v == NULL)
    {
        return;
    }

    for (n = 0; v[n] != NULL; n++)
    {
        if (strcmp (v[n], s) == 0)
        {
            for (m = n + 1; v[m] != NULL; m++)
            {
                v[m - 1] = v[m];
            }
            v[m - 1] = NULL;
            n--;
        }
    }
}

static char **
add_elem_to_str_array (char **v, const char *s)
{
    guint len;
    char **r;

    len = v != NULL ? g_strv_length (v) : 0;
    r = g_new0 (char *, len + 2);

    if (v)
        memcpy (r, v, len * sizeof (char *));

    r[len] = g_strdup (s);
    r[len+1] = NULL;
    g_free (v);

    return r;
}

void
caja_autorun_set_preferences (const char *x_content_type,
                              gboolean pref_start_app,
                              gboolean pref_ignore,
                              gboolean pref_open_folder)
{
    char **x_content_start_app;
    char **x_content_ignore;
    char **x_content_open_folder;

    g_assert (x_content_type != NULL);

    x_content_start_app = g_settings_get_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_START_APP);
    x_content_ignore = g_settings_get_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_IGNORE);
    x_content_open_folder = g_settings_get_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_OPEN_FOLDER);

    remove_elem_from_str_array (x_content_start_app, x_content_type);
    if (pref_start_app)
    {
        x_content_start_app = add_elem_to_str_array (x_content_start_app, x_content_type);
    }
    g_settings_set_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_START_APP, (const gchar * const*) x_content_start_app);

    remove_elem_from_str_array (x_content_ignore, x_content_type);
    if (pref_ignore)
    {
        x_content_ignore = add_elem_to_str_array (x_content_ignore, x_content_type);
    }
    g_settings_set_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_IGNORE, (const gchar * const*) x_content_ignore);

    remove_elem_from_str_array (x_content_open_folder, x_content_type);
    if (pref_open_folder)
    {
        x_content_open_folder = add_elem_to_str_array (x_content_open_folder, x_content_type);
    }
    g_settings_set_strv (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_X_CONTENT_OPEN_FOLDER, (const gchar * const*) x_content_open_folder);

    g_strfreev (x_content_open_folder);
    g_strfreev (x_content_ignore);
    g_strfreev (x_content_start_app);

}

typedef struct
{
    guint changed_signal_id;
    GtkWidget *combo_box;

    char *x_content_type;
    gboolean include_ask;
    gboolean include_open_with_other_app;

    gboolean update_settings;
    CajaAutorunComboBoxChanged changed_cb;
    gpointer user_data;

    gboolean other_application_selected;
} CajaAutorunComboBoxData;

static void
caja_autorun_combobox_data_destroy (CajaAutorunComboBoxData *data)
{
    /* signal handler may be automatically disconnected by destroying the widget */
    if (g_signal_handler_is_connected (G_OBJECT (data->combo_box), data->changed_signal_id))
    {
        g_signal_handler_disconnect (G_OBJECT (data->combo_box), data->changed_signal_id);
    }
    g_free (data->x_content_type);
    g_free (data);
}

static void
other_application_selected (CajaOpenWithDialog *dialog,
                            GAppInfo *app_info,
                            CajaAutorunComboBoxData *data)
{
    if (data->changed_cb != NULL)
    {
        data->changed_cb (TRUE, FALSE, FALSE, app_info, data->user_data);
    }
    if (data->update_settings)
    {
        caja_autorun_set_preferences (data->x_content_type, TRUE, FALSE, FALSE);
        g_app_info_set_as_default_for_type (app_info,
                                            data->x_content_type,
                                            NULL);
        data->other_application_selected = TRUE;
    }

    /* rebuild so we include and select the new application in the list */
    caja_autorun_rebuild_combo_box (data->combo_box);
}

static void
handle_dialog_closure (CajaAutorunComboBoxData *data)
{
    if (!data->other_application_selected)
    {
        /* reset combo box so we don't linger on "Open with other Application..." */
        caja_autorun_rebuild_combo_box (data->combo_box);
    }
}

static void
dialog_response_cb (GtkDialog *dialog,
                    gint response,
                    CajaAutorunComboBoxData *data)
{
    handle_dialog_closure (data);
}

static void
dialog_destroy_cb (GtkWidget *object,
                   CajaAutorunComboBoxData *data)
{
    handle_dialog_closure (data);
}

static void
combo_box_changed (GtkDropDown *drop_down,
                   GParamSpec *pspec,
                   CajaAutorunComboBoxData *data)
{
    GListModel *model;
    CajaAutorunItem *item;
    GAppInfo *app_info;
    char *x_content_type;
    int type;
    guint pos;

    (void) pspec;

    model = gtk_drop_down_get_model (GTK_DROP_DOWN (drop_down));
    pos = gtk_drop_down_get_selected (GTK_DROP_DOWN (drop_down));
    if (model == NULL || pos == GTK_INVALID_LIST_POSITION)
    {
        return;
    }

    item = g_list_model_get_item (model, pos);
    if (item == NULL)
    {
        return;
    }

    app_info = item->app_info ? g_object_ref (item->app_info) : NULL;
    x_content_type = g_strdup (item->x_content_type);
    type = item->type;
    g_object_unref (item);

    switch (type)
    {
    case AUTORUN_ASK:
        if (data->changed_cb != NULL)
        {
            data->changed_cb (TRUE, FALSE, FALSE, NULL, data->user_data);
        }
        if (data->update_settings)
        {
            caja_autorun_set_preferences (x_content_type, FALSE, FALSE, FALSE);
        }
        break;
    case AUTORUN_IGNORE:
        if (data->changed_cb != NULL)
        {
            data->changed_cb (FALSE, TRUE, FALSE, NULL, data->user_data);
        }
        if (data->update_settings)
        {
            caja_autorun_set_preferences (x_content_type, FALSE, TRUE, FALSE);
        }
        break;
    case AUTORUN_OPEN_FOLDER:
        if (data->changed_cb != NULL)
        {
            data->changed_cb (FALSE, FALSE, TRUE, NULL, data->user_data);
        }
        if (data->update_settings)
        {
            caja_autorun_set_preferences (x_content_type, FALSE, FALSE, TRUE);
        }
        break;

    case AUTORUN_APP:
        if (data->changed_cb != NULL)
        {
            /* TODO TODO?? */
            data->changed_cb (TRUE, FALSE, FALSE, app_info, data->user_data);
        }
        if (data->update_settings)
        {
            caja_autorun_set_preferences (x_content_type, TRUE, FALSE, FALSE);
            g_app_info_set_as_default_for_type (app_info,
                                                x_content_type,
                                                NULL);
        }
        break;

    case AUTORUN_OTHER_APP:
    {
        GtkWidget *dialog;

        data->other_application_selected = FALSE;

        dialog = caja_add_application_dialog_new (NULL, x_content_type);
        gtk_window_set_transient_for (GTK_WINDOW (dialog),
                                      GTK_WINDOW (gtk_widget_get_toplevel (GTK_WIDGET (drop_down))));
        g_signal_connect (dialog, "application_selected",
                          G_CALLBACK (other_application_selected),
                          data);
        g_signal_connect (dialog, "response",
                          G_CALLBACK (dialog_response_cb), data);
        g_signal_connect (dialog, "destroy",
                          G_CALLBACK (dialog_destroy_cb), data);
        gtk_widget_set_visible (GTK_WIDGET (dialog), TRUE);

        break;
    }

    }

    if (app_info != NULL)
    {
        g_object_unref (app_info);
    }
    g_free (x_content_type);
}

static void
caja_autorun_rebuild_combo_box (GtkWidget *combo_box)
{
    CajaAutorunComboBoxData *data;
    char *x_content_type;

    data = g_object_get_data (G_OBJECT (combo_box), "caja_autorun_combobox_data");
    if (data == NULL)
    {
        g_warning ("no 'caja_autorun_combobox_data' data!");
        return;
    }

    x_content_type = g_strdup (data->x_content_type);
    caja_autorun_prepare_combo_box (combo_box,
                                    x_content_type,
                                    data->include_ask,
                                    data->include_open_with_other_app,
                                    data->update_settings,
                                    data->changed_cb,
                                    data->user_data);
    g_free (x_content_type);
}

/* TODO: we need some kind of way to remove user-defined associations,
 * e.g. the result of "Open with other Application...".
 *
 * However, this is a bit hard as
 * g_app_info_can_remove_supports_type() will always return TRUE
 * because we now have [Removed Applications] in the file
 * ~/.local/share/applications/mimeapps.list.
 *
 * We need the API outlined in
 *
 *  https://bugzilla.gnome.org/show_bug.cgi?id=545350
 *
 * to do this.
 *
 * Now, there's also the question about what the UI would look like
 * given this API. Ideally we'd include a small button on the right
 * side of the combo box that the user can press to delete an
 * association, e.g.:
 *
 *  +-------------------------------------+
 *  | Ask what to do                      |
 *  | Do Nothing                          |
 *  | Open Folder                         |
 *  +-------------------------------------+
 *  | Open Rhythmbox Music Player         |
 *  | Open Audio CD Extractor             |
 *  | Open Banshee Media Player           |
 *  | Open Frobnicator App            [x] |
 *  +-------------------------------------+
 *  | Open with other Application...      |
 *  +-------------------------------------+
 *
 * where "Frobnicator App" have been set up using "Open with other
 * Application...". However this is not accessible (which is a
 * GTK+ issue) but probably not a big deal.
 *
 * And we only want show these buttons (e.g. [x]) for associations with
 * GAppInfo instances that are deletable.
 */

static GdkPaintable *
caja_autorun_lookup_paintable (const char *icon_name,
                               int         size,
                               int         scale)
{
    GtkIconPaintable *paintable;

    paintable = gtk_icon_theme_lookup_icon (gtk_icon_theme_get_default (),
                                            icon_name,
                                            NULL,
                                            size,
                                            scale,
                                            GTK_TEXT_DIR_NONE,
                                            0);
    return paintable ? GDK_PAINTABLE (paintable) : NULL;
}

static void combo_factory_setup (GtkListItemFactory *factory,
                                 GtkListItem          *list_item,
                                 gpointer              user_data);
static void combo_factory_bind (GtkListItemFactory *factory,
                                GtkListItem          *list_item,
                                gpointer              user_data);
static void combo_factory_unbind (GtkListItemFactory *factory,
                                  GtkListItem          *list_item,
                                  gpointer              user_data);

static GtkListItemFactory *
create_combo_factory (void)
{
    GtkListItemFactory *factory;

    factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (factory, "setup", G_CALLBACK (combo_factory_setup), NULL);
    g_signal_connect (factory, "bind", G_CALLBACK (combo_factory_bind), NULL);
    g_signal_connect (factory, "unbind", G_CALLBACK (combo_factory_unbind), NULL);

    return factory;
}

static void
combo_factory_setup (GtkListItemFactory *factory,
                     GtkListItem              *list_item,
                     gpointer                  user_data)
{
    GtkWidget *box;
    GtkWidget *icon;
    GtkWidget *label;

    (void) factory;
    (void) user_data;

    box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_hexpand (box, FALSE);

    icon = gtk_image_new ();
    gtk_widget_set_valign (icon, GTK_ALIGN_CENTER);
    gtk_box_append (GTK_BOX (box), icon);

    label = gtk_label_new (NULL);
    gtk_label_set_xalign (GTK_LABEL (label), 0);
    gtk_box_append (GTK_BOX (box), label);

    gtk_list_item_set_child (GTK_LIST_ITEM (list_item), box);
    g_object_set_data (G_OBJECT (list_item), "caja-autorun-icon", icon);
    g_object_set_data (G_OBJECT (list_item), "caja-autorun-label", label);
}

static void
combo_factory_bind (GtkListItemFactory *factory,
                    GtkListItem              *list_item,
                    gpointer                  user_data)
{
    CajaAutorunItem *item;
    GtkWidget *icon;
    GtkWidget *label;

    (void) factory;
    (void) user_data;

    item = gtk_list_item_get_item (GTK_LIST_ITEM (list_item));
    icon = g_object_get_data (G_OBJECT (list_item), "caja-autorun-icon");
    label = g_object_get_data (G_OBJECT (list_item), "caja-autorun-label");

    if (item == NULL)
    {
        gtk_image_set_from_paintable (GTK_IMAGE (icon), NULL);
        gtk_label_set_label (GTK_LABEL (label), "");
        return;
    }

    if (item->icon)
        gtk_image_set_from_paintable (GTK_IMAGE (icon), item->icon);
    else if (item->app_info)
        gtk_image_set_from_gicon (GTK_IMAGE (icon), g_app_info_get_icon (item->app_info));
    else
        gtk_image_set_from_paintable (GTK_IMAGE (icon), NULL);

    gtk_label_set_label (GTK_LABEL (label), item->name ? item->name : "");
}

static void
combo_factory_unbind (GtkListItemFactory *factory,
                      GtkListItem              *list_item,
                      gpointer                  user_data)
{
    GtkWidget *icon;
    GtkWidget *label;

    (void) factory;
    (void) user_data;

    icon = g_object_get_data (G_OBJECT (list_item), "caja-autorun-icon");
    label = g_object_get_data (G_OBJECT (list_item), "caja-autorun-label");

    gtk_image_set_from_paintable (GTK_IMAGE (icon), NULL);
    gtk_label_set_label (GTK_LABEL (label), NULL);
}

void
caja_autorun_prepare_combo_box (GtkWidget *combo_box,
                                const char *x_content_type,
                                gboolean include_ask,
                                gboolean include_open_with_other_app,
                                gboolean update_settings,
                                CajaAutorunComboBoxChanged changed_cb,
                                gpointer user_data)
{
    GList *app_info_list;
    GAppInfo *default_app_info;
    GListStore *store;
    GtkDropDown *drop_down;
    int icon_size, icon_scale;
    int set_active;
    int num_apps;
    gboolean pref_ask;
    gboolean pref_start_app;
    gboolean pref_ignore;
    gboolean pref_open_folder;
    CajaAutorunComboBoxData *data;
    gboolean new_data;
    guint index;

    caja_autorun_get_preferences (x_content_type, &pref_start_app, &pref_ignore, &pref_open_folder);
    pref_ask = !pref_start_app && !pref_ignore && !pref_open_folder;

    icon_size = caja_get_icon_size_for_stock_size (GTK_ICON_SIZE_MENU);
    icon_scale = gtk_widget_get_scale_factor (combo_box);

    set_active = -1;
    data = NULL;
    new_data = TRUE;

    app_info_list = g_app_info_get_all_for_type (x_content_type);
    default_app_info = g_app_info_get_default_for_type (x_content_type, FALSE);
    num_apps = g_list_length (app_info_list);

    drop_down = GTK_DROP_DOWN (combo_box);

    /* Replace any previous model, freeing its items */
    {
        GListModel *old_model = gtk_drop_down_get_model (drop_down);
        if (old_model != NULL)
        {
            guint n = g_list_model_get_n_items (old_model);
            guint i;

            for (i = 0; i < n; i++)
            {
                CajaAutorunItem *item = g_list_model_get_item (old_model, i);
                g_object_unref (item);
            }
        }
    }

    store = g_list_store_new (caja_autorun_item_get_type ());
    {
        GtkListItemFactory *factory = create_combo_factory ();
        gtk_drop_down_set_factory (drop_down, factory);
        g_object_unref (factory);
    }
    gtk_drop_down_set_model (drop_down, G_LIST_MODEL (store));
    g_object_unref (store);

    index = 0;

    /* no apps installed */
    if (num_apps == 0)
    {
        CajaAutorunItem *item;
        GdkPaintable *paintable;

        paintable = caja_autorun_lookup_paintable ("dialog-error", icon_size, icon_scale);
        item = caja_autorun_item_new (paintable, _("No applications found"), NULL, x_content_type, AUTORUN_ASK);
        g_clear_object (&paintable);
        g_list_store_append (store, item);
        g_object_unref (item);
    }
    else
    {
        if (include_ask)
        {
            CajaAutorunItem *item;
            GdkPaintable *paintable = caja_autorun_lookup_paintable ("dialog-question", icon_size, icon_scale);

            item = caja_autorun_item_new (paintable, _("Ask what to do"), NULL, x_content_type, AUTORUN_ASK);
            g_clear_object (&paintable);
            g_list_store_append (store, item);
            g_object_unref (item);
            index++;
        }

        {
            CajaAutorunItem *item;
            GdkPaintable *paintable = caja_autorun_lookup_paintable ("window-close", icon_size, icon_scale);

            item = caja_autorun_item_new (paintable, _("Do Nothing"), NULL, x_content_type, AUTORUN_IGNORE);
            g_clear_object (&paintable);
            g_list_store_append (store, item);
            g_object_unref (item);
            index++;
        }

        {
            CajaAutorunItem *item;
            GdkPaintable *paintable = caja_autorun_lookup_paintable ("folder-open", icon_size, icon_scale);

            item = caja_autorun_item_new (paintable, _("Open Folder"), NULL, x_content_type, AUTORUN_OPEN_FOLDER);
            g_clear_object (&paintable);
            g_list_store_append (store, item);
            g_object_unref (item);
            index++;
        }

        {
            GList *l;

            for (l = app_info_list; l != NULL; l = l->next)
            {
                GAppInfo *app_info = l->data;
                char *open_string;
                CajaAutorunItem *item;

                /* we deliberately ignore should_show because some apps might want
                 * to install special handlers that should be hidden in the regular
                 * application launcher menus
                 */

                open_string = g_strdup_printf (_("Open %s"), g_app_info_get_display_name (app_info));

                item = caja_autorun_item_new (NULL, open_string, app_info, x_content_type, AUTORUN_APP);
                g_free (open_string);
                g_list_store_append (store, item);
                g_object_unref (item);

                if (g_app_info_equal (app_info, default_app_info))
                {
                    set_active = index;
                }
                index++;
            }
        }
    }

    if (include_open_with_other_app)
    {
        CajaAutorunItem *item;
        GdkPaintable *paintable = caja_autorun_lookup_paintable ("application-x-executable", icon_size, icon_scale);

        item = caja_autorun_item_new (paintable, _("Open with other Application..."), NULL, x_content_type, AUTORUN_OTHER_APP);
        g_clear_object (&paintable);
        g_list_store_append (store, item);
        g_object_unref (item);
        index++;
    }

    g_list_free_full (app_info_list, g_object_unref);
    if (default_app_info != NULL)
    {
        g_object_unref (default_app_info);
    }

    /* Set selection */
    if (num_apps == 0)
    {
        gtk_drop_down_set_selected (drop_down, 0);
        gtk_widget_set_sensitive (combo_box, FALSE);
    }
    else
    {
        gtk_widget_set_sensitive (combo_box, TRUE);
        if (pref_ask && include_ask)
        {
            gtk_drop_down_set_selected (drop_down, 0);
        }
        else if (pref_ignore)
        {
            gtk_drop_down_set_selected (drop_down, include_ask ? 1 : 0);
        }
        else if (pref_open_folder)
        {
            gtk_drop_down_set_selected (drop_down, include_ask ? 2 : 1);
        }
        else if (set_active != -1)
        {
            gtk_drop_down_set_selected (drop_down, set_active);
        }
        else
        {
            gtk_drop_down_set_selected (drop_down, include_ask ? 1 : 0);
        }

        /* See if we have an old data around */
        data = g_object_get_data (G_OBJECT (combo_box), "caja_autorun_combobox_data");
        if (data)
        {
            new_data = FALSE;
            g_free (data->x_content_type);
        }
        else
        {
            data = g_new0 (CajaAutorunComboBoxData, 1);
        }

        data->x_content_type = g_strdup (x_content_type);
        data->include_ask = include_ask;
        data->include_open_with_other_app = include_open_with_other_app;
        data->update_settings = update_settings;
        data->changed_cb = changed_cb;
        data->user_data = user_data;
        data->combo_box = combo_box;
        if (data->changed_signal_id == 0)
        {
            data->changed_signal_id = g_signal_connect (G_OBJECT (combo_box),
                                      "notify::selected",
                                      G_CALLBACK (combo_box_changed),
                                      data);
        }
    }

    if (new_data)
    {
        g_object_set_data_full (G_OBJECT (combo_box),
                                "caja_autorun_combobox_data",
                                data,
                                (GDestroyNotify) caja_autorun_combobox_data_destroy);
    }
}

static gboolean
is_shift_pressed (void)
{
    GdkDisplay *display;
    GdkSeat *seat;
    GdkDevice *device;

    display = gdk_display_get_default ();
    seat = display ? gdk_display_get_default_seat (display) : NULL;
    device = seat ? gdk_seat_get_pointer (seat) : NULL;

    return device != NULL &&
           (gdk_device_get_modifier_state (device) & GDK_SHIFT_MASK) != 0;
}

enum
{
    AUTORUN_DIALOG_RESPONSE_EJECT = 0
};

typedef struct
{
    GtkWidget *dialog;

    GMount *mount;
    gboolean should_eject;

    gboolean selected_ignore;
    gboolean selected_open_folder;
    GAppInfo *selected_app;

    gboolean remember;

    char *x_content_type;

    CajaAutorunOpenWindow open_window_func;
    gpointer user_data;
} AutorunDialogData;

void
caja_autorun_launch_for_mount (GMount *mount, GAppInfo *app_info)
{
    GFile *root;
    CajaFile *file;
    GList *files;

    root = g_mount_get_root (mount);
    file = caja_file_get (root);
    g_object_unref (root);
    files = g_list_append (NULL, file);
    caja_launch_application (app_info,
                             files,
                             NULL); /* TODO: what to set here? */
    g_object_unref (file);
    g_list_free (files);
}

static void autorun_dialog_mount_unmounted (GMount *mount, AutorunDialogData *data);

static void
autorun_dialog_destroy (AutorunDialogData *data)
{
    g_signal_handlers_disconnect_by_func (G_OBJECT (data->mount),
                                          G_CALLBACK (autorun_dialog_mount_unmounted),
                                          data);

    gtk_widget_destroy (GTK_WIDGET (data->dialog));
    if (data->selected_app != NULL)
    {
        g_object_unref (data->selected_app);
    }
    g_object_unref (data->mount);
    g_free (data->x_content_type);
    g_free (data);
}

static void
autorun_dialog_mount_unmounted (GMount *mount, AutorunDialogData *data)
{
    /* remove the dialog if the media is unmounted */
    autorun_dialog_destroy (data);
}

static void
autorun_dialog_response (GtkDialog *dialog, gint response, AutorunDialogData *data)
{
    switch (response)
    {
    case AUTORUN_DIALOG_RESPONSE_EJECT:
        caja_file_operations_unmount_mount (GTK_WINDOW (dialog),
                                            data->mount,
                                            data->should_eject,
                                            FALSE);
        break;

    case GTK_RESPONSE_NONE:
        /* window was closed */
        break;
    case GTK_RESPONSE_CANCEL:
        break;
    case GTK_RESPONSE_OK:
        /* do the selected action */

        if (data->remember)
        {
            /* make sure we don't ask again */
            caja_autorun_set_preferences (data->x_content_type, TRUE, data->selected_ignore, data->selected_open_folder);
            if (!data->selected_ignore && !data->selected_open_folder && data->selected_app != NULL)
            {
                g_app_info_set_as_default_for_type (data->selected_app,
                                                    data->x_content_type,
                                                    NULL);
            }
        }
        else
        {
            /* make sure we do ask again */
            caja_autorun_set_preferences (data->x_content_type, FALSE, FALSE, FALSE);
        }

        if (!data->selected_ignore && !data->selected_open_folder && data->selected_app != NULL)
        {
            caja_autorun_launch_for_mount (data->mount, data->selected_app);
        }
        else if (!data->selected_ignore && data->selected_open_folder)
        {
            if (data->open_window_func != NULL)
                data->open_window_func (data->mount, data->user_data);
        }
        break;
    }

    autorun_dialog_destroy (data);
}

static void
autorun_combo_changed (gboolean selected_ask,
                       gboolean selected_ignore,
                       gboolean selected_open_folder,
                       GAppInfo *selected_app,
                       gpointer user_data)
{
    AutorunDialogData *data = user_data;

    if (data->selected_app != NULL)
    {
        g_object_unref (data->selected_app);
    }
    data->selected_app = selected_app != NULL ? g_object_ref (selected_app) : NULL;
    data->selected_ignore = selected_ignore;
    data->selected_open_folder = selected_open_folder;
}

static void
autorun_always_toggled (GtkToggleButton *togglebutton, AutorunDialogData *data)
{
    data->remember = gtk_toggle_button_get_active (togglebutton);
}

static gboolean
combo_box_enter_ok (GtkWidget *togglebutton, GdkEventKey *event, GtkDialog *dialog)
{
    if (event->keyval == GDK_KEY_KP_Enter || event->keyval == GDK_KEY_Return)
    {
        gtk_dialog_response (dialog, GTK_RESPONSE_OK);
        return TRUE;
    }
    return FALSE;
}

/* returns TRUE if a folder window should be opened */
static gboolean
do_autorun_for_content_type (GMount *mount, const char *x_content_type, CajaAutorunOpenWindow open_window_func, gpointer user_data)
{
    AutorunDialogData *data;
    GtkWidget *dialog;
    GtkWidget *hbox;
    GtkWidget *vbox;
    GtkWidget *label;
    GtkWidget *combo_box;
    GtkWidget *always_check_button;
    GtkWidget *eject_button;
    GtkWidget *image;
    GtkWidget *action_area;
    char *markup;
    char *content_description;
    char *mount_name;
    GIcon *icon;
    GdkPixbuf *pixbuf;
    cairo_surface_t *surface;
    CajaIconInfo *icon_info;
    int icon_size, icon_scale;
    gboolean user_forced_dialog;
    gboolean pref_ask;
    gboolean pref_start_app;
    gboolean pref_ignore;
    gboolean pref_open_folder;
    char *media_greeting;
    gboolean ret;

    ret = FALSE;
    mount_name = NULL;

    if (g_content_type_is_a (x_content_type, "x-content/win32-software"))
    {
        /* don't pop up the dialog anyway if the content type says
         * windows software.
         */
        goto out;
    }

    user_forced_dialog = is_shift_pressed ();

    caja_autorun_get_preferences (x_content_type, &pref_start_app, &pref_ignore, &pref_open_folder);
    pref_ask = !pref_start_app && !pref_ignore && !pref_open_folder;

    if (user_forced_dialog)
    {
        goto show_dialog;
    }

    if (!pref_ask && !pref_ignore && !pref_open_folder)
    {
        GAppInfo *app_info;
        app_info = g_app_info_get_default_for_type (x_content_type, FALSE);
        if (app_info != NULL)
        {
            caja_autorun_launch_for_mount (mount, app_info);
        }
        goto out;
    }

    if (pref_open_folder)
    {
        ret = TRUE;
        goto out;
    }

    if (pref_ignore)
    {
        goto out;
    }

show_dialog:

    mount_name = g_mount_get_name (mount);

    dialog = gtk_dialog_new ();

    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_pack_start (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))), hbox, TRUE, TRUE, 0);
    gtk_container_set_border_width (GTK_CONTAINER (hbox), 12);

    icon = g_mount_get_icon (mount);
    icon_size = caja_get_icon_size_for_stock_size (GTK_ICON_SIZE_DIALOG);
    icon_scale = gtk_widget_get_scale_factor (dialog);
    icon_info = caja_icon_info_lookup (icon, icon_size, icon_scale);
    pixbuf = caja_icon_info_get_pixbuf_at_size (icon_info, icon_size);
    surface = caja_icon_info_get_surface_at_size (icon_info, icon_size);
    g_object_unref (icon_info);
    g_object_unref (icon);
    image = gtk_image_new_from_surface (surface);
    gtk_widget_set_halign (image, GTK_ALIGN_CENTER);
    gtk_widget_set_valign (image, GTK_ALIGN_START);
    gtk_box_pack_start (GTK_BOX (hbox), image, TRUE, TRUE, 0);
    /* also use the icon on the dialog */
    gtk_window_set_title (GTK_WINDOW (dialog), mount_name);
    gtk_window_set_icon (GTK_WINDOW (dialog), pixbuf);
    gtk_window_set_position (GTK_WINDOW (dialog), GTK_WIN_POS_CENTER);
    g_object_unref (pixbuf);
    cairo_surface_destroy (surface);

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_pack_start (GTK_BOX (hbox), vbox, TRUE, TRUE, 0);

    label = gtk_label_new (NULL);

    /* Customize greeting for well-known x-content types */
    if (strcmp (x_content_type, "x-content/audio-cdda") == 0)
    {
        media_greeting = _("You have just inserted an Audio CD.");
    }
    else if (strcmp (x_content_type, "x-content/audio-dvd") == 0)
    {
        media_greeting = _("You have just inserted an Audio DVD.");
    }
    else if (strcmp (x_content_type, "x-content/video-dvd") == 0)
    {
        media_greeting = _("You have just inserted a Video DVD.");
    }
    else if (strcmp (x_content_type, "x-content/video-vcd") == 0)
    {
        media_greeting = _("You have just inserted a Video CD.");
    }
    else if (strcmp (x_content_type, "x-content/video-svcd") == 0)
    {
        media_greeting = _("You have just inserted a Super Video CD.");
    }
    else if (strcmp (x_content_type, "x-content/blank-cd") == 0)
    {
        media_greeting = _("You have just inserted a blank CD.");
    }
    else if (strcmp (x_content_type, "x-content/blank-dvd") == 0)
    {
        media_greeting = _("You have just inserted a blank DVD.");
    }
    else if (strcmp (x_content_type, "x-content/blank-bd") == 0)
    {
        media_greeting = _("You have just inserted a blank Blu-Ray disc.");
    }
    else if (strcmp (x_content_type, "x-content/blank-hddvd") == 0)
    {
        media_greeting = _("You have just inserted a blank HD DVD.");
    }
    else if (strcmp (x_content_type, "x-content/image-photocd") == 0)
    {
        media_greeting = _("You have just inserted a Photo CD.");
    }
    else if (strcmp (x_content_type, "x-content/image-picturecd") == 0)
    {
        media_greeting = _("You have just inserted a Picture CD.");
    }
    else if (strcmp (x_content_type, "x-content/image-dcf") == 0)
    {
        media_greeting = _("You have just inserted a medium with digital photos.");
    }
    else if (strcmp (x_content_type, "x-content/audio-player") == 0)
    {
        media_greeting = _("You have just inserted a digital audio player.");
    }
    else if (g_content_type_is_a (x_content_type, "x-content/software"))
    {
        media_greeting = _("You have just inserted a medium with software intended to be automatically started.");
    }
    else
    {
        /* fallback to generic greeting */
        media_greeting = _("You have just inserted a medium.");
    }
    markup = g_strdup_printf ("<big><b>%s %s</b></big>", media_greeting, _("Choose what application to launch."));
    gtk_label_set_markup (GTK_LABEL (label), markup);
    g_free (markup);
    gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
    gtk_label_set_max_width_chars (GTK_LABEL (label), 50);
    gtk_label_set_xalign (GTK_LABEL (label), 0);
    gtk_box_pack_start (GTK_BOX (vbox), label, TRUE, TRUE, 0);

    label = gtk_label_new (NULL);
    content_description = g_content_type_get_description (x_content_type);
    markup = g_strdup_printf (_("Select how to open \"%s\" and whether to perform this action in the future for other media of type \"%s\"."), mount_name, content_description);
    g_free (content_description);
    gtk_label_set_markup (GTK_LABEL (label), markup);
    g_free (markup);
    gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
    gtk_label_set_max_width_chars (GTK_LABEL (label), 50);
    gtk_label_set_xalign (GTK_LABEL (label), 0);
    gtk_box_pack_start (GTK_BOX (vbox), label, TRUE, TRUE, 0);

    data = g_new0 (AutorunDialogData, 1);
    data->dialog = dialog;
    data->mount = g_object_ref (mount);
    data->remember = !pref_ask;
    data->selected_ignore = pref_ignore;
    data->x_content_type = g_strdup (x_content_type);
    data->selected_app = g_app_info_get_default_for_type (x_content_type, FALSE);
    data->open_window_func = open_window_func;
    data->user_data = user_data;

    combo_box = gtk_drop_down_new (NULL, NULL);
    gtk_accessible_update_property (GTK_ACCESSIBLE (combo_box),
                                    GTK_ACCESSIBLE_PROPERTY_LABEL,
                                    _("Application to open this media"),
                                    -1);
    caja_autorun_prepare_combo_box (combo_box, x_content_type, FALSE, TRUE, FALSE, autorun_combo_changed, data);
    caja_compat_connect_key_press_dash (combo_box,
                                        G_CALLBACK (combo_box_enter_ok),
                                        dialog);

    gtk_box_pack_start (GTK_BOX (vbox), combo_box, TRUE, TRUE, 0);

    always_check_button = gtk_check_button_new_with_mnemonic (_("_Always perform this action"));
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (always_check_button), data->remember);
    g_signal_connect (G_OBJECT (always_check_button),
                      "toggled",
                      G_CALLBACK (autorun_always_toggled),
                      data);
    gtk_box_pack_start (GTK_BOX (vbox), always_check_button, TRUE, TRUE, 0);

    eel_dialog_add_button (GTK_DIALOG (dialog),
                           _("_Cancel"),
                           "process-stop",
                           GTK_RESPONSE_CANCEL);

    action_area = gtk_widget_get_parent (eel_dialog_add_button (GTK_DIALOG (dialog),
                                                                _("_OK"),
                                                                "gtk-ok",
                                                                GTK_RESPONSE_OK));

    gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);

    if (g_mount_can_eject (mount))
    {
        GtkWidget *eject_image;
        eject_button = gtk_button_new_with_mnemonic (_("_Eject"));
        surface = gtk_icon_theme_load_surface (gtk_icon_theme_get_default (),
                                               "media-eject",
                                               caja_get_icon_size_for_stock_size (GTK_ICON_SIZE_BUTTON),
                                               icon_scale,
                                               NULL,
                                               0,
                                               NULL);
        eject_image = gtk_image_new_from_surface (surface);
        cairo_surface_destroy (surface);
        gtk_button_set_image (GTK_BUTTON (eject_button), eject_image);
        data->should_eject = TRUE;
    }
    else
    {
        eject_button = gtk_button_new_with_mnemonic (_("_Unmount"));
        data->should_eject = FALSE;
    }
    gtk_dialog_add_action_widget (GTK_DIALOG (dialog), eject_button, AUTORUN_DIALOG_RESPONSE_EJECT);
    gtk_button_box_set_child_secondary (GTK_BUTTON_BOX (action_area), eject_button, TRUE);

    /* show the dialog */
    gtk_widget_set_visible (dialog, TRUE);

    g_signal_connect (G_OBJECT (dialog),
                      "response",
                      G_CALLBACK (autorun_dialog_response),
                      data);

    g_signal_connect (G_OBJECT (data->mount),
                      "unmounted",
                      G_CALLBACK (autorun_dialog_mount_unmounted),
                      data);

out:
    g_free (mount_name);
    return ret;
}

typedef struct
{
    GMount *mount;
    CajaAutorunOpenWindow open_window_func;
    gpointer user_data;
} AutorunData;

static void
autorun_guessed_content_type_callback (GObject *source_object,
                                       GAsyncResult *res,
                                       gpointer user_data)
{
    GError *error;
    char **guessed_content_type;
    AutorunData *data = user_data;
    gboolean open_folder;

    open_folder = FALSE;

    error = NULL;
    guessed_content_type = g_mount_guess_content_type_finish (G_MOUNT (source_object), res, &error);
    g_object_set_data_full (source_object,
                            "caja-content-type-cache",
                            g_strdupv (guessed_content_type),
                            (GDestroyNotify)g_strfreev);
    if (error != NULL)
    {
        g_warning ("Unabled to guess content type for mount: %s", error->message);
        g_error_free (error);
    }
    else
    {
        if (guessed_content_type != NULL && g_strv_length (guessed_content_type) > 0)
        {
            int n;
            for (n = 0; guessed_content_type[n] != NULL; n++)
            {
                if (do_autorun_for_content_type (data->mount, guessed_content_type[n],
                                                 data->open_window_func, data->user_data))
                {
                    open_folder = TRUE;
                }
            }
            g_strfreev (guessed_content_type);
        }
        else
        {
            if (g_settings_get_boolean (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTOMOUNT_OPEN))
                open_folder = TRUE;
        }
    }

    /* only open the folder once.. */
    if (open_folder && data->open_window_func != NULL)
    {
        data->open_window_func (data->mount, data->user_data);
    }

    g_object_unref (data->mount);
    g_free (data);
}

void
caja_autorun (GMount *mount, CajaAutorunOpenWindow open_window_func, gpointer user_data)
{
    AutorunData *data;

    if (!should_autorun_mount (mount) ||
            g_settings_get_boolean (caja_media_preferences, CAJA_PREFERENCES_MEDIA_AUTORUN_NEVER))
    {
        return;
    }

    data = g_new0 (AutorunData, 1);
    data->mount = g_object_ref (mount);
    data->open_window_func = open_window_func;
    data->user_data = user_data;

    g_mount_guess_content_type (mount,
                                FALSE,
                                NULL,
                                autorun_guessed_content_type_callback,
                                data);
}

typedef struct
{
    CajaAutorunGetContent callback;
    gpointer user_data;
} GetContentTypesData;

static void
get_types_cb (GObject *source_object,
              GAsyncResult *res,
              gpointer user_data)
{
    GetContentTypesData *data;
    char **types;

    data = user_data;
    types = g_mount_guess_content_type_finish (G_MOUNT (source_object), res, NULL);

    g_object_set_data_full (source_object,
                            "caja-content-type-cache",
                            g_strdupv (types),
                            (GDestroyNotify)g_strfreev);

    if (data->callback)
    {
        data->callback (types, data->user_data);
    }
    g_strfreev (types);
    g_free (data);
}

void
caja_autorun_get_x_content_types_for_mount_async (GMount *mount,
        CajaAutorunGetContent callback,
        GCancellable *cancellable,
        gpointer user_data)
{
    char **cached;
    GetContentTypesData *data;

    if (mount == NULL)
    {
        if (callback)
        {
            callback (NULL, user_data);
        }
        return;
    }

    cached = g_object_get_data (G_OBJECT (mount), "caja-content-type-cache");
    if (cached != NULL)
    {
        if (callback)
        {
            callback (cached, user_data);
        }
        return;
    }

    data = g_new (GetContentTypesData, 1);
    data->callback = callback;
    data->user_data = user_data;

    g_mount_guess_content_type (mount,
                                FALSE,
                                cancellable,
                                get_types_cb,
                                data);
}

char **
caja_autorun_get_cached_x_content_types_for_mount (GMount      *mount)
{
    char **cached;

    if (mount == NULL)
    {
        return NULL;
    }

    cached = g_object_get_data (G_OBJECT (mount), "caja-content-type-cache");
    if (cached != NULL)
    {
        return g_strdupv (cached);
    }

    return NULL;
}

static gboolean
remove_allow_volume (gpointer data)
{
    GVolume *volume = data;

    g_object_set_data (G_OBJECT (volume), "caja-allow-autorun", NULL);
    return FALSE;
}

void
caja_allow_autorun_for_volume (GVolume *volume)
{
    g_object_set_data (G_OBJECT (volume), "caja-allow-autorun", GINT_TO_POINTER (1));
}

#define INHIBIT_AUTORUN_SECONDS 10

void
caja_allow_autorun_for_volume_finish (GVolume *volume)
{
    if (g_object_get_data (G_OBJECT (volume), "caja-allow-autorun") != NULL)
    {
        g_timeout_add_seconds_full (0,
                                    INHIBIT_AUTORUN_SECONDS,
                                    remove_allow_volume,
                                    g_object_ref (volume),
                                    g_object_unref);
    }
}

static gboolean
should_skip_native_mount_root (GFile *root)
{
    char *path;
    gboolean should_skip;

    /* skip any mounts in hidden directory hierarchies */
    path = g_file_get_path (root);
    should_skip = strstr (path, "/.") != NULL;
    g_free (path);

    return should_skip;
}

static gboolean
should_autorun_mount (GMount *mount)
{
    GFile *root;
    GVolume *enclosing_volume;
    gboolean ignore_autorun;

    ignore_autorun = TRUE;
    enclosing_volume = g_mount_get_volume (mount);
    if (enclosing_volume != NULL)
    {
        if (g_object_get_data (G_OBJECT (enclosing_volume), "caja-allow-autorun") != NULL)
        {
            ignore_autorun = FALSE;
            g_object_set_data (G_OBJECT (enclosing_volume), "caja-allow-autorun", NULL);
        }
    }

    if (ignore_autorun)
    {
        if (enclosing_volume != NULL)
        {
            g_object_unref (enclosing_volume);
        }
        return FALSE;
    }

    root = g_mount_get_root (mount);

    /* only do autorun on local files or files where g_volume_should_automount() returns TRUE */
    ignore_autorun = TRUE;
    if ((g_file_is_native (root) && !should_skip_native_mount_root (root)) ||
            (enclosing_volume != NULL && g_volume_should_automount (enclosing_volume)))
    {
        ignore_autorun = FALSE;
    }
    if (enclosing_volume != NULL)
    {
        g_object_unref (enclosing_volume);
    }
    g_object_unref (root);

    return !ignore_autorun;
}
