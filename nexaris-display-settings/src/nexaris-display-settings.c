#include <config.h>

#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include "ui.h"
#include "display-backend.h"
#include "display-profiles.h"

static GtkApplication *the_app = NULL;

void ui_on_heads_changed (GArray *heads, const char *error, gpointer data);
void ui_activate (GtkApplication *app, gpointer data);

static void
on_activate (GtkApplication *app, gpointer data)
{
    GError *error = NULL;
    DisplayProfiles *profiles = display_profiles_new ();
    Ui *ui = ui_new (profiles);

    DisplayBackend *backend = display_backend_new (ui_on_heads_changed, ui, &error);

    if (backend == NULL)
    {
        GtkWidget *window = gtk_window_new ();
        GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
        GtkWidget *label = gtk_label_new (_("Cannot start Display Settings"));
        GtkWidget *detail;
        GtkWidget *close;

        gtk_window_set_title (GTK_WINDOW (window), _("Display Settings"));
        gtk_window_set_default_size (GTK_WINDOW (window), 420, 160);
        gtk_window_set_modal (GTK_WINDOW (window), TRUE);
        gtk_window_set_child (GTK_WINDOW (window), box);

        gtk_label_set_xalign (GTK_LABEL (label), 0.0);
        gtk_box_append (GTK_BOX (box), label);

        if (error != NULL && error->message != NULL)
        {
            detail = gtk_label_new (error->message);
            gtk_label_set_wrap (GTK_LABEL (detail), TRUE);
            gtk_label_set_xalign (GTK_LABEL (detail), 0.0);
            gtk_box_append (GTK_BOX (box), detail);
            g_error_free (error);
        }

        close = gtk_button_new_with_label (_("Close"));
        g_signal_connect_swapped (close, "clicked", G_CALLBACK (gtk_window_destroy), window);
        gtk_box_append (GTK_BOX (box), close);

        gtk_widget_set_visible (box, TRUE);
        gtk_widget_set_visible (label, TRUE);
        gtk_widget_set_visible (close, TRUE);
        gtk_window_present (GTK_WINDOW (window));

        ui_free (ui);
        g_application_release (G_APPLICATION (app));
        return;
    }

    ui_set_backend (ui, backend);

    ui_activate (app, ui);
}

int
main (int argc, char **argv)
{
    gtk_init ();

    the_app = gtk_application_new ("org.nexaris.DisplaySettings", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect (the_app, "activate", G_CALLBACK (on_activate), NULL);

    int status = g_application_run (G_APPLICATION (the_app), argc, argv);
    g_object_unref (the_app);
    return status;
}
