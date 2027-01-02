/*
 * Copyright (C) 1999 Dave Camp <dave@davec.dhs.org>
 *
 * This program is free software; you can redistribute it and/or modify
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
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include <config.h>
#include <string.h>
#include <gtk/gtk.h>
#include <gio/gio.h>
#include "geyes.h"

#define GET_WIDGET(x) (GTK_WIDGET (gtk_builder_get_object (builder, (x))))
#define NUM_THEME_DIRECTORIES 2

static void
show_error (GtkWindow *parent, const gchar *summary, const gchar *detail)
{
    GtkAlertDialog *dialog = gtk_alert_dialog_new ("%s", summary);

    gtk_alert_dialog_set_detail (dialog, detail);
    gtk_alert_dialog_set_modal (dialog, TRUE);
    gtk_alert_dialog_show (dialog, parent);
}

static void
theme_item_setup (GtkListItem *list_item, gpointer user_data)
{
    GtkWidget *label = gtk_label_new (NULL);

    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_list_item_set_child (list_item, label);
}

static void
theme_item_bind (GtkListItem *list_item, gpointer user_data)
{
    GtkWidget *label = gtk_list_item_get_child (list_item);
    const gchar *name = gtk_list_item_get_item (list_item);

    gtk_label_set_text (GTK_LABEL (label), name);
}

static void
free_theme_paths (GPtrArray *paths)
{
    guint i;

    for (i = 0; i < paths->len; i++)
        g_free (g_ptr_array_index (paths, i));

    g_ptr_array_unref (paths);
}

static char *theme_directories[NUM_THEME_DIRECTORIES];

enum {
    COL_THEME_DIR = 0,
    COL_THEME_NAME,
    TOTAL_COLS
};

void
theme_dirs_create (void)
{
    static gboolean themes_created = FALSE;

    if (themes_created == TRUE)
        return;

    theme_directories[0] = g_build_filename (GEYES_THEMES_DIR, NULL);

    theme_directories[1] = g_build_filename (g_get_user_config_dir (), "nexaris",
                                             "geyes-themes", NULL);

    themes_created = TRUE;
}

static void
parse_theme_file (EyesApplet *eyes_applet,
                  FILE       *theme_file)
{
    gchar line_buf[512]; /* prolly overkill */
    gchar *token;

    /* A read error does not set EOF and leaves line_buf undefined. */
    while (fgets (line_buf, sizeof (line_buf), theme_file) != NULL) {
        token = strtok (line_buf, "=");
        if (token == NULL)
            continue;
        if (strncmp (token, "wall-thickness", strlen ("wall-thickness")) == 0) {
            token = strtok (NULL, "=");
            if (token != NULL)
                sscanf (token, "%d", &eyes_applet->wall_thickness);
        } else if (strncmp (token, "num-eyes", strlen ("num-eyes")) == 0) {
            token = strtok (NULL, "=");
            if (token != NULL)
                sscanf (token, "%" G_GSIZE_FORMAT, &eyes_applet->num_eyes);
            if (eyes_applet->num_eyes > MAX_EYES)
                eyes_applet->num_eyes = MAX_EYES;
        } else if (strncmp (token, "eye-pixmap", strlen ("eye-pixmap")) == 0) {
            token = strtok (NULL, "\"");
            token = strtok (NULL, "\"");
            if (token == NULL)
                continue;
            if (eyes_applet->eye_filename != NULL)
                g_free (eyes_applet->eye_filename);
            eyes_applet->eye_filename
                = g_build_filename (eyes_applet->theme_dir, token, NULL);
        } else if (strncmp (token, "pupil-pixmap", strlen ("pupil-pixmap")) == 0) {
            token = strtok (NULL, "\"");
            token = strtok (NULL, "\"");
            if (token == NULL)
                continue;
            if (eyes_applet->pupil_filename != NULL)
                g_free (eyes_applet->pupil_filename);
            eyes_applet->pupil_filename
                = g_build_filename (eyes_applet->theme_dir, token, NULL);
        }
    }
}

int
load_theme (EyesApplet  *eyes_applet,
            const gchar *theme_dir)
{
    FILE      *theme_file = NULL;
    gchar     *file_name;

    eyes_applet->theme_dir = g_strdup (theme_dir);

    file_name = g_build_filename (theme_dir, "config", NULL);
    /* fopen() succeeds on a directory. */
    if (!g_file_test (file_name, G_FILE_TEST_IS_REGULAR) ||
        (theme_file = fopen (file_name, "r")) == NULL) {
        g_free (eyes_applet->theme_dir);
        eyes_applet->theme_dir = g_build_filename (GEYES_THEMES_DIR, "Default-tiny", NULL);
        theme_file = fopen (GEYES_THEMES_DIR "Default-tiny/config", "r");
    }
    g_free (file_name);

    /* if it's still NULL we've got a major problem */
    if (theme_file == NULL) {
        show_error (GTK_WINDOW (eyes_applet->applet),
                    _("Can not launch the eyes applet."),
                    _("There was a fatal error while trying to load the theme."));

        gtk_widget_destroy (GTK_WIDGET (eyes_applet->applet));

        return FALSE;
    }

    parse_theme_file (eyes_applet, theme_file);
    fclose (theme_file);

    eyes_applet->theme_name = g_strdup (theme_dir);

    if (eyes_applet->eye_image)
        g_object_unref (eyes_applet->eye_image);

    eyes_applet->eye_image
        = gdk_pixbuf_new_from_file (eyes_applet->eye_filename,
                                    NULL);

    if (eyes_applet->pupil_image)
        g_object_unref (eyes_applet->pupil_image);

    eyes_applet->pupil_image
        = gdk_pixbuf_new_from_file (eyes_applet->pupil_filename,
                                    NULL);

    eyes_applet->eye_height = gdk_pixbuf_get_height (eyes_applet->eye_image);
    eyes_applet->eye_width = gdk_pixbuf_get_width (eyes_applet->eye_image);
    eyes_applet->pupil_height = gdk_pixbuf_get_height (eyes_applet->pupil_image);
    eyes_applet->pupil_width = gdk_pixbuf_get_width (eyes_applet->pupil_image);

    return TRUE;
}

static void
destroy_theme (EyesApplet *eyes_applet)
{
    /* Dunno about this - to unref or not to unref? */
    if (eyes_applet->eye_image != NULL) {
        g_object_unref (eyes_applet->eye_image);
        eyes_applet->eye_image = NULL;
    }
    if (eyes_applet->pupil_image != NULL) {
        g_object_unref (eyes_applet->pupil_image);
        eyes_applet->pupil_image = NULL;
    }

    g_free (eyes_applet->theme_dir);
    g_free (eyes_applet->theme_name);
}

static void
theme_selected_cb (GtkSingleSelection *selection,
                   GParamSpec *pspec,
                   gpointer          data)
{
    EyesApplet *eyes_applet = data;
    gpointer paths_data;
    gchar *theme;
    gint index;

    index = gtk_single_selection_get_selected (selection);
    if (index < 0)
        return;

    paths_data = g_object_get_data (G_OBJECT (eyes_applet->prop_box.pbox),
                                   "theme-paths");
    if (paths_data == NULL)
        return;

    theme = g_ptr_array_index ((GPtrArray *) paths_data, index);
    if (theme == NULL)
        return;

    if (!g_ascii_strncasecmp (theme, eyes_applet->theme_dir,
                              strlen (theme))) {
        return;
    }

    destroy_eyes (eyes_applet);
    destroy_theme (eyes_applet);
    load_theme (eyes_applet, theme);
    setup_eyes (eyes_applet);

    g_settings_set_string (eyes_applet->settings,
                           GEYES_SETTINGS_THEME_PATH_KEY,
                           theme);
}

static void
phelp_cb (GtkDialog *dialog)
{
    GError *error = NULL;

    gtk_show_uri_on_window (GTK_WINDOW (dialog), "help:nexaris-geyes/geyes-settings",
                            gtk_get_current_event_time (),
                            &error);

    if (error) {
        show_error (GTK_WINDOW (dialog),
                    _("There was an error displaying help"),
                    error->message);
        g_clear_error (&error);
    }
}

static void
presponse_cb (GtkDialog *dialog,
              gint       id,
              gpointer   data)
{
    EyesApplet *eyes_applet = data;
    if (id == GTK_RESPONSE_HELP) {
        phelp_cb (dialog);
        return;
    }

    gtk_widget_destroy (GTK_WIDGET (dialog));

    eyes_applet->prop_box.pbox = NULL;
}

void
properties_cb (GtkAction  *action,
               EyesApplet *eyes_applet)
{
    GtkBuilder *builder;
    GtkWidget *tree;
    GtkWidget *label;
    GtkStringList *model;
    GtkSingleSelection *selection;
    GtkListItemFactory *factory;
    GPtrArray *paths;
    GDir *dfd;
    const char *dp;
    GError *error = NULL;
    int i;
    guint theme_index = 0;

    if (eyes_applet->prop_box.pbox) {
        gtk_window_present (GTK_WINDOW (eyes_applet->prop_box.pbox));
        return;
    }

    builder = gtk_builder_new ();
    gtk_builder_set_translation_domain (builder, GETTEXT_PACKAGE);
    gtk_builder_add_from_resource (builder,
                                   GEYES_RESOURCE_PATH "themes.ui",
                                   NULL);

    eyes_applet->prop_box.pbox = GET_WIDGET("preferences_dialog");
    tree = GET_WIDGET("themes_treeview");
    label = GET_WIDGET("select_theme_label");

    model = gtk_string_list_new (NULL);
    selection = gtk_single_selection_new (G_LIST_MODEL (model));
    factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (factory, "setup", G_CALLBACK (theme_item_setup), NULL);
    g_signal_connect (factory, "bind", G_CALLBACK (theme_item_bind), NULL);

    gtk_list_view_set_model (GTK_LIST_VIEW (tree), (GtkSelectionModel *) selection);
    gtk_list_view_set_factory (GTK_LIST_VIEW (tree), factory);
    g_object_unref (factory);

    paths = g_ptr_array_new ();
    g_object_set_data_full (G_OBJECT (eyes_applet->prop_box.pbox), "theme-paths",
                           paths, (GDestroyNotify) free_theme_paths);

    if (!g_settings_is_writable (eyes_applet->settings, GEYES_SETTINGS_THEME_PATH_KEY)) {
        gtk_widget_set_sensitive (tree, FALSE);
        gtk_widget_set_sensitive (label, FALSE);
    }

    for (i = 0; i < NUM_THEME_DIRECTORIES; i++) {
        dfd = g_dir_open (theme_directories[i], 0, &error);
        if (error) {
            g_debug ("Could not open the folder: %s", error->message);
            g_clear_error (&error);
            continue;
        }
        while ((dp = g_dir_read_name (dfd)) != NULL) {
            if (dp[0] != '.') {
                gchar *theme_dir;

                theme_dir = g_build_filename (theme_directories[i], dp, NULL);
                gtk_string_list_append (model, dp);
                g_ptr_array_add (paths, theme_dir);

                if (!g_ascii_strncasecmp (eyes_applet->theme_dir, theme_dir,
                                          strlen (theme_dir))) {
                    gtk_single_selection_set_selected (selection, theme_index);
                }

                theme_index++;
            }
        }
        g_dir_close (dfd);
    }
    /* signals (GTK4: gtk_builder_connect_signals was removed) */
    g_signal_connect (eyes_applet->prop_box.pbox, "response",
                      G_CALLBACK (presponse_cb), eyes_applet);
    g_signal_connect (selection, "notify::selected",
                      G_CALLBACK (theme_selected_cb), eyes_applet);

    g_object_unref (builder);

    gtk_widget_set_visible (eyes_applet->prop_box.pbox, TRUE);

    return;
}
