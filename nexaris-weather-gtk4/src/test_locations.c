
#define NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE
#include <gtk/gtk.h>
#include "location-entry.h"
#include "timezone-menu.h"

static void
deleted (GtkWidget *widget, gpointer data)
{
    g_application_quit (g_application_get_default ());
}

static void
location_changed (GObject *object, GParamSpec *param, gpointer tzmenu)
{
    NexarisWeatherLocationEntry *entry = NexarisWEATHER_LOCATION_ENTRY (object);
    NexarisWeatherLocation *loc;
    NexarisWeatherTimezone *zone;

    loc = nexarisweather_location_entry_get_location (entry);
    g_return_if_fail (loc != NULL);
    zone = nexarisweather_location_get_timezone (loc);
    if (zone)
        nexarisweather_timezone_menu_set_tzid (tzmenu, nexarisweather_timezone_get_tzid (zone));
    else
        nexarisweather_timezone_menu_set_tzid (tzmenu, NULL);
    if (zone)
        nexarisweather_timezone_unref (zone);
    nexarisweather_location_unref (loc);
}

static void
activate_cb (GtkApplication *app, gpointer data)
{
    NexarisWeatherLocation *loc;
    GtkWidget *window, *vbox, *entry;
    GtkWidget *combo;

    window = gtk_application_window_new (app);
    gtk_window_set_title (GTK_WINDOW (window), "location");
    gtk_widget_set_margin_start (window, 8);
    gtk_widget_set_margin_end (window, 8);
    gtk_widget_set_margin_top (window, 8);
    gtk_widget_set_margin_bottom (window, 8);
    g_signal_connect (window, "close-request",
                      G_CALLBACK (deleted), NULL);

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
    gtk_window_set_child (GTK_WINDOW (window), vbox);

    loc = nexarisweather_location_new_world (FALSE);
    entry = nexarisweather_location_entry_new (loc);
    gtk_widget_set_size_request (entry, 400, -1);
    gtk_box_append (GTK_BOX (vbox), entry);

    combo = nexarisweather_timezone_menu_new (loc);
    nexarisweather_location_unref (loc);
    gtk_box_append (GTK_BOX (vbox), combo);

    g_signal_connect (entry, "notify::location",
                      G_CALLBACK (location_changed), combo);

    gtk_window_present (GTK_WINDOW (window));
}

int
main (int argc, char **argv)
{
    GtkApplication *app;
    int status;

    app = gtk_application_new ("org.nexaris.weather.test_locations", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect (app, "activate", G_CALLBACK (activate_cb), NULL);
    status = g_application_run (G_APPLICATION (app), argc, argv);
    g_object_unref (app);

    return status;
}
