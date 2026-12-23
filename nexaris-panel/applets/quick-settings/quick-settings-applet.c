/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*- */
/*
 * quick-settings-applet: Quick Settings panel applet for Nexaris
 *
 * Copyright (C) 2026 Nexaris Desktop Project
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02111-1307, USA.
 */

#include <config.h>

#include <stdio.h>
#include <string.h>

#include <nexaris-panel-applet.h>

#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <gio/gio.h>
#include <glib/gi18n.h>

#include "quick-settings.h"

/* GType registration */
#define QUICK_SETTINGS_TYPE_APLET \
  (quick_settings_applet_get_type ())

static void     quick_settings_applet_init (QuickSettingsAplet *applet);
static void     quick_settings_applet_class_init (QuickSettingsApletClass *klass);

G_DEFINE_TYPE (QuickSettingsAplet, quick_settings_applet, PANEL_TYPE_APPLET)

#define KEY_PROFILE         "power-profile"
#define KEY_NIGHT_LIGHT     "night-light"
#define KEY_DND             "do-not-disturb"
#define KEY_VOLUME          "volume-level"
#define KEY_BRIGHTNESS      "brightness-level"

static void _on_wifi_toggled (GtkSwitch *toggle, GParamSpec *pspec, gpointer user_data);
static void _on_bluetooth_toggled (GtkSwitch *toggle, GParamSpec *pspec, gpointer user_data);
static void _on_volume_changed (GtkScale *scale, gpointer user_data);
static void _on_brightness_changed (GtkScale *scale, gpointer user_data);
static void _on_power_profile_changed (GtkDropDown *dropdown, GParamSpec *pspec, gpointer user_data);
static void _on_night_light_toggled (GtkSwitch *toggle, GParamSpec *pspec, gpointer user_data);
static void _on_dnd_toggled (GtkSwitch *toggle, GParamSpec *pspec, gpointer user_data);

static void
set_power_profile (const gchar *profile)
{
  GError *error = NULL;
  g_autoptr(GVariant) result = NULL;
  g_autoptr(GDBusConnection) connection = g_bus_get_sync (G_BUS_TYPE_SYSTEM, NULL, &error);

  if (connection != NULL) {
    result = g_dbus_connection_call_sync (
      connection,
      "net.hadess.PowerProfiles",
      "/org/freedesktop/PowerProfiles",
      "org.freedesktop.PowerProfiles",
      "SetProfile",
      g_variant_new ("(s)", profile),
      NULL,
      G_DBUS_CALL_FLAGS_NONE,
      -1,
      NULL,
      &error);
  }

  if (error) {
    g_warning ("Failed to set power profile: %s", error->message);
    g_error_free (error);
  }
}

static void
toggle_night_light (gboolean enable)
{
  g_info ("Night Light %s", enable ? "ON" : "OFF");
}

static void
toggle_dnd (gboolean enable)
{
  g_info ("Do Not Disturb %s", enable ? "ON" : "OFF");
}

static void
set_volume (gdouble level)
{
  g_autofree gchar *command = g_strdup_printf (
    "wpctl set-volume @DEFAULT_AUDIO_SINK@ %.0f%%", level * 100);
  g_spawn_command_line_async (command, NULL);
}

static void
set_brightness (gdouble level)
{
  int percent = (int)(level * 100);
  g_autoptr(GDir) dir = g_dir_open ("/sys/class/backlight", 0, NULL);
  const gchar *name;

  if (dir != NULL) {
    while ((name = g_dir_read_name (dir)) != NULL) {
      g_autofree gchar *base = g_build_filename ("/sys/class/backlight", name, NULL);
      g_autofree gchar *max_path = g_build_filename (base, "max_brightness", NULL);
      g_autofree gchar *brightness_path = g_build_filename (base, "brightness", NULL);
      g_autofree gchar *max_text = NULL;

      if (g_file_get_contents (max_path, &max_text, NULL, NULL)) {
        gint max = atoi (max_text);
        FILE *fp;

        if (max > 0) {
          fp = fopen (brightness_path, "w");
          if (fp) {
            fprintf (fp, "%d", (percent * max) / 100);
            fclose (fp);
            break;
          }
        }
      }
    }
  }
  g_info ("Brightness set to %d%%", percent);
}

/* Applet class initialization */
static void
quick_settings_applet_class_init (QuickSettingsApletClass *klass)
{
}

/* Applet instance initialization */
static void
quick_settings_applet_init (QuickSettingsAplet *applet)
{
  GtkWidget *grid;
  GtkWidget *switch_widget;
  GtkWidget *scale_widget;
  GtkWidget *dropdown_widget;
  GtkWidget *label;
  GtkWidget *separator;
  GtkStringList *store;

  /* Set up the main applet box */
  applet->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_widget_set_size_request (applet->box, -1, 40);
  gtk_widget_set_parent (applet->box, GTK_WIDGET (applet));

  /* Build the Quick Settings grid */
  grid = gtk_grid_new ();
  gtk_grid_set_row_spacing (GTK_GRID (grid), 2);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 4);
  gtk_widget_set_hexpand (grid, TRUE);
  gtk_widget_set_vexpand (grid, TRUE);

  /* Wi-Fi Toggle */
  label = gtk_label_new_with_mnemonic (_("_Wi-Fi"));
  gtk_grid_attach (GTK_GRID (grid), label, 0, 0, 1, 1);

  switch_widget = gtk_switch_new ();
  gtk_switch_set_active (GTK_SWITCH (switch_widget), TRUE);
  g_signal_connect (switch_widget, "notify::active",
                    G_CALLBACK (_on_wifi_toggled), applet);
  gtk_grid_attach (GTK_GRID (grid), switch_widget, 1, 0, 1, 1);

  /* Bluetooth Toggle */
  label = gtk_label_new_with_mnemonic (_("_Bluetooth"));
  gtk_grid_attach (GTK_GRID (grid), label, 0, 1, 1, 1);

  switch_widget = gtk_switch_new ();
  gtk_switch_set_active (GTK_SWITCH (switch_widget), TRUE);
  g_signal_connect (switch_widget, "notify::active",
                    G_CALLBACK (_on_bluetooth_toggled), applet);
  gtk_grid_attach (GTK_GRID (grid), switch_widget, 1, 1, 1, 1);

  /* Separator */
  separator = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
  gtk_grid_attach (GTK_GRID (grid), separator, 0, 2, 2, 1);

  /* Volume Scale */
  label = gtk_label_new_with_mnemonic (_("_Volume"));
  gtk_grid_attach (GTK_GRID (grid), label, 0, 3, 1, 1);

  scale_widget = gtk_scale_new_with_range (GTK_ORIENTATION_HORIZONTAL, 0.0, 1.0, 0.1);
  gtk_range_set_value (GTK_RANGE (scale_widget), 0.7);
  g_signal_connect (scale_widget, "value-changed",
                    G_CALLBACK (_on_volume_changed), applet);
  gtk_grid_attach (GTK_GRID (grid), scale_widget, 1, 3, 1, 1);

  /* Brightness Scale */
  label = gtk_label_new_with_mnemonic (_("_Brightness"));
  gtk_grid_attach (GTK_GRID (grid), label, 0, 4, 1, 1);

  scale_widget = gtk_scale_new_with_range (GTK_ORIENTATION_HORIZONTAL, 0.0, 1.0, 0.1);
  gtk_range_set_value (GTK_RANGE (scale_widget), 0.8);
  g_signal_connect (scale_widget, "value-changed",
                    G_CALLBACK (_on_brightness_changed), applet);
  gtk_grid_attach (GTK_GRID (grid), scale_widget, 1, 4, 1, 1);

  /* Separator */
  separator = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
  gtk_grid_attach (GTK_GRID (grid), separator, 0, 5, 2, 1);

  /* Power Profile DropDown */
  label = gtk_label_new_with_mnemonic (_("Powe_r Profile"));
  gtk_grid_attach (GTK_GRID (grid), label, 0, 6, 1, 1);

  store = gtk_string_list_new ((const char *[]) { "Power Saver", "Balanced", "Performance", NULL });
  dropdown_widget = gtk_drop_down_new (G_LIST_MODEL (store), NULL);
  g_object_unref (store);
  gtk_drop_down_set_selected (GTK_DROP_DOWN (dropdown_widget), 1);
  g_signal_connect (dropdown_widget, "notify::selected",
                    G_CALLBACK (_on_power_profile_changed), applet);
  gtk_grid_attach (GTK_GRID (grid), dropdown_widget, 1, 6, 1, 1);

  /* Night Light Toggle */
  label = gtk_label_new_with_mnemonic (_("_Night Light"));
  gtk_grid_attach (GTK_GRID (grid), label, 0, 7, 1, 1);

  switch_widget = gtk_switch_new ();
  gtk_switch_set_active (GTK_SWITCH (switch_widget), FALSE);
  g_signal_connect (switch_widget, "notify::active",
                    G_CALLBACK (_on_night_light_toggled), applet);
  gtk_grid_attach (GTK_GRID (grid), switch_widget, 1, 7, 1, 1);

  /* Do Not Disturb Toggle */
  label = gtk_label_new_with_mnemonic (_("_Do Not Disturb"));
  gtk_grid_attach (GTK_GRID (grid), label, 0, 8, 1, 1);

  switch_widget = gtk_switch_new ();
  gtk_switch_set_active (GTK_SWITCH (switch_widget), FALSE);
  g_signal_connect (switch_widget, "notify::active",
                    G_CALLBACK (_on_dnd_toggled), applet);
  gtk_grid_attach (GTK_GRID (grid), switch_widget, 1, 8, 1, 1);

  /* Pack grid into applet box */
  gtk_box_append (GTK_BOX (applet->box), grid);
  gtk_widget_set_visible (grid, TRUE);
}

static void
_on_wifi_toggled (GtkSwitch *toggle, GParamSpec *pspec, gpointer user_data)
{
  g_info ("Wi-Fi toggle: %s", gtk_switch_get_active (toggle) ? "ON" : "OFF");
}

static void
_on_bluetooth_toggled (GtkSwitch *toggle, GParamSpec *pspec, gpointer user_data)
{
  g_info ("Bluetooth toggle: %s", gtk_switch_get_active (toggle) ? "ON" : "OFF");
}

static void
_on_volume_changed (GtkScale *scale, gpointer user_data)
{
  gdouble value = gtk_range_get_value (GTK_RANGE (scale));
  set_volume (value);
  g_info ("Volume set to %.0f%%", value * 100);
}

static void
_on_brightness_changed (GtkScale *scale, gpointer user_data)
{
  gdouble value = gtk_range_get_value (GTK_RANGE (scale));
  set_brightness (value);
  g_info ("Brightness set to %.0f%%", value * 100);
}

static void
_on_power_profile_changed (GtkDropDown *dropdown, GParamSpec *pspec, gpointer user_data)
{
  static const gchar *profile_ids[] = {
    "power-saver", "balanced", "performance"
  };
  guint selected = gtk_drop_down_get_selected (dropdown);

  if (selected < G_N_ELEMENTS (profile_ids)) {
    g_info ("Power profile changed to: %s", profile_ids[selected]);
    set_power_profile (profile_ids[selected]);
  }
}

static void
_on_night_light_toggled (GtkSwitch *toggle, GParamSpec *pspec, gpointer user_data)
{
  gboolean active = gtk_switch_get_active (toggle);
  toggle_night_light (active);
}

static void
_on_dnd_toggled (GtkSwitch *toggle, GParamSpec *pspec, gpointer user_data)
{
  gboolean active = gtk_switch_get_active (toggle);
  toggle_dnd (active);
}
