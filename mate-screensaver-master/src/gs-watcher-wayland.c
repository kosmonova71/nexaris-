/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2012-2021 MATE Developers
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * Wayland port of the idle watcher, based on ext-idle-notify-v1
 * instead of the X11 screensaver extension.
 */

#include "config.h"

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

#include <glib.h>
#include <glib-object.h>

#include <wayland-client.h>
#include "ext-idle-notify-v1-client-protocol.h"

#include "gs-watcher.h"
#include "gs-debug.h"
#include "gs-marshal.h"

enum
{
	IDLE_CHANGED,
	IDLE_NOTICE_CHANGED,
	LAST_SIGNAL
};

enum
{
	PROP_0,
	PROP_ENABLED,
	PROP_ACTIVE,
	PROP_STATUS_MESSAGE
};

#define DEFAULT_IDLE_TIMEOUT 1000

struct GSWatcherPrivate
{
	struct wl_display               *display;
	struct wl_registry              *registry;
	struct ext_idle_notifier_v1     *notifier;
	struct ext_idle_notification_v1 *notification;
	struct wl_seat                  *seat;

	guint       wayland_source;

	gboolean    enabled;
	gboolean    active;
	gboolean    is_idle;
	char       *status_message;
};

static guint signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE_WITH_PRIVATE (GSWatcher, gs_watcher, G_TYPE_OBJECT)

static void gs_watcher_finalize (GObject *object);

static void
notification_idled (void *data,
                    struct ext_idle_notification_v1 *notification,
                    uint32_t id)
{
	GSWatcher *watcher = data;
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);

	gs_debug ("ext-idle-notify: idled");

	if (!priv->is_idle)
	{
		priv->is_idle = TRUE;
		g_signal_emit (watcher, signals [IDLE_CHANGED], 0, TRUE);
	}
}

static void
notification_resumed (void *data,
                      struct ext_idle_notification_v1 *notification,
                      uint32_t id)
{
	GSWatcher *watcher = data;
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);

	gs_debug ("ext-idle-notify: resumed");

	if (priv->is_idle)
	{
		priv->is_idle = FALSE;
		g_signal_emit (watcher, signals [IDLE_CHANGED], 0, FALSE);
	}
}

static const struct ext_idle_notification_v1_listener notification_listener = {
	.idled = notification_idled,
	.resumed = notification_resumed,
};

static void
watcher_update_notification (GSWatcher *watcher)
{
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);

	if (priv->notification != NULL)
	{
		ext_idle_notification_v1_destroy (priv->notification);
		priv->notification = NULL;
	}

	if (priv->active && priv->enabled && priv->seat != NULL && priv->notifier != NULL)
	{
		priv->notification =
			ext_idle_notifier_v1_get_idle_notification (priv->notifier,
												  priv->seat,
												  DEFAULT_IDLE_TIMEOUT);
		ext_idle_notification_v1_add_listener (priv->notification,
										   &notification_listener,
										   watcher);
		wl_display_roundtrip (priv->display);
	}
}

static gboolean
wayland_dispatch (gint         fd,
                  GIOCondition condition,
                  gpointer     data)
{
	GSWatcher *watcher = data;
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);

	if (condition & (G_IO_ERR | G_IO_HUP | G_IO_NVAL))
	{
		return G_SOURCE_REMOVE;
	}

	if (wl_display_dispatch (priv->display) < 0)
	{
		if (errno != EAGAIN)
		{
			gs_debug ("wl_display_dispatch failed: %s", strerror (errno));
			return G_SOURCE_REMOVE;
		}
	}

	return G_SOURCE_CONTINUE;
}

static void
registry_global (void *data,
                 struct wl_registry *registry,
                 uint32_t name,
                 const char *interface,
                 uint32_t version)
{
	GSWatcher *watcher = data;
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);

	if (strcmp (interface, "ext_idle_notifier_v1") == 0)
	{
		priv->notifier =
			wl_registry_bind (registry, name,
							  &ext_idle_notifier_v1_interface,
							  MIN (version, 2));
	}
	else if (strcmp (interface, "wl_seat") == 0 && priv->seat == NULL)
	{
		priv->seat = wl_registry_bind (registry, name,
									   &wl_seat_interface,
									   MIN (version, 7));
	}
}

static void
registry_global_remove (void *data,
                        struct wl_registry *registry,
                        uint32_t name)
{
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_global_remove,
};

static void
gs_watcher_set_property (GObject      *object,
                         guint         prop_id,
                         const GValue *value,
                         GParamSpec   *pspec)
{
	GSWatcher *watcher = GS_WATCHER (object);
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);

	switch (prop_id)
	{
	case PROP_ENABLED:
		priv->enabled = g_value_get_boolean (value);
		watcher_update_notification (watcher);
		break;
	case PROP_ACTIVE:
		priv->active = g_value_get_boolean (value);
		watcher_update_notification (watcher);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
gs_watcher_get_property (GObject    *object,
                         guint       prop_id,
                         GValue     *value,
                         GParamSpec *pspec)
{
	GSWatcher *watcher = GS_WATCHER (object);
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);

	switch (prop_id)
	{
	case PROP_ENABLED:
		g_value_set_boolean (value, priv->enabled);
		break;
	case PROP_ACTIVE:
		g_value_set_boolean (value, priv->active);
		break;
	case PROP_STATUS_MESSAGE:
		g_value_set_string (value, priv->status_message);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
gs_watcher_class_init (GSWatcherClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->set_property = gs_watcher_set_property;
	object_class->get_property = gs_watcher_get_property;
	object_class->finalize = gs_watcher_finalize;

	signals[IDLE_CHANGED] =
		g_signal_new ("idle-changed",
		              G_TYPE_FROM_CLASS (klass),
		              G_SIGNAL_RUN_LAST,
		              G_STRUCT_OFFSET (GSWatcherClass, idle_changed),
		              NULL, NULL,
		              gs_marshal_BOOLEAN__BOOLEAN,
		              G_TYPE_BOOLEAN, 1,
		              G_TYPE_BOOLEAN);

	signals[IDLE_NOTICE_CHANGED] =
		g_signal_new ("idle-notice-changed",
		              G_TYPE_FROM_CLASS (klass),
		              G_SIGNAL_RUN_LAST,
		              G_STRUCT_OFFSET (GSWatcherClass, idle_notice_changed),
		              NULL, NULL,
		              gs_marshal_BOOLEAN__BOOLEAN,
		              G_TYPE_BOOLEAN, 1,
		              G_TYPE_BOOLEAN);

	g_object_class_install_property (object_class,
	                                 PROP_ENABLED,
	                                 g_param_spec_boolean ("enabled",
	                                                       "Enabled",
									   "Whether the watcher is enabled",
	                                                       TRUE,
	                                                       FALSE,
	                                                       TRUE,
	                                                       G_PARAM_READWRITE |
	                                                       G_PARAM_STATIC_STRINGS));

	g_object_class_install_property (object_class,
	                                 PROP_ACTIVE,
	                                 g_param_spec_boolean ("active",
	                                                       "Active",
									   "Whether the watcher is active",
	                                                       TRUE,
	                                                       FALSE,
	                                                       FALSE,
	                                                       G_PARAM_READWRITE |
	                                                       G_PARAM_STATIC_STRINGS));

	g_object_class_install_property (object_class,
	                                 PROP_STATUS_MESSAGE,
	                                 g_param_spec_string ("status-message",
	                                                      "Status Message",
									      "Status message",
	                                                      NULL,
	                                                      NULL,
	                                                      G_PARAM_READABLE |
	                                                      G_PARAM_STATIC_STRINGS));
}

static void
gs_watcher_init (GSWatcher *watcher)
{
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);
	int fd;

	priv->display = wl_display_connect (NULL);
	if (priv->display == NULL)
	{
		gs_debug ("Could not connect to Wayland display");
		return;
	}

	priv->registry = wl_display_get_registry (priv->display);
	wl_registry_add_listener (priv->registry, &registry_listener, watcher);
	wl_display_roundtrip (priv->display);

	fd = wl_display_get_fd (priv->display);
	priv->wayland_source = g_unix_fd_add (fd, G_IO_IN, wayland_dispatch, watcher);

	priv->enabled = TRUE;
}

static void
gs_watcher_finalize (GObject *object)
{
	GSWatcher *watcher = GS_WATCHER (object);
	GSWatcherPrivate *priv = gs_watcher_get_instance_private (watcher);

	if (priv->wayland_source != 0)
	{
		g_source_remove (priv->wayland_source);
		priv->wayland_source = 0;
	}

	if (priv->notification != NULL)
	{
		ext_idle_notification_v1_destroy (priv->notification);
	}
	if (priv->notifier != NULL)
	{
		ext_idle_notifier_v1_destroy (priv->notifier);
	}
	if (priv->registry != NULL)
	{
		wl_registry_destroy (priv->registry);
	}
	if (priv->display != NULL)
	{
		wl_display_disconnect (priv->display);
	}

	g_free (priv->status_message);

	G_OBJECT_CLASS (gs_watcher_parent_class)->finalize (object);
}

gboolean
gs_watcher_set_enabled (GSWatcher *watcher,
                        gboolean   enabled)
{
	g_return_val_if_fail (GS_IS_WATCHER (watcher), FALSE);

	g_object_set (watcher, "enabled", enabled, NULL);
	return TRUE;
}

gboolean
gs_watcher_get_enabled (GSWatcher *watcher)
{
	GSWatcherPrivate *priv;

	g_return_val_if_fail (GS_IS_WATCHER (watcher), FALSE);

	priv = gs_watcher_get_instance_private (watcher);
	return priv->enabled;
}

gboolean
gs_watcher_set_active (GSWatcher *watcher,
                       gboolean   active)
{
	g_return_val_if_fail (GS_IS_WATCHER (watcher), FALSE);

	g_object_set (watcher, "active", active, NULL);
	return TRUE;
}

gboolean
gs_watcher_get_active (GSWatcher *watcher)
{
	GSWatcherPrivate *priv;

	g_return_val_if_fail (GS_IS_WATCHER (watcher), FALSE);

	priv = gs_watcher_get_instance_private (watcher);
	return priv->active;
}

GSWatcher *
gs_watcher_new (void)
{
	return g_object_new (GS_TYPE_WATCHER, NULL);
}
