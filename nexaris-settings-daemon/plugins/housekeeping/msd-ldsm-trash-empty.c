/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * msd-ldsm-trash-empty.c
 * Copyright (C) Chris Coulson 2009 <chrisccoulson@googlemail.com>
 *	     (C) Ryan Lortie 2008
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * msd-ldsm-trash-empty.c is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * msd-ldsm-trash-empty.c is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <glib/gi18n.h>
#include <gio/gio.h>

#include "msd-ldsm-trash-empty.h"

#define CAJA_PREFS_SCHEMA "org.nexaris.caja.preferences"
#define CAJA_CONFIRM_TRASH_KEY "confirm-trash"

/* Some of this code has been borrowed from the trash-applet, courtesy of Ryan Lortie */

static GtkAlertDialog *trash_empty_confirm_dialog = NULL;
static GtkWidget *trash_empty_dialog = NULL;
static GtkWidget *trash_empty_from_label = NULL;
static GtkWidget *location_label;
static GtkWidget *file_label;
static GtkWidget *progressbar;

static gsize trash_empty_total_files;
static gboolean trash_empty_update_pending = FALSE;
static GFile *trash_empty_current_file = NULL;
static gsize trash_empty_deleted_files;
static GTimer *timer = NULL;
static gboolean trash_empty_actually_deleting;

static gboolean
trash_empty_done (gpointer data)
{
        if (trash_empty_dialog != NULL) {
                gtk_window_destroy (GTK_WINDOW (trash_empty_dialog));
                trash_empty_dialog = NULL;
        }
        if (timer) {
                g_timer_destroy (timer);
                timer = NULL;
        }

        return FALSE;
}

static gboolean
trash_empty_update_dialog (gpointer user_data)
{
        gsize deleted, total;
        GFile *file;
        gboolean actually_deleting;

        g_assert (trash_empty_update_pending);

        deleted = trash_empty_deleted_files;
        total = trash_empty_total_files;
        file = trash_empty_current_file;
        actually_deleting = trash_empty_actually_deleting;

        /* maybe the done() got processed first. */
        if (!trash_empty_dialog)
                goto out;

        if (!actually_deleting) {
                /* If we havent finished counting yet, then pulse the progressbar every 100ms.
                 * This stops the user from thinking the dialog has frozen if there are
                 * a lot of files to delete. We don't pulse it every time we are called from the
                 * worker thread, otherwise it moves to fast and looks hideous
                 */
                if (timer) {
                        if (g_timer_elapsed (timer, NULL) > 0.1) {
                                gtk_progress_bar_pulse (GTK_PROGRESS_BAR (progressbar));
                                g_timer_start (timer);
                        }
                } else {
                        timer = g_timer_new ();
                        g_timer_start (timer);
                        gtk_progress_bar_pulse (GTK_PROGRESS_BAR (progressbar));
                }
        } else {
                gchar *text;
                gchar *tmp;
                gchar *markup;
                GFile *parent;

                text = g_strdup_printf (_("Removing item %lu of %lu"),
                                        deleted, total);
                gtk_progress_bar_set_text (GTK_PROGRESS_BAR (progressbar), text);

                g_free (text);

                if (deleted > total)
                        gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (progressbar), 1.0);
                else
                        gtk_progress_bar_set_fraction (GTK_PROGRESS_BAR (progressbar),
                                                       (gdouble) deleted / (gdouble) total);

                parent = g_file_get_parent (file);
                text = g_file_get_uri (parent);
                g_object_unref (parent);

                gtk_label_set_text (GTK_LABEL (location_label), text);
                g_free (text);

                tmp = g_file_get_basename (file);
                text = g_markup_printf_escaped (_("Removing: %s"), tmp);
                markup = g_strdup_printf ("<i>%s</i>", text);
                gtk_label_set_markup (GTK_LABEL (file_label), markup);
                g_free (markup);
                g_free (text);
                g_free (tmp);

                /* unhide the labels */
                gtk_widget_set_visible (trash_empty_from_label, TRUE);
        }

out:
        trash_empty_current_file = NULL;
        g_object_unref (file);

        trash_empty_update_pending = FALSE;

        return FALSE;
}

/* Worker thread begin */

static void
trash_empty_maybe_schedule_update (GFile    *file,
                                   gsize     deleted,
                                   gboolean  actually_deleting)
{
        if (!trash_empty_update_pending) {
                g_assert (trash_empty_current_file == NULL);

                trash_empty_current_file = g_object_ref (file);
                trash_empty_deleted_files = deleted;
                trash_empty_actually_deleting = actually_deleting;

                trash_empty_update_pending = TRUE;
                g_idle_add (trash_empty_update_dialog, NULL);
        }
}

static void
trash_empty_delete_contents (GCancellable *cancellable,
                             GFile *file,
                             gboolean actually_delete,
                             gsize *deleted)
{
        GFileEnumerator *enumerator;
        GFileInfo *info;
        GFile *child;

        if (g_cancellable_is_cancelled (cancellable))
                return;

        enumerator = g_file_enumerate_children (file,
                                                G_FILE_ATTRIBUTE_STANDARD_NAME ","
                                                G_FILE_ATTRIBUTE_STANDARD_TYPE,
                                                G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS,
                                                cancellable, NULL);

        if (enumerator) {
                while ((info = g_file_enumerator_next_file (enumerator,
                                                            cancellable, NULL)) != NULL) {
                        child = g_file_get_child (file, g_file_info_get_name (info));

                        if (g_file_info_get_file_type (info) == G_FILE_TYPE_DIRECTORY)
                                trash_empty_delete_contents (cancellable, child,
                                                             actually_delete, deleted);

                        trash_empty_maybe_schedule_update (child, *deleted, actually_delete);
                        if (actually_delete)
                                g_file_delete (child, cancellable, NULL);

                        (*deleted)++;

                        g_object_unref (child);
                        g_object_unref (info);

                        if (g_cancellable_is_cancelled (cancellable))
                                break;
                }

                g_object_unref (enumerator);
        }
}

static gpointer
trash_empty_thread_main (gpointer user_data)
{
        GCancellable *cancellable = G_CANCELLABLE (user_data);
        gsize deleted;
        GFile *trash;

        trash = g_file_new_for_uri ("trash:///");

        /* first do a dry run to count the number of files */
        deleted = 0;
        trash_empty_delete_contents (cancellable, trash, FALSE, &deleted);
        trash_empty_total_files = deleted;

        /* now do the real thing */
        deleted = 0;
        trash_empty_delete_contents (cancellable, trash, TRUE, &deleted);

        /* done */
        g_object_unref (trash);
        g_idle_add (trash_empty_done, NULL);

        g_object_unref (cancellable);
        return NULL;
}

static gboolean
trash_empty_close_request_cb (GtkWindow    *window,
                              GCancellable *cancellable)
{
        g_cancellable_cancel (cancellable);
        trash_empty_dialog = NULL;
        return FALSE;
}

/* Worker thread end */

static void
trash_empty_start (void)
{
        GtkWidget *vbox1, *vbox2, *hbox;
        GtkWidget *label1, *label3, *cancel_button;
        gchar *markup;
        GCancellable *cancellable;

        trash_empty_dialog = gtk_window_new ();
        gtk_window_set_default_size (GTK_WINDOW (trash_empty_dialog), 400, -1);
        gtk_window_set_icon_name (GTK_WINDOW (trash_empty_dialog), "user-trash");
        gtk_window_set_title (GTK_WINDOW (trash_empty_dialog),
                              _("Emptying the trash"));

        vbox1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
        vbox2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
        hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);

        label1 = gtk_label_new (NULL);
        gtk_label_set_wrap (GTK_LABEL (label1), TRUE);
        gtk_label_set_xalign (GTK_LABEL (label1), 0.0);
        gtk_label_set_yalign (GTK_LABEL (label1), 0.5);

        label3 = gtk_label_new (NULL);
        trash_empty_from_label = label3;
        gtk_label_set_wrap (GTK_LABEL (label3), TRUE);
        gtk_label_set_xalign (GTK_LABEL (label3), 0.0);
        gtk_label_set_yalign (GTK_LABEL (label3), 0.5);
        gtk_widget_set_visible (label3, FALSE);

        location_label = gtk_label_new (NULL);
        gtk_label_set_wrap (GTK_LABEL (location_label), TRUE);
        gtk_label_set_xalign (GTK_LABEL (location_label), 0.0);
        gtk_label_set_yalign (GTK_LABEL (location_label), 0.5);

        file_label = gtk_label_new (NULL);
        gtk_label_set_wrap (GTK_LABEL (file_label), TRUE);
        gtk_label_set_xalign (GTK_LABEL (file_label), 0.0);
        gtk_label_set_yalign (GTK_LABEL (file_label), 0.5);

        progressbar = gtk_progress_bar_new ();
        gtk_progress_bar_set_pulse_step (GTK_PROGRESS_BAR (progressbar), 0.1);
        gtk_progress_bar_set_text (GTK_PROGRESS_BAR (progressbar), _("Preparing to empty trash…"));

        gtk_window_set_child (GTK_WINDOW (trash_empty_dialog), vbox1);
        gtk_widget_set_hexpand (vbox1, TRUE);
        gtk_widget_set_vexpand (vbox1, TRUE);
        gtk_box_append (GTK_BOX (vbox1), label1);
        gtk_widget_set_hexpand (label1, TRUE);
        gtk_widget_set_vexpand (label1, TRUE);
        gtk_box_append (GTK_BOX (hbox), label3);
        gtk_widget_set_vexpand (label3, TRUE);
        gtk_box_append (GTK_BOX (hbox), location_label);
        gtk_widget_set_hexpand (location_label, TRUE);
        gtk_widget_set_vexpand (location_label, TRUE);
        gtk_box_append (GTK_BOX (vbox1), hbox);
        gtk_widget_set_hexpand (hbox, TRUE);
        gtk_widget_set_vexpand (hbox, TRUE);
        gtk_box_append (GTK_BOX (vbox2), progressbar);
        gtk_widget_set_hexpand (progressbar, TRUE);
        gtk_widget_set_vexpand (progressbar, TRUE);
        gtk_box_append (GTK_BOX (vbox2), file_label);
        gtk_widget_set_hexpand (file_label, TRUE);
        gtk_widget_set_vexpand (file_label, TRUE);
        gtk_box_append (GTK_BOX (vbox1), vbox2);
        gtk_widget_set_hexpand (vbox2, TRUE);
        gtk_widget_set_vexpand (vbox2, TRUE);

        gtk_widget_set_margin_start (vbox1, 6);
        gtk_widget_set_margin_end (vbox1, 6);
        gtk_widget_set_margin_top (vbox1, 6);
        gtk_widget_set_margin_bottom (vbox1, 6);

        {
                GtkWidget *action_box;

                cancel_button = gtk_button_new_with_mnemonic (_("_Cancel"));
                action_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
                gtk_widget_set_halign (action_box, GTK_ALIGN_END);
                gtk_box_append (GTK_BOX (action_box), cancel_button);
                gtk_box_append (GTK_BOX (vbox1), action_box);
        }

        markup = g_markup_printf_escaped ("<big><b>%s</b></big>", _("Emptying the trash"));
        gtk_label_set_markup (GTK_LABEL (label1), markup);
        /* Translators: "Emptying trash from <device>" */
        gtk_label_set_text (GTK_LABEL (label3), _("From: "));

        cancellable = g_cancellable_new ();
        g_signal_connect_object (cancel_button, "clicked",
                                 G_CALLBACK (g_cancellable_cancel),
                                 cancellable, G_CONNECT_SWAPPED);
        g_signal_connect (trash_empty_dialog, "close-request",
                          G_CALLBACK (trash_empty_close_request_cb), cancellable);
        g_thread_unref (g_thread_new ("trash-empty", trash_empty_thread_main,
                                      g_object_ref (cancellable)));

        gtk_widget_set_visible (trash_empty_dialog, TRUE);

        g_free (markup);
        g_object_unref (cancellable);
}

static void
trash_empty_confirmation_response (GObject      *source,
                                   GAsyncResult *res,
                                   gpointer      user_data G_GNUC_UNUSED)
{
        GtkAlertDialog *alert = GTK_ALERT_DIALOG (source);
        GError *error = NULL;
        gint button;

        trash_empty_confirm_dialog = NULL;
        button = gtk_alert_dialog_choose_finish (alert, res, &error);
        if (button == 1 && error == NULL)
                trash_empty_start ();
        else if (error != NULL)
                g_error_free (error);
}

static gboolean
trash_empty_require_confirmation (void)
{
        GSettings *settings;
        gboolean require_confirmation = TRUE;

        settings = g_settings_new (CAJA_PREFS_SCHEMA);
        require_confirmation = g_settings_get_boolean (settings, CAJA_CONFIRM_TRASH_KEY);
        g_object_unref (settings);

        return require_confirmation;
}

static void
trash_empty_show_confirmation_dialog (void)
{

        if (!trash_empty_require_confirmation ()) {
                trash_empty_start ();
                return;
        }

        trash_empty_confirm_dialog = GTK_ALERT_DIALOG (gtk_alert_dialog_new (_("Empty all of the items from the trash?")));
        gtk_alert_dialog_set_detail (trash_empty_confirm_dialog,
                                     _("If you choose to empty the trash, all items in "
                                       "it will be permanently lost. Please note that "
                                       "you can also delete them separately."));
        gtk_alert_dialog_set_buttons (trash_empty_confirm_dialog,
                                      (const char * const []) { _("_Cancel"), _("_Empty Trash"), NULL });
        gtk_alert_dialog_set_default_button (trash_empty_confirm_dialog, 1);
        gtk_alert_dialog_set_cancel_button (trash_empty_confirm_dialog, 0);
        gtk_alert_dialog_choose (trash_empty_confirm_dialog, NULL, NULL,
                                 trash_empty_confirmation_response, NULL);
}

void
msd_ldsm_trash_empty (void)
{
        if (trash_empty_confirm_dialog)
                return;
        else if (trash_empty_dialog)
                gtk_window_present (GTK_WINDOW (trash_empty_dialog));
        else
                trash_empty_show_confirmation_dialog ();
}
