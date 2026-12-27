/* nexaris-notification-applet.c - Nexaris Notification Applet - History
 *
 * Copyright (C) 2025 Nexaris Developers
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

#include <glib/gi18n-lib.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#include "nexaris-notification-applet-history.h"
#include "../common/constants.h"

#define IMAGE_SIZE 48

static GtkWidget *
create_notification_icon (const gchar *icon_name)
{
  GtkWidget *image;

  if (icon_name && *icon_name && g_path_is_absolute (icon_name))
    image = gtk_image_new_from_file (icon_name);
  else if (icon_name && *icon_name)
    image = gtk_image_new_from_icon_name (icon_name);
  else
    image = gtk_image_new_from_icon_name ("nexaris-notification-properties");

  gtk_image_set_pixel_size (GTK_IMAGE (image), IMAGE_SIZE);
  gtk_widget_set_valign (image, GTK_ALIGN_CENTER);
  return image;
}

static void
popover_closed_cb (GtkPopover                        *popover,
                   NexarisNotificationHistoryContext *context)
{
  context->history_popup = NULL;
  gtk_widget_unparent (GTK_WIDGET (popover));
}

static GtkWidget *
create_notification_row (guint id, const gchar *app_name, const gchar *app_icon,
                         const gchar *summary, const gchar *body, gint64 timestamp, guint urgency)
{
  GtkWidget *row, *hbox, *icon_image, *content_box;
  GtkWidget *title_label, *body_label, *time_label;
  GDateTime *dt;
  gchar *time_str, *markup;

  /* Urgency constants matching daemon.h */
  enum { URGENCY_LOW = 0, URGENCY_NORMAL = 1, URGENCY_CRITICAL = 2 };

  (void) id;

  /* Format timestamp */
  dt = g_date_time_new_from_unix_local (timestamp / G_TIME_SPAN_SECOND);
  time_str = g_date_time_format (dt, "%H:%M");
  g_date_time_unref (dt);

  /* Create row container for the entire notification */
  row = gtk_list_box_row_new ();
  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_widget_set_margin_start (hbox, 6);
  gtk_widget_set_margin_end (hbox, 6);
  gtk_widget_set_margin_top (hbox, 6);
  gtk_widget_set_margin_bottom (hbox, 6);

  const gchar *row_css = NULL;

  switch (urgency) {
    case URGENCY_CRITICAL:
      row_css = ".history-urgency-critical { box-shadow: inset 30px 0 0 0 #CC0000; }";
      break;
    case URGENCY_LOW:
      row_css = ".history-urgency-low { opacity: 0.6; }";
      break;
    case URGENCY_NORMAL:
    default:
      break;
  }

  /* Apply CSS styling for urgency */
  if (row_css != NULL) {
    GtkCssProvider *provider = gtk_css_provider_new ();
    gtk_widget_add_css_class (row, urgency == URGENCY_CRITICAL ? "history-urgency-critical"
                                                               : "history-urgency-low");
    gtk_css_provider_load_from_string (provider, row_css);
    gtk_style_context_add_provider_for_display (gdk_display_get_default (), GTK_STYLE_PROVIDER (provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref (provider);
  }

  icon_image = create_notification_icon (app_icon);

  content_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 3);

  /* Title */
  markup = g_markup_printf_escaped ("<b>%s</b>", summary ? summary : _("(No summary)"));
  title_label = gtk_label_new (NULL);
  gtk_label_set_markup (GTK_LABEL (title_label), markup);
  gtk_widget_set_halign (title_label, GTK_ALIGN_START);
  gtk_label_set_ellipsize (GTK_LABEL (title_label), PANGO_ELLIPSIZE_END);
  gtk_label_set_max_width_chars (GTK_LABEL (title_label), 40);
  g_free (markup);

  /* Body */
  body_label = NULL;
  if (body && *body) {
    body_label = gtk_label_new (NULL);
    gtk_label_set_markup (GTK_LABEL (body_label), body);
    gtk_widget_set_halign (body_label, GTK_ALIGN_START);
    gtk_label_set_ellipsize (GTK_LABEL (body_label), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars (GTK_LABEL (body_label), 40);

    /* Set tooltip in case the body overflows */
    gchar *tooltip_text = g_strdup_printf ("%s\n%s", summary, body);
    gtk_widget_set_tooltip_text (row, tooltip_text);
    g_free (tooltip_text);
  }

  /* Time and app label */
  markup = g_markup_printf_escaped ("<small>%s - %s</small>",
                                     app_name ? app_name : _("Unknown"),
                                     time_str);
  time_label = gtk_label_new (NULL);
  gtk_label_set_markup (GTK_LABEL (time_label), markup);
  gtk_widget_set_halign (time_label, GTK_ALIGN_START);
  g_free (markup);
  g_free (time_str);

  /* Pack content box */
  gtk_box_append (GTK_BOX (content_box), title_label);
  if (body_label)
    gtk_box_append (GTK_BOX (content_box), body_label);
  gtk_box_append (GTK_BOX (content_box), time_label);

  /* Pack horizontal box */
  gtk_box_append (GTK_BOX (hbox), icon_image);
  gtk_widget_set_hexpand (content_box, TRUE);
  gtk_box_append (GTK_BOX (hbox), content_box);

  gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), hbox);

  return row;
}

static void
clear_history (GtkWidget                      *button,
               NexarisNotificationHistoryContext *context)
{
  (void) button;

  /* Clear the notification history */
  if (dbus_context_clear_notification_history (context->dbus_context)) {
    /* Trigger count update after clearing */
    if (context->count_update_callback) {
      ((void (*)(gpointer)) context->count_update_callback) (context->count_update_user_data);
    }
  }

  /* Close the popup */
  if (context->history_popup) {
    gtk_popover_popdown (GTK_POPOVER (context->history_popup));
  }
}

static void
dnd_toggle_clicked (GtkCheckButton                 *toggle,
                    NexarisNotificationHistoryContext *context)
{
  gboolean active = gtk_check_button_get_active (toggle);

  if (context->settings) {
    g_settings_set_boolean (context->settings, "do-not-disturb", active);
  }
}


NexarisNotificationHistoryContext *
history_context_new (NexarisNotificationDBusContext *dbus_context,
                     GtkWidget                   *main_widget,
                     GCallback                    count_update_callback,
                     gpointer                     count_update_user_data,
                     GSettings                   *settings)
{
  NexarisNotificationHistoryContext *context = g_new0 (NexarisNotificationHistoryContext, 1);
  context->dbus_context = dbus_context;
  context->main_widget = main_widget;
  context->history_popup = NULL;
  context->count_update_callback = count_update_callback;
  context->count_update_user_data = count_update_user_data;
  context->settings = settings;
  return context;
}

void
history_context_free (NexarisNotificationHistoryContext *context)
{
  if (context) {
    if (context->history_popup) {
      gtk_widget_unparent (context->history_popup);
      context->history_popup = NULL;
    }
    g_free (context);
  }
}

void
history_context_update_dbus (NexarisNotificationHistoryContext *context,
                             NexarisNotificationDBusContext    *dbus_context)
{
  if (context) {
    context->dbus_context = dbus_context;
  }
}

static gint
get_max_content_height (GtkWidget *reference_widget)
{
  /* Wayland does not let clients position or query the screen directly,
   * so derive the maximum popup height from the monitor geometry. */
  GdkDisplay *display = gtk_widget_get_display (reference_widget);
  GListModel *monitors = display ? gdk_display_get_monitors (display) : NULL;
  gint max_content_height = 500;

  if (monitors && g_list_model_get_n_items (monitors) > 0) {
    GdkMonitor *monitor = g_list_model_get_item (monitors, 0);

    if (monitor) {
      GdkRectangle geometry;

      gdk_monitor_get_geometry (monitor, &geometry);
      max_content_height = (geometry.height * 0.8) - 100;
      g_object_unref (monitor);
    }
  }

  return MAX (max_content_height, 100);
}

void
show_notification_history (NexarisNotificationHistoryContext *context)
{
  GtkWidget *popover;
  GtkWidget *vbox;
  GtkWidget *scrolled_window;
  GtkWidget *list_box;
  GtkWidget *button_box;
  GtkWidget *dnd_toggle;
  GtkWidget *clear_button;
  GtkWidget *close_button;
  GVariant *result;
  GVariantIter *iter;
  guint id, urgency;
  gchar *app_name, *app_icon, *summary, *body;
  gint64 timestamp, closed_timestamp;
  guint reason;
  gboolean read;
  gint max_content_height;
  gint content_height;
  gint notification_count;

  if (!dbus_context_is_available (context->dbus_context)) {
    g_warning ("Cannot show history: daemon not available");
    return;
  }

  /* Check if history is enabled */
  if (context->settings && !g_settings_get_boolean (context->settings, GSETTINGS_KEY_HISTORY_ENABLED)) {
    g_warning ("Cannot show history: history is disabled for privacy");
    return;
  }

  /* If popup already exists, close it (basically toggle off) */
  if (context->history_popup) {
    gtk_popover_popdown (GTK_POPOVER (context->history_popup));
    return;
  }

  /* Get notification history from daemon */
  result = dbus_context_get_notification_history (context->dbus_context);

  if (!result) {
    g_warning ("Failed to get notification history");
    return;
  }

  /* Trigger count update since accessing history marks all as read */
  if (context->count_update_callback) {
    ((void (*)(gpointer)) context->count_update_callback) (context->count_update_user_data);
  }

  /* Present the history as a popover anchored to the applet, which on
   * Wayland is positioned by the compositor relative to its parent. */
  popover = gtk_popover_new ();
  gtk_widget_set_name (popover, "notification-history-popup");

  context->history_popup = popover;
  g_signal_connect (popover, "closed", G_CALLBACK (popover_closed_cb), context);
  gtk_widget_set_parent (popover, context->main_widget);

  /* Create main container */
  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_widget_set_margin_start (vbox, 12);
  gtk_widget_set_margin_end (vbox, 12);
  gtk_widget_set_margin_top (vbox, 12);
  gtk_widget_set_margin_bottom (vbox, 12);
  gtk_popover_set_child (GTK_POPOVER (popover), vbox);

  /* Create list box for all notifications */
  list_box = gtk_list_box_new ();
  gtk_list_box_set_selection_mode (GTK_LIST_BOX (list_box), GTK_SELECTION_NONE);

  /* Get history data and add to list */
  notification_count = 0;
  g_variant_get (result, "(a(ussssxxuub))", &iter);

  while (g_variant_iter_loop (iter, "(ussssxxuub)",
                              &id, &app_name, &app_icon, &summary, &body,
                              &timestamp, &closed_timestamp, &reason, &urgency, &read)) {
    notification_count++;
    /* Add each notification as a new row in the list */
    GtkWidget *row = create_notification_row (id, app_name, app_icon, summary, body, timestamp, urgency);
    gtk_list_box_insert (GTK_LIST_BOX (list_box), row, -1);
  }

  g_variant_iter_free (iter);
  g_variant_unref (result);

  /* Add message if list is empty */
  if (gtk_list_box_get_row_at_index (GTK_LIST_BOX (list_box), 0) == NULL) {
    GtkWidget *row = gtk_list_box_row_new ();
    GtkWidget *label = gtk_label_new (_("No notifications"));
    gtk_widget_set_sensitive (label, FALSE);
    gtk_widget_set_margin_start (row, 12);
    gtk_widget_set_margin_end (row, 12);
    gtk_widget_set_margin_top (row, 12);
    gtk_widget_set_margin_bottom (row, 12);
    gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), label);
    gtk_list_box_insert (GTK_LIST_BOX (list_box), row, -1);
  }

  /* Add this window for the list of notifications */
  scrolled_window = gtk_scrolled_window_new ();
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled_window),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

  /* Calculate to ensure the popup is the right height:
   * 80% of the monitor height, with some room for buttons */
  max_content_height = get_max_content_height (context->main_widget);

  content_height = 100; /* 100px minimum */
  if (notification_count > 0)
    content_height = MIN (notification_count * content_height, max_content_height);

  /* Now force the scrollable window to be the calculated height */
  gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (scrolled_window), max_content_height);
  gtk_scrolled_window_set_min_content_height (GTK_SCROLLED_WINDOW (scrolled_window), content_height);
  gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled_window), list_box);
  gtk_widget_set_vexpand (scrolled_window, TRUE);

  gtk_box_append (GTK_BOX (vbox), scrolled_window);

  /* Add a box for action buttons */
  button_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_widget_set_margin_start (button_box, 6);
  gtk_widget_set_margin_end (button_box, 6);
  gtk_widget_set_margin_top (button_box, 6);
  gtk_widget_set_margin_bottom (button_box, 6);

  /* DND toggle first */
  dnd_toggle = gtk_check_button_new_with_label (_("Do not disturb"));
  gtk_widget_set_halign (dnd_toggle, GTK_ALIGN_START);

  if (context->settings) {
    gboolean dnd_enabled = g_settings_get_boolean (context->settings, "do-not-disturb");
    gtk_check_button_set_active (GTK_CHECK_BUTTON (dnd_toggle), dnd_enabled);
  }

  g_signal_connect (dnd_toggle, "toggled", G_CALLBACK (dnd_toggle_clicked), context);
  gtk_box_append (GTK_BOX (button_box), dnd_toggle);

  /* Spacer to push buttons to the right */
  GtkWidget *spacer = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_widget_set_hexpand (spacer, TRUE);
  gtk_box_append (GTK_BOX (button_box), spacer);

  /* Then the action buttons */
  clear_button = gtk_button_new_with_label (_("Clear All"));
  close_button = gtk_button_new_with_label (_("Close"));

  g_signal_connect (clear_button, "clicked", G_CALLBACK (clear_history), context);
  g_signal_connect_swapped (close_button, "clicked", G_CALLBACK (gtk_popover_popdown), popover);

  gtk_box_append (GTK_BOX (button_box), clear_button);
  gtk_box_append (GTK_BOX (button_box), close_button);
  gtk_box_append (GTK_BOX (vbox), button_box);

  /* Show the popover anchored to the applet */
  gtk_popover_popup (GTK_POPOVER (popover));
}
