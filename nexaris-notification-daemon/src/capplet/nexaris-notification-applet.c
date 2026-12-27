/* nexaris-notification-applet.c - Nexaris Notification Applet
 *
 * Copyright (c) 2020 Robert Buj <robert.buj@gmail.com>
 * Copyright (C) 2020-2021 Nexaris Developers
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301  USA
 */

#include "config.h"

#include <glib.h>
#include <glib/gi18n-lib.h>
#include <gtk/gtk.h>
#include <nexaris-panel-applet.h>
#include <gio/gio.h>

#define Nexaris_DESKTOP_USE_UNSTABLE_API
#include <libnexaris-desktop/nexaris-desktop-utils.h>

#include "constants.h"
#include "nexaris-notification-applet-dbus.h"
#include "nexaris-notification-applet-history.h"

typedef struct
{
  NexarisPanelApplet *applet;

  GtkWidget       *status_image;
  GtkWidget       *overlay;
  GtkWidget       *count_label;
  GSimpleActionGroup *action_group;
  GSimpleAction   *dnd_action;
  GSimpleAction   *history_action;
  GSettings       *settings;
  guint            unread_count;
  guint            update_timer_id;

  NexarisNotificationDBusContext    *dbus_context;
  NexarisNotificationHistoryContext *history_context;
} NexarisNotificationApplet;

static void
show_about      (GSimpleAction            *action,
                 GVariant                 *parameter,
                 NexarisNotificationApplet *applet);
static void
call_properties (GSimpleAction            *action,
                 GVariant                 *parameter,
                 NexarisNotificationApplet *applet);
static void
call_show_history (GSimpleAction            *action,
                   GVariant                 *parameter,
                   NexarisNotificationApplet *applet);
static void
call_clear_history (GSimpleAction            *action,
                    GVariant                 *parameter,
                    NexarisNotificationApplet *applet);
static void
call_mark_all_read (GSimpleAction            *action,
                    GVariant                 *parameter,
                    NexarisNotificationApplet *applet);

/* D-Bus and notification history functions */
static void
setup_daemon_connection (NexarisNotificationApplet *applet);
static void
update_unread_count     (NexarisNotificationApplet *applet);
static void
update_applet_display   (NexarisNotificationApplet *applet);
static void
update_count_badge      (NexarisNotificationApplet *applet);
static gboolean
periodic_update_count   (NexarisNotificationApplet *applet);

/* Click handler functions */
static void
applet_button_press_cb  (GtkGestureClick           *gesture,
                         gint                       n_press,
                         gdouble                    x,
                         gdouble                    y,
                         NexarisNotificationApplet *applet);
static void
toggle_do_not_disturb   (NexarisNotificationApplet *applet);

static const char* notification_properties[] = {
  "nexaris-notification-properties",
};

static void
applet_destroy (NexarisPanelApplet *applet_widget,
                NexarisNotificationApplet *applet)
{
  g_assert (applet);

  if (applet->update_timer_id > 0)
    g_source_remove (applet->update_timer_id);

  if (applet->dbus_context) {
    dbus_context_free (applet->dbus_context);
  }

  if (applet->history_context) {
    history_context_free (applet->history_context);
  }

  g_object_unref (applet->settings);
  g_object_unref (applet->dnd_action);
  g_object_unref (applet->history_action);
  g_object_unref (applet->action_group);
  g_free (applet);
}

static void
call_show_history (GSimpleAction            *action,
                   GVariant                 *parameter,
                   NexarisNotificationApplet *applet)
{
  (void) action;
  (void) parameter;

  if (applet->history_context)
    show_notification_history (applet->history_context);
}

static void
call_clear_history (GSimpleAction            *action,
                    GVariant                 *parameter,
                    NexarisNotificationApplet *applet)
{
  (void) action;
  (void) parameter;

  if (dbus_context_clear_notification_history (applet->dbus_context))
    update_unread_count (applet);
}

static void
call_mark_all_read (GSimpleAction            *action,
                    GVariant                 *parameter,
                    NexarisNotificationApplet *applet)
{
  (void) action;
  (void) parameter;

  /* Update count after marking all as read */
  if (dbus_context_mark_all_notifications_as_read (applet->dbus_context))
    update_unread_count (applet);
}

static void
call_properties (GSimpleAction            *action,
                 GVariant                 *parameter,
                 NexarisNotificationApplet *applet)
{
  gsize i;
  (void) action;
  (void) parameter;

  for (i = 0; i < G_N_ELEMENTS (notification_properties); i++) {
    char *programpath = g_find_program_in_path (notification_properties[i]);

    if (programpath != NULL) {
      g_free (programpath);
      nexaris_gdk_spawn_command_line_on_screen (gdk_display_get_default (),
                                             notification_properties[i],
                                             NULL);
      return;
    }
  }
}

static void
show_about (GSimpleAction            *action,
            GVariant                 *parameter,
            NexarisNotificationApplet *applet)
{
  static const char *authors[] = {
    "Nexaris Developers",
    "Robert Buj <robert.buj@gmail.com>",
    NULL
  };
  (void) action;
  (void) parameter;
  (void) applet;

  GtkWidget *about = g_object_new (GTK_TYPE_ABOUT_DIALOG,
                         "program-name", _("Notification Status"),
                         "title", _("About Notification Status"),
                         "version", VERSION,
                         "copyright", _("Copyright \xc2\xa9 2021 Nexaris developers"),
                         "comments", _("Monitor and control notification status."),
                         "authors", authors,
                         "translator-credits", _("translator-credits"),
                         "logo_icon_name", "nexaris-notification-properties",
                         NULL);

  g_signal_connect_swapped (about, "response",
                            G_CALLBACK (gtk_window_destroy), about);
  gtk_widget_set_visible (about, TRUE);
}

static void
set_status_image (NexarisNotificationApplet *applet,
                  gboolean                dnd_active,
                  gboolean                history_enabled)
{
  const char *icon_name;
  gint size;

  if (dnd_active && history_enabled) {
    icon_name = "user-busy";
  } else if (dnd_active && !history_enabled) {
    icon_name = "user-offline";
  } else if (!dnd_active && !history_enabled) {
    icon_name = "user-invisible";
  } else {
    icon_name = "user-available";
  }

  size = (gint) nexaris_panel_applet_get_size (applet->applet);

  gtk_image_set_pixel_size (GTK_IMAGE (applet->status_image), size);
  gtk_image_set_from_icon_name (GTK_IMAGE (applet->status_image), icon_name);

  gtk_widget_set_visible (GTK_WIDGET (applet->applet), TRUE);
}

static void
settings_changed (GSettings              *settings,
                  gchar                  *key,
                  NexarisNotificationApplet *applet)
{
  if (g_strcmp0 (GSETTINGS_KEY_DO_NOT_DISTURB, key) == 0) {
    g_simple_action_set_state (applet->dnd_action,
                               g_variant_new_boolean (g_settings_get_boolean (settings, key)));
  } else if (g_strcmp0 (GSETTINGS_KEY_HISTORY_ENABLED, key) == 0) {
    g_simple_action_set_state (applet->history_action,
                               g_variant_new_boolean (g_settings_get_boolean (settings, key)));
  }

  update_applet_display (applet);
}

static void
dnd_change_state_cb (GSimpleAction *action,
                     GVariant      *value,
                     gpointer       user_data)
{
  NexarisNotificationApplet *applet = user_data;

  g_simple_action_set_state (action, value);
  g_settings_set_boolean (applet->settings, GSETTINGS_KEY_DO_NOT_DISTURB,
                          g_variant_get_boolean (value));
}

static void
history_change_state_cb (GSimpleAction *action,
                         GVariant      *value,
                         gpointer       user_data)
{
  NexarisNotificationApplet *applet = user_data;

  g_simple_action_set_state (action, value);
  g_settings_set_boolean (applet->settings, GSETTINGS_KEY_HISTORY_ENABLED,
                          g_variant_get_boolean (value));
}

static void
applet_size_changed (NexarisPanelApplet *applet_widget,
                     int arg1,
                     NexarisNotificationApplet *applet)
{
  update_applet_display (applet);
}

static void
setup_daemon_connection (NexarisNotificationApplet *applet)
{
  if (dbus_context_connect (applet->dbus_context)) {
    update_unread_count (applet);
  } else {
    applet->unread_count = 0;
  }

  /* Update history context with new daemon connection */
  if (applet->history_context) {
    history_context_update_dbus (applet->history_context, applet->dbus_context);
  }
}

static void
update_unread_count (NexarisNotificationApplet *applet)
{
  applet->unread_count = dbus_context_get_notification_count (applet->dbus_context);
  update_applet_display (applet);
}

static void
update_applet_display (NexarisNotificationApplet *applet)
{
  gboolean dnd_active;
  gboolean history_enabled;

  dnd_active = g_settings_get_boolean (applet->settings, GSETTINGS_KEY_DO_NOT_DISTURB);
  history_enabled = g_settings_get_boolean (applet->settings, GSETTINGS_KEY_HISTORY_ENABLED);

  g_autoptr(GString) tooltip = g_string_new (NULL);

  /* Prefix */
  if (dnd_active)
    g_string_append (tooltip, "Do Not Disturb");
  else if (!dbus_context_is_available (applet->dbus_context))
    {
      gtk_widget_set_tooltip_text (GTK_WIDGET (applet->applet),
                                   _("Notifications (daemon unavailable)"));
      set_status_image (applet, dnd_active, history_enabled);
      update_count_badge (applet);
      return;
    }
  else
    g_string_append (tooltip, "Notifications");

  /* Suffix */
  if (!history_enabled)
    g_string_append_printf (tooltip, " %s", _("(privacy mode)"));
  else if (applet->unread_count > 99)
    g_string_append_printf (tooltip, " %s", _("(99+ unread)"));
  else if (applet->unread_count > 0)
    g_string_append_printf (tooltip, " (%d unread)", applet->unread_count);

  gtk_widget_set_tooltip_text (GTK_WIDGET (applet->applet), tooltip->str);

  set_status_image (applet, dnd_active, history_enabled);
  update_count_badge (applet);
}

static void
applet_button_press_cb (GtkGestureClick           *gesture,
                        gint                       n_press,
                        gdouble                    x,
                        gdouble                    y,
                        NexarisNotificationApplet *applet)
{
  guint button;

  (void) n_press;
  (void) x;
  (void) y;

  button = gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture));

  switch (button) {
    case 1: /* Left click */
      if (applet->history_context) {
        show_notification_history (applet->history_context);
      }
      break;

    case 2: /* Middle click */
      toggle_do_not_disturb (applet);
      break;

    case 3: /* Right click handled by the panel context menu */
    default:
      break;
  }
}

static void
toggle_do_not_disturb (NexarisNotificationApplet *applet)
{
  gboolean current_state;

  current_state = g_settings_get_boolean (applet->settings, GSETTINGS_KEY_DO_NOT_DISTURB);
  g_settings_set_boolean (applet->settings, GSETTINGS_KEY_DO_NOT_DISTURB, !current_state);
}

static gboolean
notification_applet_activate (NexarisPanelApplet        *applet_widget,
                              const gchar            *action,
                              guint32                 timestamp,
                              NexarisNotificationApplet *applet)
{
  if (g_strcmp0 (action, "show-history") == 0) {
    if (applet->history_context) {
      show_notification_history (applet->history_context);
    }
    return TRUE;
  } else if (g_strcmp0 (action, "toggle-dnd") == 0) {
    toggle_do_not_disturb (applet);
    return TRUE;
  }
  return FALSE;
}

static void
update_count_badge (NexarisNotificationApplet *applet)
{
  gchar *count_text;
  gboolean history_enabled = g_settings_get_boolean (applet->settings, GSETTINGS_KEY_HISTORY_ENABLED);

  /* Only show count badges when history is enabled and there are notifications */
  if (history_enabled && applet->unread_count > 0) {
    if (applet->unread_count > 99) {
      count_text = g_strdup ("99+");
    } else {
      count_text = g_strdup_printf ("%u", applet->unread_count);
    }
    gtk_label_set_text (GTK_LABEL (applet->count_label), count_text);
    gtk_widget_set_visible (applet->count_label, TRUE);
    g_free (count_text);
  } else {
    /* Hide badge when no unread notifications */
    gtk_widget_set_visible (applet->count_label, FALSE);
  }
}

static gboolean
periodic_update_count (NexarisNotificationApplet *applet)
{
  if (applet && dbus_context_is_available (applet->dbus_context)) {
    update_unread_count (applet);
  }
  return TRUE; /* Continue periodic updates */
}

static NexarisNotificationApplet*
applet_main (NexarisPanelApplet *applet_widget)
{
  NexarisNotificationApplet *applet;
  GtkGesture *gesture;

#ifndef ENABLE_IN_PROCESS
  g_set_application_name (_("Notification Status"));
  gtk_window_set_default_icon_name ("nexaris-notification-properties");
#endif

  applet = g_new (NexarisNotificationApplet, 1);
  applet->applet = applet_widget;
  applet->settings = g_settings_new (GSETTINGS_SCHEMA);

  /* Initialize D-Bus context and notification state */
  applet->dbus_context = dbus_context_new ();
  applet->unread_count = 0;
  applet->update_timer_id = 0;

#ifndef ENABLE_IN_PROCESS
  /* needed to clamp ourselves to the panel size */
  nexaris_panel_applet_set_flags (Nexaris_PANEL_APPLET (applet->applet), Nexaris_PANEL_APPLET_EXPAND_MINOR);
#endif

  /* Create overlay for icons and count badge */
  applet->overlay = gtk_overlay_new ();

  /* Create status icon */
  applet->status_image = gtk_image_new ();

  /* Add status icon as main overlay child */
  gtk_overlay_set_child (GTK_OVERLAY (applet->overlay), applet->status_image);

  /* Create count badge label */
  applet->count_label = gtk_label_new ("");
  gtk_widget_set_name (applet->count_label, "notification-count-badge");
  gtk_widget_set_halign (applet->count_label, GTK_ALIGN_END);
  gtk_widget_set_valign (applet->count_label, GTK_ALIGN_END);
  GtkCssProvider *css_provider = gtk_css_provider_new ();
  const gchar *css_data =
    "#notification-count-badge {"
    "  background-color: rgba(255,255,255,0.9);"
    "  color: #000000;"
    "  border-radius: 8px;"
    "  min-width: 12px;"
    "  min-height: 4px;"
    "  padding: 1px 1px;"
    "  font-size: 10px;"
    "  font-weight: bold;"
    "  text-shadow: none;"
    "  border: 1px solid rgba(0,0,0,0.1);"
    "}";
  gtk_css_provider_load_from_string (css_provider, css_data);
  gtk_style_context_add_provider_for_display (gdk_display_get_default (),
                                              GTK_STYLE_PROVIDER (css_provider),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref (css_provider);

  /* Add count label as overlay */
  gtk_overlay_add_overlay (GTK_OVERLAY (applet->overlay), applet->count_label);

  /* Add overlay to applet */
  gtk_box_append (GTK_BOX (applet_widget), applet->overlay);

  set_status_image (applet,
                    g_settings_get_boolean (applet->settings, GSETTINGS_KEY_DO_NOT_DISTURB),
                    g_settings_get_boolean (applet->settings, GSETTINGS_KEY_HISTORY_ENABLED));

  /* click handling: left button shows history, middle button toggles DND.
   * The right button is handled by the panel applet context menu. */
  gesture = gtk_gesture_click_new ();
  gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
  g_signal_connect (gesture, "pressed",
                    G_CALLBACK (applet_button_press_cb), applet);
  gtk_widget_add_controller (GTK_WIDGET (applet_widget),
                             GTK_EVENT_CONTROLLER (gesture));

  /* D-Bus activation handling */
  g_signal_connect (G_OBJECT (applet_widget), "activate",
                    G_CALLBACK (notification_applet_activate), applet);

  /* set up context menu */
  applet->action_group = g_simple_action_group_new ();

#define NOTIFICATION_ADD_ACTION(name, cb) \
  G_STMT_START { \
    GSimpleAction *action = g_simple_action_new (name, NULL); \
    g_signal_connect (action, "activate", G_CALLBACK (cb), applet); \
    g_action_map_add_action (G_ACTION_MAP (applet->action_group), G_ACTION (action)); \
    g_object_unref (action); \
  } G_STMT_END

  NOTIFICATION_ADD_ACTION ("show-history",   call_show_history);
  NOTIFICATION_ADD_ACTION ("clear-history",  call_clear_history);
  NOTIFICATION_ADD_ACTION ("mark-all-read",  call_mark_all_read);
  NOTIFICATION_ADD_ACTION ("preferences",    call_properties);
  NOTIFICATION_ADD_ACTION ("about",          show_about);

#undef NOTIFICATION_ADD_ACTION

  applet->dnd_action = g_simple_action_new_stateful (
    "do-not-disturb", NULL,
    g_variant_new_boolean (g_settings_get_boolean (applet->settings, GSETTINGS_KEY_DO_NOT_DISTURB)));
  g_signal_connect (applet->dnd_action, "change-state",
                    G_CALLBACK (dnd_change_state_cb), applet);
  g_action_map_add_action (G_ACTION_MAP (applet->action_group),
                           G_ACTION (applet->dnd_action));

  applet->history_action = g_simple_action_new_stateful (
    "history-enabled", NULL,
    g_variant_new_boolean (g_settings_get_boolean (applet->settings, GSETTINGS_KEY_HISTORY_ENABLED)));
  g_signal_connect (applet->history_action, "change-state",
                    G_CALLBACK (history_change_state_cb), applet);
  g_action_map_add_action (G_ACTION_MAP (applet->action_group),
                           G_ACTION (applet->history_action));

  gtk_widget_insert_action_group (GTK_WIDGET (applet->applet), "notif",
                                  G_ACTION_GROUP (applet->action_group));

  nexaris_panel_applet_setup_menu_from_resource (applet->applet,
                                                 RESOURCE_PATH "menu.xml");

  g_signal_connect (G_OBJECT (applet->applet), "destroy",
                    G_CALLBACK (applet_destroy), applet);

  /* GSettings callbacks */
  g_signal_connect (G_OBJECT (applet->settings), "changed::" GSETTINGS_KEY_DO_NOT_DISTURB,
                    G_CALLBACK (settings_changed), applet);
  g_signal_connect (G_OBJECT (applet->settings), "changed::" GSETTINGS_KEY_HISTORY_ENABLED,
                    G_CALLBACK (settings_changed), applet);

  /* Create new history context */
  applet->history_context = history_context_new (applet->dbus_context,
                                                 GTK_WIDGET (applet->applet),
                                                 G_CALLBACK (update_unread_count),
                                                 applet,
                                                 applet->settings);

  setup_daemon_connection (applet);

  /* Set up periodic updates every few seconds */
#define NOTIFICATION_UPDATE_COUNT 5
  applet->update_timer_id = g_timeout_add_seconds (NOTIFICATION_UPDATE_COUNT, (GSourceFunc) periodic_update_count, applet);

  return applet;
}

static gboolean
applet_factory (NexarisPanelApplet *applet_widget,
                const gchar     *iid,
                gpointer         data)
{
  NexarisNotificationApplet *applet;
  (void) data;

  if (!strcmp (iid, "NexarisNotificationApplet")) {
    applet = applet_main (applet_widget);

    g_signal_connect (G_OBJECT (applet_widget), "change-size",
                      G_CALLBACK (applet_size_changed),
                      (gpointer) applet);

    return TRUE;
  }

  return FALSE;
}

PANEL_APPLET_FACTORY ("NexarisNotificationAppletFactory",
                                       PANEL_TYPE_APPLET,
                                       "Notification Status Applet",
                                       applet_factory,
                                       NULL)
