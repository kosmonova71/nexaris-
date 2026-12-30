/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*- */
/*
 * osk-applet: On-Screen Keyboard panel applet for Nexaris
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
#include <gio/gio.h>
#include <glib/gi18n.h>

#include "osk-applet.h"

/* GType registration */
#define OSK_TYPE_APPLET \
  (osk_applet_get_type ())

static void     osk_applet_init (OskApplet *applet);
static void     osk_applet_class_init (OskAppletClass *klass);

G_DEFINE_TYPE (OskApplet, osk_applet, PANEL_TYPE_APPLET)

static void
_launch_osk (const gchar *action)
{
  GError *error = NULL;
  g_autoptr(GAppInfo) app_info = g_app_info_create_from_commandline (
    g_strconcat ("nexaris-osk --", action, NULL),
    "Nexaris On-Screen Keyboard",
    G_APP_INFO_CREATE_NONE,
    &error);

  if (app_info != NULL) {
    g_app_info_launch (app_info, NULL, NULL, &error);
    if (error) {
      g_warning ("Failed to launch nexaris-osk: %s", error->message);
      g_error_free (error);
    }
  } else if (error) {
    g_warning ("Failed to create app info for nexaris-osk: %s", error->message);
    g_error_free (error);
  }
}

/* The applet is a toggle whose state mirrors the real OSK visibility.
 * nexaris-osk owns the org.nexaris.OSK bus name while running and
 * answers "--query-visible" on the caller's stdout via the normal
 * GApplication command-line forwarding, so the panel can ask the live
 * instance instead of guessing. */
static gboolean
_osk_name_owned (void)
{
  g_autoptr(GDBusConnection) bus = NULL;
  g_autoptr(GVariant) res = NULL;
  gboolean owned = FALSE;

  bus = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, NULL);
  if (bus == NULL)
    return FALSE;

  res = g_dbus_connection_call_sync (bus, "org.freedesktop.DBus",
    "/org/freedesktop/DBus", "org.freedesktop.DBus",
    "NameHasOwner", g_variant_new ("(s)", "org.nexaris.OSK"),
    G_VARIANT_TYPE ("(b)"), G_DBUS_CALL_FLAGS_NONE, 500, NULL, NULL);
  if (res != NULL)
    g_variant_get (res, "(b)", &owned);

  return owned;
}

static gboolean
_osk_query_visible (void)
{
  gchar *out = NULL, *err = NULL;
  gint status = 0;
  gboolean visible = FALSE;

  if (!g_spawn_command_line_sync ("nexaris-osk --query-visible",
                                  &out, &err, &status, NULL))
    return FALSE;

  if (out != NULL && out[0] == '1')
    visible = TRUE;

  g_free (out);
  g_free (err);
  return visible;
}

static void
_set_toggle_active (OskApplet *applet, gboolean active)
{
  if (gtk_toggle_button_get_active (
        GTK_TOGGLE_BUTTON (applet->button)) == active)
    return;

  applet->updating = TRUE;
  gtk_toggle_button_set_active (
    GTK_TOGGLE_BUTTON (applet->button), active);
  applet->updating = FALSE;
}

static void
_sync_osk_state (OskApplet *applet)
{
  if (applet->updating)
    return;

  /* Only ask the running instance; never spawn the OSK just to query
   * it, or merely having the panel would start the keyboard. */
  if (!_osk_name_owned ()) {
    _set_toggle_active (applet, FALSE);
    return;
  }

  _set_toggle_active (applet, _osk_query_visible ());
}

static gboolean
_resync_osk_state (gpointer data)
{
  _sync_osk_state ((OskApplet *) data);
  return G_SOURCE_REMOVE;
}

/* Early resync right after a launch command: if the OSK process is
 * still starting and has not claimed its bus name yet, leave the
 * toggle alone rather than flipping it back off. */
static gboolean
_resync_osk_state_lenient (gpointer data)
{
  OskApplet *applet = (OskApplet *) data;

  if (_osk_name_owned ())
    _set_toggle_active (applet, _osk_query_visible ());
  return G_SOURCE_REMOVE;
}

static gboolean
_sync_osk_state_idle (gpointer data)
{
  _sync_osk_state ((OskApplet *) data);
  return G_SOURCE_REMOVE;
}

/* Explicit --show/--hide (rather than --toggle) keeps the command
 * deterministic; the state is then re-queried once the primary instance
 * has processed it. */
static void
_on_button_toggled (GtkToggleButton *button, gpointer user_data)
{
  OskApplet *applet = OSK_APPLET (user_data);

  if (applet->updating)
    return;

  _launch_osk (gtk_toggle_button_get_active (button) ? "show" : "hide");

  /* The command is forwarded over D-Bus asynchronously; check again
   * shortly after to pick up the real state (and cover slow starts). */
  g_timeout_add_full (G_PRIORITY_DEFAULT, 400, _resync_osk_state_lenient,
                      g_object_ref (applet), g_object_unref);
  g_timeout_add_full (G_PRIORITY_DEFAULT, 1500, _resync_osk_state,
                      g_object_ref (applet), g_object_unref);
}

static gboolean
osk_factory (NexarisPanelApplet *applet, const gchar *iid, gpointer user_data)
{
  (void) applet;
  (void) user_data;

  return g_strcmp0 (iid, "OSKApplet") == 0;
}

/* Applet class initialization */
static void
osk_applet_class_init (OskAppletClass *klass)
{
}

/* Applet instance initialization */
static void
osk_applet_init (OskApplet *applet)
{
  /* Set up the main applet box */
  applet->button = gtk_toggle_button_new ();
  gtk_widget_add_css_class (applet->button, "osk-applet-button");
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (applet->button), FALSE);
  gtk_widget_set_size_request (applet->button, 32, 32);

  /* Set the keyboard icon */
  applet->icon = gtk_image_new_from_icon_name ("preferences-desktop-keyboard");
  gtk_image_set_icon_size (GTK_IMAGE (applet->icon), GTK_ICON_SIZE_LARGE);
  gtk_button_set_child (GTK_BUTTON (applet->button), applet->icon);

  g_signal_connect (applet->button, "toggled",
                    G_CALLBACK (_on_button_toggled), applet);

  /* Add tooltip */
  gtk_widget_set_tooltip_text (applet->button, _("On-Screen Keyboard"));

  /* Pack button into applet */
  gtk_widget_set_parent (applet->button, GTK_WIDGET (applet));

  /* Sync the toggle with the real OSK state once the panel is up. */
  g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, _sync_osk_state_idle,
                   g_object_ref (applet), g_object_unref);
}

Nexaris_PANEL_APPLET_IN_PROCESS_FACTORY ("OSKAppletFactory",
  osk_applet_get_type (), "On-Screen Keyboard", osk_factory, NULL)
