/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2012-2021 nexaris  Developers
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
 * Wayland port of the screensaver manager.
 *
 * Differences from the X11 version (gs-manager.c):
 *  - There are no per-monitor GSWindow objects.  Saver visuals are
 *    spawned as standalone GTK4 layer-shell clients (one job), and
 *    locking is delegated to the nexaris-screensaver-lock client which
 *    uses ext-session-lock-v1.
 *  - There is no input grab; dismissal is driven by the idle watcher
 *    (ext-idle-notify-v1) reporting activity, which routes through
 *    gs_manager_request_unlock().
 *  - "Blank only" mode runs the built-in blank saver.
 */

#include "config.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <glib.h>
#include <glib-object.h>
#include <gio/gio.h>

#ifdef HAVE_LIBNOTIFY
#include <libnotify/notify.h>
#endif

#include "gs-manager.h"
#include "gs-job.h"
#include "gs-theme-manager.h"
#include "gs-debug.h"

#define GS_LOCK_CLIENT LIBEXECDIR "/nexaris-screensaver/nexaris-screensaver-lock"
#define GS_BLANK_SAVER   LIBEXECDIR "/nexaris-screensaver/blank"

static void gs_manager_finalize (GObject *object);

struct GSManagerPrivate
{
	GSThemeManager *theme_manager;

	/* Policy */
	glong        lock_timeout;
	glong        cycle_timeout;
	glong        logout_timeout;

	guint        lock_enabled : 1;
	guint        logout_enabled : 1;
	guint        keyboard_enabled : 1;
	guint        user_switch_enabled : 1;
	guint        throttled : 1;

	char        *logout_command;
	char        *keyboard_command;

	char        *status_message;

	/* State */
	guint        active : 1;
	guint        lock_active : 1;
	guint        dialog_up : 1;

	time_t       activate_time;

	guint        lock_timeout_id;
	guint        cycle_timeout_id;

	GSList      *themes;
	GSSaverMode  saver_mode;

	GSJob       *job;

	GSubprocess *lock_process;
};

enum
{
	ACTIVATED,
	DEACTIVATED,
	AUTH_REQUEST_BEGIN,
	AUTH_REQUEST_END,
	LAST_SIGNAL
};

enum
{
	PROP_0,
	PROP_LOCK_ENABLED,
	PROP_LOGOUT_ENABLED,
	PROP_USER_SWITCH_ENABLED,
	PROP_KEYBOARD_ENABLED,
	PROP_LOCK_TIMEOUT,
	PROP_CYCLE_TIMEOUT,
	PROP_LOGOUT_TIMEOUT,
	PROP_LOGOUT_COMMAND,
	PROP_KEYBOARD_COMMAND,
	PROP_STATUS_MESSAGE,
	PROP_ACTIVE,
	PROP_THROTTLED,
};

static guint signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE_WITH_PRIVATE (GSManager, gs_manager, G_TYPE_OBJECT)

static const char *
select_theme (GSManager *manager)
{
	const char *theme = NULL;

	g_return_val_if_fail (manager != NULL, NULL);
	g_return_val_if_fail (GS_IS_MANAGER (manager), NULL);

	if (manager->priv->saver_mode == GS_MODE_BLANK_ONLY)
	{
		return NULL;
	}

	if (manager->priv->themes)
	{
		int number = 0;

		if (manager->priv->saver_mode == GS_MODE_RANDOM)
		{
			g_random_set_seed (time (NULL));
			number = g_random_int_range (0, g_slist_length (manager->priv->themes));
		}
		theme = g_slist_nth_data (manager->priv->themes, number);
	}

	return theme;
}

static void
manager_select_saver_for_job (GSManager *manager)
{
	const char *theme;
	GSThemeInfo *info = NULL;

	if (manager->priv->saver_mode == GS_MODE_BLANK_ONLY)
	{
		gs_job_set_command (manager->priv->job, GS_BLANK_SAVER);
	}
	else
	{
		theme = select_theme (manager);

		if (theme != NULL)
		{
			info = gs_theme_manager_lookup_theme_info (manager->priv->theme_manager, theme);
			if (info != NULL)
			{
				gs_job_set_command (manager->priv->job, gs_theme_info_get_exec (info));
			}
			else
			{
				gs_debug ("Could not find information for theme: %s", theme);
				gs_job_set_command (manager->priv->job, NULL);
			}
		}
		else
		{
			gs_job_set_command (manager->priv->job, NULL);
		}
	}

	if (info != NULL)
	{
		gs_theme_info_unref (info);
	}
}

static void
manager_maybe_start_job (GSManager *manager)
{
	if (manager->priv->job == NULL)
	{
		return;
	}

	if (manager->priv->dialog_up || manager->priv->lock_active)
	{
		return;
	}

	if (manager->priv->throttled)
	{
		return;
	}

	if (!gs_job_is_running (manager->priv->job))
	{
		gs_debug ("Starting saver job");
		gs_job_start (manager->priv->job);
	}
}

static void
manager_maybe_stop_job (GSManager *manager)
{
	if (manager->priv->job != NULL && gs_job_is_running (manager->priv->job))
	{
		gs_job_stop (manager->priv->job);
	}
}

/*
 * Lock client (nexaris-screensaver-lock) management.
 */

static void lock_client_finished (GObject *object,
                                  GAsyncResult *result,
                                  gpointer      data);

static void
manager_start_lock_client (GSManager *manager)
{
	GError *error = NULL;

	if (manager->priv->lock_process != NULL)
	{
		return;
	}

	g_signal_emit (manager, signals [AUTH_REQUEST_BEGIN], 0);
	manager->priv->dialog_up = TRUE;

	/* The lock surfaces cover the whole screen; the saver visuals
	   are no longer visible so stop them to save resources. */
	manager_maybe_stop_job (manager);

	manager->priv->lock_process =
		g_subprocess_new (G_SUBPROCESS_FLAGS_SEARCH_PATH_FROM_ENVP | G_SUBPROCESS_FLAGS_STDERR_SILENCE,
		                  &error,
		                  GS_LOCK_CLIENT,
		                  NULL);

	if (manager->priv->lock_process == NULL)
	{
		gs_debug ("Could not start lock client: %s",
		          error != NULL ? error->message : "unknown error");
		g_clear_error (&error);
		manager->priv->dialog_up = FALSE;
		g_signal_emit (manager, signals [AUTH_REQUEST_END], 0);
		return;
	}

	g_subprocess_wait_async (manager->priv->lock_process, NULL,
	                         lock_client_finished, manager);
}

static void
manager_stop_lock_client (GSManager *manager)
{
	if (manager->priv->lock_process != NULL)
	{
		g_subprocess_force_exit (manager->priv->lock_process);
		g_object_unref (manager->priv->lock_process);
		manager->priv->lock_process = NULL;
	}

	manager->priv->dialog_up = FALSE;
	g_signal_emit (manager, signals [AUTH_REQUEST_END], 0);
}

static void
lock_client_finished (GObject *object,
                      GAsyncResult *result,
                      gpointer      data)
{
	GSManager *manager = data;
	GSubprocess *process = G_SUBPROCESS (object);
	gint       status = 1;

	g_subprocess_wait_finish (process, result, NULL);
	if (g_subprocess_get_if_exited (process))
	{
		status = g_subprocess_get_exit_status (process);
	}

	g_object_unref (manager->priv->lock_process);
	manager->priv->lock_process = NULL;
	manager->priv->dialog_up = FALSE;
	g_signal_emit (manager, signals [AUTH_REQUEST_END], 0);

	gs_debug ("Lock client exited with status %d", status);

	if (status == 0)
	{
		/* Successful authentication: deactivate the screensaver. */
		gs_manager_set_active (manager, FALSE);
	}
	else if (manager->priv->active && manager->priv->lock_active)
	{
		/* The lock client failed (e.g. compositor does not support
		   ext-session-lock-v1).  Keep the screensaver visuals
		   running; locking is unavailable. */
		gs_debug ("Lock client failed, continuing without lock");
		manager->priv->lock_active = FALSE;
		manager_maybe_start_job (manager);
	}
}

static gboolean
activate_lock_timeout (GSManager *manager)
{
	if (manager->priv->lock_enabled)
	{
		gs_manager_set_lock_active (manager, TRUE);
	}

	manager->priv->lock_timeout_id = 0;

	return FALSE;
}

static void
remove_lock_timer (GSManager *manager)
{
	if (manager->priv->lock_timeout_id != 0)
	{
		g_source_remove (manager->priv->lock_timeout_id);
		manager->priv->lock_timeout_id = 0;
	}
}

static void
add_lock_timer (GSManager *manager,
                glong      timeout)
{
	manager->priv->lock_timeout_id = g_timeout_add (timeout,
	                                 (GSourceFunc) activate_lock_timeout,
	                                 manager);
}

void
gs_manager_set_lock_timeout (GSManager *manager,
                             glong      lock_timeout)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	if (manager->priv->lock_timeout != lock_timeout)
	{
		manager->priv->lock_timeout = lock_timeout;

		if (manager->priv->active
		    && !manager->priv->lock_active
		    && (lock_timeout >= 0))
		{
			glong elapsed = (time (NULL) - manager->priv->activate_time) * 1000;

			remove_lock_timer (manager);

			if (elapsed >= lock_timeout)
			{
				activate_lock_timeout (manager);
			}
			else
			{
				add_lock_timer (manager, lock_timeout - elapsed);
			}
		}
	}
}

static gboolean
cycle_timeout (GSManager *manager)
{
	g_return_val_if_fail (manager != NULL, FALSE);
	g_return_val_if_fail (GS_IS_MANAGER (manager), FALSE);

	if (!manager->priv->dialog_up)
	{
		gs_manager_cycle (manager);
	}

	return TRUE;
}

static void
remove_cycle_timer (GSManager *manager)
{
	if (manager->priv->cycle_timeout_id != 0)
	{
		g_source_remove (manager->priv->cycle_timeout_id);
		manager->priv->cycle_timeout_id = 0;
	}
}

static void
add_cycle_timer (GSManager *manager,
                 glong      timeout)
{
	manager->priv->cycle_timeout_id = g_timeout_add (timeout,
	                                  (GSourceFunc) cycle_timeout,
	                                  manager);
}

void
gs_manager_set_cycle_timeout (GSManager *manager,
                              glong      cycle_timeout)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	if (manager->priv->cycle_timeout != cycle_timeout)
	{
		manager->priv->cycle_timeout = cycle_timeout;

		if (manager->priv->active && (cycle_timeout >= 0))
		{
			glong timeout;
			glong elapsed = (time (NULL) - manager->priv->activate_time) * 1000;

			remove_cycle_timer (manager);

			if (elapsed >= cycle_timeout)
			{
				timeout = 0;
			}
			else
			{
				timeout = cycle_timeout - elapsed;
			}

			add_cycle_timer (manager, timeout);
		}
	}
}

static void
remove_timers (GSManager *manager)
{
	remove_lock_timer (manager);
	remove_cycle_timer (manager);
}

static void
free_themes (GSManager *manager)
{
	g_slist_free (manager->priv->themes);
	manager->priv->themes = NULL;
}

void
gs_manager_set_mode (GSManager  *manager,
                     GSSaverMode mode)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	manager->priv->saver_mode = mode;
}

void
gs_manager_set_themes (GSManager *manager,
                       GSList     *themes)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	free_themes (manager);
	manager->priv->themes = themes;
}

void
gs_manager_set_throttled (GSManager *manager,
                          gboolean    throttled)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	manager->priv->throttled = (throttled != FALSE);

	if (throttled)
	{
		manager_maybe_stop_job (manager);
	}
	else
	{
		manager_maybe_start_job (manager);
	}
}

void
gs_manager_get_lock_active (GSManager *manager,
                            gboolean  *lock_active)
{
	if (lock_active != NULL)
	{
		*lock_active = FALSE;
	}

	g_return_if_fail (GS_IS_MANAGER (manager));

	if (lock_active != NULL)
	{
		*lock_active = manager->priv->lock_active;
	}
}

void
gs_manager_set_lock_active (GSManager *manager,
                            gboolean   lock_active)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	gs_debug ("Setting lock active: %d", lock_active);

	if (manager->priv->lock_active != lock_active)
	{
		manager->priv->lock_active = (lock_active != FALSE);

		if (manager->priv->active)
		{
			if (lock_active)
			{
				manager_start_lock_client (manager);
			}
			else
			{
				manager_stop_lock_client (manager);
				manager_maybe_start_job (manager);
			}
		}
	}
}

void
gs_manager_get_lock_enabled (GSManager *manager,
                             gboolean  *lock_enabled)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	if (lock_enabled != NULL)
	{
		*lock_enabled = manager->priv->lock_enabled;
	}
}

void
gs_manager_set_lock_enabled (GSManager *manager,
                             gboolean   lock_enabled)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	manager->priv->lock_enabled = (lock_enabled != FALSE);
}

void
gs_manager_set_logout_enabled (GSManager *manager,
                               gboolean   logout_enabled)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	manager->priv->logout_enabled = (logout_enabled != FALSE);
}

void
gs_manager_set_keyboard_enabled (GSManager *manager,
                                 gboolean   enabled)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	manager->priv->keyboard_enabled = (enabled != FALSE);
}

void
gs_manager_set_user_switch_enabled (GSManager *manager,
                                     gboolean   user_switch_enabled)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	manager->priv->user_switch_enabled = (user_switch_enabled != FALSE);
}

void
gs_manager_set_logout_timeout (GSManager *manager,
                               glong      logout_timeout)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	manager->priv->logout_timeout = logout_timeout;
}

void
gs_manager_set_logout_command (GSManager  *manager,
                               const char *command)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	g_free (manager->priv->logout_command);
	manager->priv->logout_command = g_strdup (command);
}

void
gs_manager_set_keyboard_command (GSManager  *manager,
                                 const char *command)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	g_free (manager->priv->keyboard_command);
	manager->priv->keyboard_command = g_strdup (command);
}

void
gs_manager_set_status_message (GSManager  *manager,
                               const char *message)
{
	g_return_if_fail (GS_IS_MANAGER (manager));

	g_free (manager->priv->status_message);
	manager->priv->status_message = g_strdup (message);
}

gboolean
gs_manager_cycle (GSManager *manager)
{
	g_return_val_if_fail (manager != NULL, FALSE);
	g_return_val_if_fail (GS_IS_MANAGER (manager), FALSE);

	gs_debug ("cycling jobs");

	if (!manager->priv->active)
	{
		return FALSE;
	}

	if (manager->priv->dialog_up)
	{
		return FALSE;
	}

	if (manager->priv->throttled)
	{
		return FALSE;
	}

	if (manager->priv->job != NULL && gs_job_is_running (manager->priv->job))
	{
		gs_job_stop (manager->priv->job);
		manager_select_saver_for_job (manager);
		manager_maybe_start_job (manager);
	}

	return TRUE;
}

void
gs_manager_show_message (GSManager  *manager,
                         const char *summary,
                         const char *body,
                         const char *icon)
{
#ifdef HAVE_LIBNOTIFY
	NotifyNotification *note;

	g_return_if_fail (GS_IS_MANAGER (manager));

	if (summary == NULL)
	{
		return;
	}

	if (!notify_is_initted ())
	{
		notify_init ("nexaris-screensaver");
	}

	note = notify_notification_new (summary, body, icon);
	notify_notification_set_timeout (note, NOTIFY_EXPIRES_NEVER);
	notify_notification_show (note, NULL);
	g_object_unref (note);
#endif
}

static void
gs_manager_class_init (GSManagerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = gs_manager_finalize;

	signals[ACTIVATED] =
		g_signal_new ("activated",
		              G_TYPE_FROM_CLASS (klass),
		              G_SIGNAL_RUN_LAST,
		              G_STRUCT_OFFSET (GSManagerClass, activated),
		              NULL, NULL,
		              g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);

	signals[DEACTIVATED] =
		g_signal_new ("deactivated",
		              G_TYPE_FROM_CLASS (klass),
		              G_SIGNAL_RUN_LAST,
		              G_STRUCT_OFFSET (GSManagerClass, deactivated),
		              NULL, NULL,
		              g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);

	signals[AUTH_REQUEST_BEGIN] =
		g_signal_new ("auth-request-begin",
		              G_TYPE_FROM_CLASS (klass),
		              G_SIGNAL_RUN_LAST,
		              G_STRUCT_OFFSET (GSManagerClass, auth_request_begin),
		              NULL, NULL,
		              g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);

	signals[AUTH_REQUEST_END] =
		g_signal_new ("auth-request-end",
		              G_TYPE_FROM_CLASS (klass),
		              G_SIGNAL_RUN_LAST,
		              G_STRUCT_OFFSET (GSManagerClass, auth_request_end),
		              NULL, NULL,
		              g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);
}

static void
gs_manager_init (GSManager *manager)
{
	manager->priv = gs_manager_get_instance_private (manager);

	manager->priv->theme_manager = gs_theme_manager_new ();

	manager->priv->job = gs_job_new ();
}

static void
gs_manager_finalize (GObject *object)
{
	GSManager *manager = GS_MANAGER (object);

	g_return_if_fail (manager->priv != NULL);

	remove_timers (manager);

	manager_stop_lock_client (manager);

	if (manager->priv->job != NULL)
	{
		gs_job_stop (manager->priv->job);
		g_object_unref (manager->priv->job);
	}

	g_free (manager->priv->logout_command);
	g_free (manager->priv->keyboard_command);
	g_free (manager->priv->status_message);

	free_themes (manager);

	g_object_unref (manager->priv->theme_manager);

	G_OBJECT_CLASS (gs_manager_parent_class)->finalize (object);
}

GSManager *
gs_manager_new (void)
{
	return g_object_new (GS_TYPE_MANAGER, NULL);
}

static gboolean
gs_manager_activate (GSManager *manager)
{
	g_return_val_if_fail (manager != NULL, FALSE);
	g_return_val_if_fail (GS_IS_MANAGER (manager), FALSE);

	if (manager->priv->active)
	{
		gs_debug ("Trying to activate manager when already active");
		return FALSE;
	}

	manager->priv->active = TRUE;
	manager->priv->activate_time = time (NULL);

	manager_select_saver_for_job (manager);
	manager_maybe_start_job (manager);

	if (manager->priv->lock_active)
	{
		manager_start_lock_client (manager);
	}
	else if (manager->priv->lock_timeout >= 0)
	{
		add_lock_timer (manager, manager->priv->lock_timeout);
	}

	if (manager->priv->cycle_timeout >= 10000)
	{
		add_cycle_timer (manager, manager->priv->cycle_timeout);
	}

	g_signal_emit (manager, signals [ACTIVATED], 0);

	return TRUE;
}

static gboolean
gs_manager_deactivate (GSManager *manager)
{
	g_return_val_if_fail (manager != NULL, FALSE);
	g_return_val_if_fail (GS_IS_MANAGER (manager), FALSE);

	if (!manager->priv->active)
	{
		gs_debug ("Trying to deactivate a screensaver that is not active");
		return FALSE;
	}

	remove_timers (manager);

	manager_stop_lock_client (manager);
	manager_maybe_stop_job (manager);

	/* reset state */
	manager->priv->active = FALSE;
	manager->priv->activate_time = 0;
	manager->priv->lock_active = FALSE;
	manager->priv->dialog_up = FALSE;

	g_signal_emit (manager, signals [DEACTIVATED], 0);

	return TRUE;
}

gboolean
gs_manager_set_active (GSManager *manager,
                       gboolean   active)
{
	if (active)
	{
		return gs_manager_activate (manager);
	}
	else
	{
		return gs_manager_deactivate (manager);
	}
}

gboolean
gs_manager_get_active (GSManager *manager)
{
	g_return_val_if_fail (manager != NULL, FALSE);
	g_return_val_if_fail (GS_IS_MANAGER (manager), FALSE);

	return manager->priv->active;
}

gboolean
gs_manager_request_unlock (GSManager *manager)
{
	g_return_val_if_fail (manager != NULL, FALSE);
	g_return_val_if_fail (GS_IS_MANAGER (manager), FALSE);

	if (!manager->priv->active)
	{
		gs_debug ("Request unlock but manager is not active");
		return FALSE;
	}

	if (manager->priv->dialog_up)
	{
		gs_debug ("Request unlock but auth dialog is already up");
		return TRUE;
	}

	if (manager->priv->lock_enabled)
	{
		/* User activity while the screensaver is active: require
		   authentication by starting the lock client. */
		gs_debug ("Request unlock, starting lock client for authentication");
		gs_manager_set_lock_active (manager, TRUE);
		return TRUE;
	}

	/* No authentication required: deactivate directly. */
	gs_manager_set_active (manager, FALSE);
	return TRUE;
}

void
gs_manager_cancel_unlock_request (GSManager *manager)
{
	/* Nothing to cancel: the lock client owns its own UI. */
}
