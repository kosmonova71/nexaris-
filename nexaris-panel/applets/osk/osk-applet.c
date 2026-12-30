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

/* The applet is a toggle: active means "show the OSK".  Explicit
 * --show/--hide commands (rather than --toggle) keep the button state
 * authoritative even if the keyboard was hidden by other means. */
static void
_on_button_toggled (GtkToggleButton *button, gpointer user_data)
{
  (void) user_data;

  _launch_osk (gtk_toggle_button_get_active (button) ? "show" : "hide");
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
}

Nexaris_PANEL_APPLET_IN_PROCESS_FACTORY ("OSKAppletFactory",
  osk_applet_get_type (), "On-Screen Keyboard", osk_factory, NULL)
