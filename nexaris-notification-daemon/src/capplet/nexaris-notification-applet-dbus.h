/* nexaris-notification-applet-dbus.h - Nexaris Notification Applet - D-Bus Context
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

#ifndef __Nexaris_NOTIFICATION_APPLET_DBUS_H__
#define __Nexaris_NOTIFICATION_APPLET_DBUS_H__

#include <gio/gio.h>

G_BEGIN_DECLS

/* D-Bus context structure for notification daemon communication */
typedef struct {
  GDBusProxy *daemon_proxy;
  gboolean    daemon_available;
  guint       watch_id;
} NexarisNotificationDBusContext;

/* Context creation/cleanup */
NexarisNotificationDBusContext *dbus_context_new (void);
void dbus_context_free (NexarisNotificationDBusContext *context);

/* Connection management */
gboolean dbus_context_connect (NexarisNotificationDBusContext *context);
void dbus_context_disconnect (NexarisNotificationDBusContext *context);
gboolean dbus_context_is_available (NexarisNotificationDBusContext *context);

/* Notification daemon method calls */
guint dbus_context_get_notification_count (NexarisNotificationDBusContext *context);
gboolean dbus_context_clear_notification_history (NexarisNotificationDBusContext *context);
gboolean dbus_context_mark_all_notifications_as_read (NexarisNotificationDBusContext *context);
GVariant *dbus_context_get_notification_history (NexarisNotificationDBusContext *context);

G_END_DECLS

#endif /* __Nexaris_NOTIFICATION_APPLET_DBUS_H__ */
