
/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* fm-desktop-wayland-bg-dialog.c background changing dialog for wayland

   Copyright (C) 2024 Luke <lukefromdc@hushmail.com>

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

   Author: <lukefromdc@hushmail.com>
*/

#include <config.h>
#include <fcntl.h>
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <gtk/gtk.h>
#include "caja-gtk4-compat.h"
#ifdef GDK_WINDOWING_X11
#include <X11/Xatom.h>
#include <gdk/x11/gdkx.h>
#endif /* GDK_WINDOWING_X11 */
#include <glib/gi18n.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <eel/eel-glib-extensions.h>
#include <eel/eel-gtk-extensions.h>
#include <eel/eel-vfs-extensions.h>

#include <libcaja-private/caja-directory-background.h>
#include <libcaja-private/caja-global-preferences.h>

#include "fm-desktop-icon-view.h"
#include "fm-desktop-wayland-bg-dialog.h"


#ifdef HAVE_WAYLAND

GSettings   *background_settings;

static const gchar * const bg_style_ids[] = {
    "wallpaper", "zoom", "centered", "scaled", "stretched", "spanned", NULL
};
static const gchar * const bg_style_labels[] = {
    "Tile", "Zoom", "Center", "Scale", "Stretch", "Span", NULL
};
static const gchar * const bg_color_ids[] = {
    "solid", "horizontal-gradient", "vertical-gradient", NULL
};
static const gchar * const bg_color_labels[] = {
    "Solid color", "Horizontal gradient", "Vertical gradient", NULL
};

static GtkWidget *
bg_dropdown_new (const gchar * const *labels,
                 const gchar * const *ids,
                 const gchar *active_id)
{
    GtkWidget *dropdown = gtk_drop_down_new_from_strings (labels);
    guint i;

    for (i = 0; ids[i] != NULL; i++)
    {
        if (g_strcmp0 (ids[i], active_id) == 0)
        {
            gtk_drop_down_set_selected (GTK_DROP_DOWN (dropdown), i);
            break;
        }
    }
    return dropdown;
}

static const gchar *
bg_dropdown_active_id (GtkWidget             *dropdown,
                       const gchar * const  *ids)
{
    guint selected = gtk_drop_down_get_selected (GTK_DROP_DOWN (dropdown));

    if (selected == GTK_INVALID_LIST_POSITION)
        return ids[0];
    return ids[selected];
}

static void
update_preview (gboolean starting, GtkWidget *box, gchar *filename,
               const gchar *shading_type, gchar *primary_color_str, gchar  *secondary_color_str)
{
    static GtkWidget *preview_image;
    static GtkCssProvider *provider;
    gchar *css;
    GString *string;
    static GdkRectangle geometry = {0};

    /* setup the preview only once*/
    if (starting == TRUE)
    {
        static GtkWidget *preview;

        /*Get the size and shape of the desktop*/
        GdkDisplay *display = gdk_display_get_default ();
        GListModel *monitors = gdk_display_get_monitors (display);
        GdkMonitor *monitor = NULL;

        /* gdk_display_get_monitors() is transfer-none: do NOT unref. */
        if (monitors != NULL && g_list_model_get_n_items (monitors) > 0)
            monitor = g_list_model_get_item (monitors, 0);
        if (monitor != NULL)
            gdk_monitor_get_geometry (monitor, &geometry);
        g_clear_object (&monitor);

        preview = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_set_size_request (preview, geometry.width / 5, geometry.height / 5);
        gtk_widget_set_name (GTK_WIDGET (preview), "caja-wayland-bg-preview");

        preview_image = gtk_image_new ();
        provider = gtk_css_provider_new ();
        gtk_style_context_add_provider_for_display (display,
                                                    GTK_STYLE_PROVIDER (provider),
                                                    GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        gtk_box_pack_start (GTK_BOX (preview), preview_image, FALSE, FALSE, 0);
        gtk_box_pack_start (GTK_BOX (box), preview, FALSE, FALSE, 0);
    }

    /* No image filename means we are previewing a color or gradient background*/
    if ((!filename) || (strcmp (filename, "") == 0) || (strcmp (filename, " ") == 0))
    {
        if (GTK_IS_IMAGE(preview_image))
            gtk_image_clear (GTK_IMAGE(preview_image));

        /*Build a color preview using a cssprovider due to requirement to handle RBGA values*/
        string = g_string_new(NULL);
        g_string_append (string, "#caja-wayland-bg-preview {");

        if (strcmp (shading_type, "vertical-gradient") == 0)
            g_string_append (string, "background-image: linear-gradient(to bottom,");

        else if  (strcmp (shading_type, "horizontal-gradient") == 0)
            g_string_append (string, "background-image: linear-gradient(to right,");

        else
        {
            g_string_append (string, "background-color:");
            g_string_append (string, primary_color_str);
        }

        if ((strcmp (shading_type, "vertical-gradient") == 0) ||
           (strcmp (shading_type, "horizontal-gradient") == 0))
        {
            g_string_append (string, primary_color_str);
            g_string_append (string, ",");
            g_string_append (string, secondary_color_str);
            g_string_append (string, ");");
        }
            g_string_append (string, "}");

        css = g_string_free (string, FALSE);

        gtk_css_provider_load_from_string (provider, css);

        g_free (css);
    }
    else
    /*Preview a background image*/
    {
        GdkPixbuf  *pixbuf;

        pixbuf = gdk_pixbuf_new_from_file_at_scale (filename, geometry.width / 5,
                                                    geometry.height / 5, TRUE, NULL);

        if (GTK_IS_IMAGE(preview_image))
            gtk_image_set_from_pixbuf (GTK_IMAGE (preview_image), pixbuf);

        /*Clear the color preview*/
        string = g_string_new (NULL);
        g_string_append (string, "#caja-wayland-bg-preview {");

        g_string_append (string, "background-image: none;");
        g_string_append (string, "background-color: transparent;");
        g_string_append (string, "}");

        css = g_string_free (string, FALSE);
        gtk_css_provider_load_from_string (provider, css);

        g_free (css);
        g_object_unref (pixbuf);
    }
}

static void
update_primary_color (GtkWidget *colorbutton1,
                      GParamSpec *pspec,
                      gpointer    user_data)
{
    gchar *shading_type, *primary_color_str, *secondary_color_str;
    GdkRGBA color1;

    shading_type = g_settings_get_string (background_settings,
                                          "color-shading-type");

    secondary_color_str = g_settings_get_string (background_settings,
                                               "secondary-color");

    color1 = *gtk_color_dialog_button_get_rgba (GTK_COLOR_DIALOG_BUTTON (colorbutton1));
    primary_color_str = gdk_rgba_to_string (&color1);

    update_preview (FALSE, NULL, "", shading_type,
                    primary_color_str, secondary_color_str);

    g_settings_set_string (background_settings,
                           "primary-color", primary_color_str);

    g_settings_set_string (background_settings,
                       "picture-filename", "");

    g_free (shading_type);
    g_free (primary_color_str);
    g_free (secondary_color_str);
}

static void
update_secondary_color (GtkWidget *colorbutton2,
                        GParamSpec *pspec,
                        gpointer    user_data)
{
    gchar *shading_type, *primary_color_str, *secondary_color_str;
    GdkRGBA color2;

    shading_type = g_settings_get_string (background_settings,
                                          "color-shading-type");

    primary_color_str = g_settings_get_string (background_settings,
                                               "primary-color");

    color2 = *gtk_color_dialog_button_get_rgba (GTK_COLOR_DIALOG_BUTTON (colorbutton2));
    secondary_color_str = gdk_rgba_to_string (&color2);

    g_settings_set_string (background_settings,
                           "secondary-color", secondary_color_str);

    g_settings_set_string (background_settings,
                       "picture-filename", "");

    update_preview (FALSE, NULL, "", shading_type,
                    primary_color_str, secondary_color_str);

    g_free (shading_type);
    g_free (primary_color_str);
    g_free (secondary_color_str);
}

static void
update_color_background_options (GtkWidget    *colorbox,
                                 GParamSpec   *pspec)
{
    gchar *primary_color_str, *secondary_color_str;
    const gchar *shading_type;

    primary_color_str = g_settings_get_string (background_settings,
                                               "primary-color");

    secondary_color_str = g_settings_get_string (background_settings,
                                               "secondary-color");

    shading_type = bg_dropdown_active_id (colorbox, bg_color_ids);
    /*write to gsettings*/
    g_settings_set_string (background_settings,
                           "color-shading-type", shading_type);
    g_settings_set_string (background_settings,
                       "picture-filename", "");

    update_preview (FALSE, NULL, "", shading_type,
                    primary_color_str, secondary_color_str);

    g_free (primary_color_str);
    g_free (secondary_color_str);
}

static void
update_image_background_options (GtkWidget  *stylebox,
                                 GParamSpec *pspec)
{
    const gchar *options;
    options = bg_dropdown_active_id (stylebox, bg_style_ids);

    /*write to gsettings*/
    g_settings_set_string (background_settings,
                           "picture-options", options);

    /*Only the image changes here, we are not thumbnailing image options yet*/
}

static void
update_background_image (const gchar *filename)
{
    gchar *copy;

    if (!filename)
        filename = "";
    copy = g_strdup (filename);

    if (strcmp (copy, " ") == 0)
        copy[0] = '\0';

    /*write to gsettings*/
    g_settings_set_string (background_settings,
                       "picture-filename", copy);

    update_preview (FALSE, NULL, copy, NULL, NULL, NULL);
    g_free (copy);
}

static void
update_background_image_entry (GtkEditable *entry, gpointer user_data)
{
    update_background_image (gtk_editable_get_text (entry));
}

static void
bg_file_dialog_open_cb (GObject      *source,
                        GAsyncResult *res,
                        gpointer      user_data)
{
    GtkFileDialog *dialog = GTK_FILE_DIALOG (source);
    GtkWidget *entry = GTK_WIDGET (user_data);
    GError *error = NULL;
    GFile *file = gtk_file_dialog_open_finish (dialog, res, &error);

    if (file != NULL)
    {
        gchar *path = g_file_get_path (file);

        if (path != NULL)
        {
            gtk_editable_set_text (GTK_EDITABLE (entry), path);
            update_background_image (path);
            g_free (path);
        }
        g_object_unref (file);
    }
    else if (error != NULL)
    {
        g_error_free (error);
    }
}

static void
file_button_clicked (GtkButton *button, gpointer user_data)
{
    GtkWidget *entry = GTK_WIDGET (user_data);
    GtkWidget *toplevel = gtk_widget_get_ancestor (GTK_WIDGET (button), GTK_TYPE_WINDOW);
    GtkFileDialog *dialog = gtk_file_dialog_new ();
    const gchar *current;
    GFile *folder = g_file_new_for_path ("/usr/share/backgrounds/");

    gtk_file_dialog_set_title (dialog, _("Select a file"));
    gtk_file_dialog_set_initial_folder (dialog, folder);
    g_object_unref (folder);

    current = gtk_editable_get_text (GTK_EDITABLE (entry));
    if (current && *current)
    {
        GFile *file = g_file_new_for_path (current);
        gtk_file_dialog_set_initial_file (dialog, file);
        g_object_unref (file);
    }

    gtk_file_dialog_open (dialog, GTK_WINDOW (toplevel), NULL,
                          bg_file_dialog_open_cb, entry);
}

static void
bg_dialog_close_cb (GtkButton *button,
                    gpointer   user_data)
{
    g_main_loop_quit ((GMainLoop *) user_data);
}

static gboolean
bg_dialog_close_request_cb (GtkWindow *window,
                            gpointer   user_data)
{
    g_main_loop_quit ((GMainLoop *) user_data);
    return TRUE;
}

void
wayland_bg_dialog_new (void)
{
    GtkWidget *dialog, *box, *vbox1, *vbox2, *hbox1, *hbox2;
    GtkWidget *close_button, *colorlabel, *stylelabel;
    GtkWidget *filelabel, *stylebox;
    GtkWidget *colorbox, *colorbutton1, *colorbutton2;
    GtkWidget *fileentry;
    GtkWidget *filebutton;
    GtkWidget *actionbox;
    GMainLoop *loop;
    GdkRGBA    color1, color2;
    gchar *filename, *options;
    gchar *shading_type, *primary_color_str, *secondary_color_str;

    background_settings = g_settings_new ("org.nexaris.background");

    filename = g_settings_get_string (background_settings,
                                      "picture-filename");

    options = g_settings_get_string (background_settings,
                                     "picture-options");

    primary_color_str = g_settings_get_string (background_settings,
                                               "primary-color");

    secondary_color_str = g_settings_get_string (background_settings,
                                                 "secondary-color");

    shading_type = g_settings_get_string (background_settings,
                                          "color-shading-type");

    dialog = gtk_window_new ();
    gtk_window_set_title (GTK_WINDOW (dialog),
                         _("Desktop Background Preferences"));

    gtk_window_set_transient_for (GTK_WINDOW (dialog), NULL);

    /*Image Style dropdown*/
    stylebox = bg_dropdown_new (bg_style_labels, bg_style_ids, options);

    g_signal_connect (stylebox, "notify::selected",
              G_CALLBACK (update_image_background_options), stylebox);

    gtk_widget_set_tooltip_text (stylebox, "Image Aspect Ratio and Size. \n"
                                "Changes applied immediately");

    /*Color dropdown*/
    colorlabel = gtk_label_new_with_mnemonic (_("_Colors:"));
    colorbox = bg_dropdown_new (bg_color_labels, bg_color_ids, shading_type);
    gtk_label_set_mnemonic_widget (GTK_LABEL (colorlabel), colorbox);

    g_signal_connect (colorbox, "notify::selected",
                      G_CALLBACK (update_color_background_options), colorbox);

    gtk_widget_set_tooltip_text (colorbox, "Use gradient or solid color. \n"
                                 "Changes applied immediately");

    colorbutton1 = gtk_color_dialog_button_new (NULL);
    colorbutton2 = gtk_color_dialog_button_new (NULL);
    gtk_accessible_update_property (GTK_ACCESSIBLE (colorbutton1),
                                    GTK_ACCESSIBLE_PROPERTY_LABEL,
                                    _("Primary gradient color"),
                                    -1);
    gtk_accessible_update_property (GTK_ACCESSIBLE (colorbutton2),
                                    GTK_ACCESSIBLE_PROPERTY_LABEL,
                                    _("Secondary gradient color"),
                                    -1);
    gtk_widget_set_tooltip_text (colorbutton1, "Color for gradient top/left or solid color \n"
                                 "Applies on selecting any color");

    gtk_widget_set_tooltip_text (colorbutton2, "Color for gradient bottom/right\n"
                                "Applies on selecting any color");


    if (!(gdk_rgba_parse (&color1, primary_color_str)))
        gdk_rgba_parse (&color1, "rgb(88,145,188)");

    if (!(gdk_rgba_parse (&color2, secondary_color_str)))
        gdk_rgba_parse (&color2, "rgb(60,143,37)");

    gtk_color_dialog_button_set_rgba (GTK_COLOR_DIALOG_BUTTON (colorbutton1), &color1);
    gtk_color_dialog_button_set_rgba (GTK_COLOR_DIALOG_BUTTON (colorbutton2), &color2);

    g_signal_connect (colorbutton1, "notify::rgba",
              G_CALLBACK (update_primary_color), colorbutton1);

    g_signal_connect (colorbutton2, "notify::rgba",
              G_CALLBACK (update_secondary_color), colorbutton2);

    /*file chooser and it's label for the color bg case*/
    filelabel  = gtk_label_new_with_mnemonic (_("_Image:"));
    stylelabel  = gtk_label_new_with_mnemonic (_("_Style:"));

    fileentry = gtk_entry_new ();
    gtk_entry_set_text (GTK_ENTRY (fileentry),
                        (filename && *filename) ? filename : "");
    gtk_editable_set_editable (GTK_EDITABLE (fileentry), FALSE);
    gtk_widget_set_hexpand (fileentry, TRUE);
    gtk_label_set_mnemonic_widget (GTK_LABEL (filelabel), fileentry);
    gtk_label_set_mnemonic_widget (GTK_LABEL (stylelabel), stylebox);

    filebutton = gtk_button_new_with_mnemonic (_("_Browse..."));

    gtk_widget_set_tooltip_text (filebutton, "Image for desktop background. \n"
                                "Applies on opening image");

    g_signal_connect (fileentry, "activate",
              G_CALLBACK (update_background_image_entry), fileentry);
    g_signal_connect (filebutton, "clicked",
              G_CALLBACK (file_button_clicked), fileentry);

    /*Apply and Cancel buttons */
    close_button = gtk_button_new_with_mnemonic (_("_Close"));

    gtk_button_set_image (GTK_BUTTON (close_button),
                  gtk_image_new_from_icon_name ("gtk-cancel"));

    gtk_button_set_use_underline (GTK_BUTTON (close_button), TRUE);
    gtk_widget_set_can_default (close_button, TRUE);

    /*Prepare the boxes to pack all this into*/
    box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child (GTK_WINDOW (dialog), box);
    vbox1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
    vbox2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
    hbox1 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    hbox2 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);

    /*Pack the filechooser and image options*/
    gtk_box_pack_start (GTK_BOX (hbox1), filelabel, FALSE, FALSE, 7);
    gtk_box_pack_start (GTK_BOX (hbox1), fileentry, TRUE, TRUE, 3);
    gtk_box_pack_start (GTK_BOX (hbox1), filebutton, FALSE, FALSE, 3);
    gtk_box_pack_end (GTK_BOX (hbox1), stylebox, FALSE, FALSE, 5);
    gtk_box_pack_end (GTK_BOX (hbox1), stylelabel, FALSE, FALSE, 2);

    /*Pack the colorpickers and color options*/

    gtk_box_pack_start (GTK_BOX (hbox2), colorlabel, FALSE, FALSE, 7);
    gtk_box_pack_start (GTK_BOX (hbox2), colorbox, FALSE, FALSE, 5);
    gtk_box_pack_end (GTK_BOX (hbox2), colorbutton2, FALSE, FALSE, 5);
    gtk_box_pack_end (GTK_BOX (hbox2), colorbutton1, FALSE, FALSE, 2);

    /*Get the preview and pack it*/
    update_preview (TRUE, vbox2, filename, shading_type,
                    primary_color_str, secondary_color_str);

    gtk_box_pack_start (GTK_BOX (vbox2), hbox1, FALSE, FALSE, 0);

    /*Pack the other boxes into the final vertical box*/
    gtk_box_pack_start (GTK_BOX (vbox1), vbox2, FALSE, FALSE, 20);
    gtk_box_pack_start (GTK_BOX (vbox1), hbox2, FALSE, FALSE, 5);

    /*Pack the final vertical box into the content area*/
    gtk_box_pack_start (GTK_BOX (box), vbox1, FALSE, FALSE, 0);

    /*Pack the close button at the bottom right*/
    actionbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_halign (actionbox, GTK_ALIGN_END);
    gtk_box_pack_start (GTK_BOX (actionbox), close_button, FALSE, FALSE, 6);
    gtk_box_pack_start (GTK_BOX (box), actionbox, FALSE, FALSE, 6);

    /*Run the dialog: GtkWindow has no nested run loop; drive one
     * manually and quit it from the close button / window close. */
    loop = g_main_loop_new (NULL, FALSE);
    g_signal_connect (close_button, "clicked",
                      G_CALLBACK (bg_dialog_close_cb), loop);
    g_signal_connect (dialog, "close-request",
                      G_CALLBACK (bg_dialog_close_request_cb), loop);
    gtk_window_present (GTK_WINDOW (dialog));
    g_main_loop_run (loop);
    g_main_loop_unref (loop);

    /*cleanup*/
    g_free(filename);
    g_free(options);
    g_free(shading_type);
    g_free(primary_color_str);
    g_free(secondary_color_str);

    g_signal_handlers_disconnect_by_func (stylebox, update_image_background_options, stylebox);
    g_signal_handlers_disconnect_by_func (colorbox, update_color_background_options, colorbox);
    g_signal_handlers_disconnect_by_func (colorbutton1, update_primary_color, colorbutton1);
    g_signal_handlers_disconnect_by_func (colorbutton2, update_secondary_color, colorbutton2);
    g_signal_handlers_disconnect_by_func (fileentry, update_background_image_entry, fileentry);
    g_signal_handlers_disconnect_by_func (filebutton, file_button_clicked, fileentry);

    g_object_unref (background_settings);
    gtk_widget_destroy (dialog);
}
#endif

