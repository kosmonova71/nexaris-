/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright © 2001 Ximian, Inc.
 * Copyright (C) 2007 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"

#include <sys/types.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

#include <locale.h>

#include <glib.h>
#include <glib/gi18n.h>
#include <gio/gio.h>
#include <gdk/gdk.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#endif /* GDK_WINDOWING_X11 */

/* Wayland-only build (configure --enable-x11 is off by default):
 * compile out the X11 code paths.  They are all guarded by
 * GDK_WINDOWING_X11 and already unreachable on Wayland displays. */
#ifndef ENABLE_X11
#undef GDK_WINDOWING_X11
#endif

#ifdef HAVE_X11_EXTENSIONS_XKB_H
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#endif

/* XKB autorepeat/numlock handling needs both the XKB headers and a
 * GTK X11 backend; on Wayland-only builds the compositor owns these
 * settings instead. */
#if defined (GDK_WINDOWING_X11) && defined (HAVE_X11_EXTENSIONS_XKB_H)
#define MSD_KEYBOARD_X11_XKB 1
#endif

#include "nexaris-settings-profile.h"
#include "msd-keyboard-manager.h"
#include "../common/msd-wayfire-ipc.h"

#ifdef ENABLE_KEYBOARD_XKB
#include "msd-keyboard-xkb.h"
#endif

#define MSD_KEYBOARD_SCHEMA "org.nexaris.peripherals-keyboard"
#define MSD_LEGACY_KEYBOARD_XKB_SCHEMA "org.nexaris.peripherals-keyboard-xkb.kbd"

#define KEY_REPEAT         "repeat"
#define KEY_CLICK          "click"
#define KEY_RATE           "rate"
#define KEY_DELAY          "delay"
#define KEY_CLICK_VOLUME   "click-volume"

#define KEY_BELL_PITCH     "bell-pitch"
#define KEY_BELL_DURATION  "bell-duration"
#define KEY_BELL_MODE      "bell-mode"

#define KEY_NUMLOCK_STATE    "numlock-state"
#define KEY_NUMLOCK_REMEMBER "remember-numlock-state"

struct MsdKeyboardManagerPrivate {
	gboolean    have_xkb;
	gint        xkb_event_base;
	GSettings  *settings;
#ifdef GDK_WINDOWING_X11
	Display    *xdisplay;
	GThread    *event_thread;
	volatile gint events_running;
#endif
};

static void     msd_keyboard_manager_finalize    (GObject *object);

G_DEFINE_TYPE_WITH_PRIVATE (MsdKeyboardManager, msd_keyboard_manager, G_TYPE_OBJECT)

static gpointer manager_object = NULL;

/* TRUE when the session display is X11.  Everything else (Wayland)
 * takes the compositor-IPC path. */
static gboolean
display_is_x11 (void)
{
#ifdef GDK_WINDOWING_X11
        GdkDisplay *display = gdk_display_get_default ();

        return display != NULL && GDK_IS_X11_DISPLAY (display);
#else
        return FALSE;
#endif /* GDK_WINDOWING_X11 */
}

#ifdef MSD_KEYBOARD_X11_XKB
static gboolean xkb_set_keyboard_autorepeat_rate(int delay, int rate)
{
	int interval = (rate <= 0) ? 1000000 : 1000/rate;

	if (delay <= 0)
	{
		delay = 1;
	}

	return XkbSetAutoRepeatRate(GDK_DISPLAY_XDISPLAY(gdk_display_get_default()), XkbUseCoreKbd, delay, interval);
}
#endif

#ifdef MSD_KEYBOARD_X11_XKB

typedef enum {
        NUMLOCK_STATE_OFF = 0,
        NUMLOCK_STATE_ON = 1,
        NUMLOCK_STATE_UNKNOWN = 2
} NumLockState;

static void
numlock_xkb_init (MsdKeyboardManager *manager)
{
#ifdef GDK_WINDOWING_X11
        Display *dpy = manager->priv->xdisplay != NULL
                ? manager->priv->xdisplay
                : GDK_DISPLAY_XDISPLAY (gdk_display_get_default ());
#else
        Display *dpy = NULL;
#endif
        gboolean have_xkb;
        int opcode, error_base, major, minor;

        have_xkb = XkbQueryExtension (dpy,
                                      &opcode,
                                      &manager->priv->xkb_event_base,
                                      &error_base,
                                      &major,
                                      &minor)
                && XkbUseExtension (dpy, &major, &minor);

        if (have_xkb) {
                XkbSelectEventDetails (dpy,
                                       XkbUseCoreKbd,
                                       XkbStateNotifyMask,
                                       XkbModifierLockMask,
                                       XkbModifierLockMask);
        } else {
                g_warning ("XKB extension not available");
        }

        manager->priv->have_xkb = have_xkb;
}

static unsigned
numlock_NumLock_modifier_mask (void)
{
        Display *dpy = GDK_DISPLAY_XDISPLAY (gdk_display_get_default ());
        return XkbKeysymToModifiers (dpy, XK_Num_Lock);
}

static void
numlock_set_xkb_state (NumLockState new_state)
{
        unsigned int num_mask;
        Display *dpy = GDK_DISPLAY_XDISPLAY (gdk_display_get_default ());
        if (new_state != NUMLOCK_STATE_ON && new_state != NUMLOCK_STATE_OFF)
                return;
        num_mask = numlock_NumLock_modifier_mask ();
        XkbLockModifiers (dpy, XkbUseCoreKbd, num_mask, new_state ? num_mask : 0);
}

static NumLockState
numlock_get_settings_state (GSettings *settings)
{
        int          curr_state;
        curr_state = g_settings_get_enum (settings, KEY_NUMLOCK_STATE);
        return curr_state;
}

static void numlock_set_settings_state(GSettings *settings, NumLockState new_state)
{
        if (new_state != NUMLOCK_STATE_ON && new_state != NUMLOCK_STATE_OFF) {
                return;
        }
        g_settings_set_enum (settings, KEY_NUMLOCK_STATE, new_state);
}

static void
numlock_handle_xkb_event (MsdKeyboardManager *manager, XEvent *xev)
{
        if (xev->type == manager->priv->xkb_event_base) {
                XkbEvent *xkbev = (XkbEvent *)xev;
                if (xkbev->any.xkb_type == XkbStateNotify)
                if (xkbev->state.changed & XkbModifierLockMask) {
                        unsigned num_mask = numlock_NumLock_modifier_mask ();
                        unsigned locked_mods = xkbev->state.locked_mods;
                        int numlock_state = !! (num_mask & locked_mods);
                        numlock_set_settings_state (manager->priv->settings,
                                                    numlock_state);
                }
        }
}

typedef struct {
        XEvent event;
        MsdKeyboardManager *manager;
} PendingXkbEvent;

static gboolean
numlock_deliver_cb (gpointer data)
{
        PendingXkbEvent *pending = data;

        numlock_handle_xkb_event (pending->manager, &pending->event);

        g_object_unref (pending->manager);
        g_free (pending);
        return G_SOURCE_REMOVE;
}

static gpointer
numlock_events_thread (gpointer user_data)
{
        MsdKeyboardManager *manager = user_data;
        MsdKeyboardManagerPrivate *p = manager->priv;
        Display *dpy = p->xdisplay;
        int fd = ConnectionNumber (dpy);
        struct timeval tv;
        fd_set fds;

        while (g_atomic_int_get (&p->events_running)) {
                FD_ZERO (&fds);
                FD_SET (fd, &fds);
                tv.tv_sec = 0;
                tv.tv_usec = 100 * 1000;
                if (select (fd + 1, &fds, NULL, NULL, &tv) <= 0)
                        continue;
                while (XPending (dpy) > 0) {
                        XEvent xev;
                        PendingXkbEvent *pending;

                        XNextEvent (dpy, &xev);
                        if (xev.type != p->xkb_event_base)
                                continue;
                        pending = g_new0 (PendingXkbEvent, 1);
                        pending->event = xev;
                        pending->manager = g_object_ref (manager);
                        g_main_context_invoke (NULL, numlock_deliver_cb,
                                               pending);
                }
        }

        return NULL;
}

static void
numlock_install_xkb_callback (MsdKeyboardManager *manager)
{
        if (!manager->priv->have_xkb)
                return;

#ifdef GDK_WINDOWING_X11
        /* GTK4 has no Gdk event filters; a helper thread on a private
         * X connection delivers XKB events to the main context. */
        if (manager->priv->xdisplay == NULL) {
                GdkDisplay *gdpy = gdk_display_get_default ();

                if (!GDK_IS_X11_DISPLAY (gdpy))
                        return;
                manager->priv->xdisplay =
                        XOpenDisplay (DisplayString (GDK_DISPLAY_XDISPLAY (gdpy)));
                if (manager->priv->xdisplay == NULL)
                        return;
                /* Re-run the XKB query/selection on the new connection */
                numlock_xkb_init (manager);
                if (!manager->priv->have_xkb) {
                        XCloseDisplay (manager->priv->xdisplay);
                        manager->priv->xdisplay = NULL;
                        return;
                }
        }

        manager->priv->events_running = TRUE;
        manager->priv->event_thread =
                g_thread_new ("msd-keyboard-xkb-events",
                              numlock_events_thread, manager);
#endif /* GDK_WINDOWING_X11 */
}

#endif /* MSD_KEYBOARD_X11_XKB */

static void
migrate_legacy_keyboard_layout_settings (GSettings *settings)
{
        GSettingsSchemaSource *source = g_settings_schema_source_get_default ();
        GSettingsSchema       *schema;
        GSettings             *legacy;
        gchar                **current;
        gchar                **previous;
        gchar                 *current_model;
        gchar                 *previous_model;

        if (source == NULL)
                return;

        schema = g_settings_schema_source_lookup (
                source, MSD_LEGACY_KEYBOARD_XKB_SCHEMA, TRUE);
        if (schema == NULL)
                return;

        legacy = g_settings_new_full (schema, NULL, NULL);
        current = g_settings_get_strv (settings, "layouts");
        previous = g_settings_get_strv (legacy, "layouts");
        if (current[0] == NULL && previous[0] != NULL)
                g_settings_set_strv (settings, "layouts",
                                     (const gchar * const *) previous);
        g_strfreev (current);
        g_strfreev (previous);

        current = g_settings_get_strv (settings, "options");
        previous = g_settings_get_strv (legacy, "options");
        if (current[0] == NULL && previous[0] != NULL)
                g_settings_set_strv (settings, "options",
                                     (const gchar * const *) previous);
        g_strfreev (current);
        g_strfreev (previous);

        current_model = g_settings_get_string (settings, "model");
        previous_model = g_settings_get_string (legacy, "model");
        if (current_model[0] == '\0' && previous_model[0] != '\0')
                g_settings_set_string (settings, "model", previous_model);
        g_free (current_model);
        g_free (previous_model);

        g_object_unref (legacy);
        g_settings_schema_unref (schema);
}

/* Wayland: key repeat, LED default state and the XKB layout are owned
 * by the compositor.  Push the Nexaris GSettings values to Wayfire over
 * its JSON IPC.  Bell/click-volume settings have no Wayfire
 * equivalent and are ignored. */
static void
apply_wayfire_keyboard_settings (GSettings *settings,
                                  gchar     *key)
{
        GString   *opts = g_string_new ("{");
        gboolean   first = TRUE;
        gboolean   repeat;
        gboolean   rnumlock;
        int        rate, delay, numlock_state;

        /* input/kb_repeat_rate is in chars/sec, 0 disables repeat;
         * input/kb_repeat_delay is in ms.  Nexaris rate is also
         * chars/sec and delay is ms. */
        repeat = g_settings_get_boolean (settings, KEY_REPEAT);
        rate   = g_settings_get_int    (settings, KEY_RATE);
        delay  = g_settings_get_int    (settings, KEY_DELAY);

        g_string_append_printf (opts, "\"input/kb_repeat_rate\":\"%d\",",
                                repeat ? rate : 0);
        g_string_append_printf (opts, "\"input/kb_repeat_delay\":\"%d\",",
                                delay);
        first = FALSE;

        rnumlock = g_settings_get_boolean (settings, KEY_NUMLOCK_REMEMBER);
        numlock_state = g_settings_get_enum (settings, KEY_NUMLOCK_STATE);

        if (rnumlock && numlock_state != 2 /* NUMLOCK_STATE_UNKNOWN */)
        {
                g_string_append_printf (opts,
                                        "\"input/kb_numlock_default_state\":\"%s\",",
                                        numlock_state == 1 ? "true" : "false");
        }
        else if (!first && opts->str[opts->len - 1] == ',')
        {
                /* keep the JSON tidy; trailing commas are tolerated
                 * by wayfire but avoid emitting one */
        }

        /* Layout entries use the legacy layout<TAB>variant representation. */
        {
                gchar **layouts = g_settings_get_strv (settings, "layouts");
                gchar **options = g_settings_get_strv (settings, "options");
                gchar  *model = g_settings_get_string (settings, "model");
                gchar  *joined;
                gchar  *esc;

                if (layouts != NULL && layouts[0] != NULL)
                {
                        GString *layout_names = g_string_new (NULL);
                        GString *layout_variants = g_string_new (NULL);
                        gchar *variant_joined;
                        guint i;

                        for (i = 0; layouts[i] != NULL; i++)
                        {
                                gchar **parts = g_strsplit (layouts[i], "\t", 2);

                                if (parts[0] == NULL || parts[0][0] == '\0')
                                {
                                        g_warning ("Ignoring empty keyboard layout entry");
                                        g_strfreev (parts);
                                        continue;
                                }

                                if (layout_names->len > 0)
                                {
                                        g_string_append_c (layout_names, ',');
                                        g_string_append_c (layout_variants, ',');
                                }
                                g_string_append (layout_names, parts[0]);
                                if (parts[1] != NULL)
                                        g_string_append (layout_variants, parts[1]);
                                g_strfreev (parts);
                        }

                        joined = g_string_free (layout_names, FALSE);
                        if (joined[0] != '\0')
                        {
                                esc = msd_wayfire_json_escape (joined);
                                g_string_append_printf (opts, "\"input/xkb_layout\":%s,",
                                                        esc);
                                g_free (esc);

                                variant_joined = g_string_free (layout_variants, FALSE);
                                esc = msd_wayfire_json_escape (variant_joined);
                                g_string_append_printf (opts, "\"input/xkb_variant\":%s,",
                                                        esc);
                                g_free (esc);
                                g_free (variant_joined);
                        }
                        else
                        {
                                g_string_free (layout_variants, TRUE);
                        }
                        g_free (joined);
                }

                if (options != NULL && options[0] != NULL)
                {
                        joined = g_strjoinv (",", options);
                        esc = msd_wayfire_json_escape (joined);
                        g_string_append_printf (opts, "\"input/xkb_options\":%s,",
                                                esc);
                        g_free (esc);
                        g_free (joined);
                }

                if (model != NULL && model[0] != '\0')
                {
                        esc = msd_wayfire_json_escape (model);
                        g_string_append_printf (opts, "\"input/xkb_model\":%s,",
                                                esc);
                        g_free (esc);
                }

                g_free (model);
                g_strfreev (options);
                g_strfreev (layouts);
        }

        /* Strip the trailing comma, close the object. */
        if (opts->str[opts->len - 1] == ',')
                g_string_truncate (opts, opts->len - 1);
        g_string_append_c (opts, '}');

        if (!msd_wayfire_set_config_options (opts->str))
                g_debug ("keyboard: failed to push settings to wayfire IPC");

        g_string_free (opts, TRUE);
}

static void
apply_settings (GSettings          *settings,
                gchar              *key,
                MsdKeyboardManager *manager)
{
#ifdef GDK_WINDOWING_X11
        XKeyboardControl kbdcontrol;
        GdkDisplay      *display;
#endif /* GDK_WINDOWING_X11 */
        gboolean         repeat;
        gboolean         click;
        int              click_volume;
        int              bell_volume;
        int              bell_pitch;
        int              bell_duration;
        char            *volume_string;
#ifdef MSD_KEYBOARD_X11_XKB
        gboolean         rnumlock;
#endif /* MSD_KEYBOARD_X11_XKB */

        repeat        = g_settings_get_boolean  (settings, KEY_REPEAT);
        click         = g_settings_get_boolean  (settings, KEY_CLICK);
        click_volume  = g_settings_get_int   (settings, KEY_CLICK_VOLUME);
        bell_pitch    = g_settings_get_int   (settings, KEY_BELL_PITCH);
        bell_duration = g_settings_get_int   (settings, KEY_BELL_DURATION);

        volume_string = g_settings_get_string (settings, KEY_BELL_MODE);
        bell_volume   = (volume_string && !strcmp (volume_string, "on")) ? 50 : 0;
        g_free (volume_string);

        if (!display_is_x11 ()) {
                apply_wayfire_keyboard_settings (settings, key);
                return;
        }

#ifdef GDK_WINDOWING_X11
        display = gdk_display_get_default ();
        gdk_x11_display_error_trap_push (display);
        if (repeat) {
                gboolean rate_set = FALSE;

                XAutoRepeatOn (GDK_DISPLAY_XDISPLAY (display));
                /* Use XKB in preference */
#ifdef MSD_KEYBOARD_X11_XKB
                rate_set = xkb_set_keyboard_autorepeat_rate (g_settings_get_int (settings, KEY_DELAY),
                                                             g_settings_get_int (settings, KEY_RATE));
#endif /* MSD_KEYBOARD_X11_XKB */
                if (!rate_set)
                        g_warning ("Neither XKeyboard not Xfree86's keyboard extensions are available,\n"
                                   "no way to support keyboard autorepeat rate settings");
        } else {
                XAutoRepeatOff (GDK_DISPLAY_XDISPLAY (display));
        }

        /* as percentage from 0..100 inclusive */
        if (click_volume < 0) {
                click_volume = 0;
        } else if (click_volume > 100) {
                click_volume = 100;
        }
        kbdcontrol.key_click_percent = click ? click_volume : 0;
        kbdcontrol.bell_percent = bell_volume;
        kbdcontrol.bell_pitch = bell_pitch;
        kbdcontrol.bell_duration = bell_duration;
        XChangeKeyboardControl (GDK_DISPLAY_XDISPLAY(gdk_display_get_default()),
                                KBKeyClickPercent | KBBellPercent | KBBellPitch | KBBellDuration,
                                &kbdcontrol);

#ifdef MSD_KEYBOARD_X11_XKB
        rnumlock = g_settings_get_boolean (settings, KEY_NUMLOCK_REMEMBER);

        if (rnumlock == 0 || key == NULL) {
                if (manager->priv->have_xkb && rnumlock) {
                        numlock_set_xkb_state (numlock_get_settings_state (settings));
                }
        }
#endif /* MSD_KEYBOARD_X11_XKB */

        XSync (GDK_DISPLAY_XDISPLAY (display), FALSE);
        gdk_x11_display_error_trap_pop_ignored (display);
#endif /* GDK_WINDOWING_X11 */
}

void
msd_keyboard_manager_apply_settings (MsdKeyboardManager *manager)
{
        apply_settings (manager->priv->settings, NULL, manager);
}

static gboolean
start_keyboard_idle_cb (MsdKeyboardManager *manager)
{
        nexaris_settings_profile_start (NULL);

        g_debug ("Starting keyboard manager");

        manager->priv->have_xkb = 0;
        manager->priv->settings = g_settings_new (MSD_KEYBOARD_SCHEMA);
        migrate_legacy_keyboard_layout_settings (manager->priv->settings);

        /* Essential - xkb initialization should happen before */
#ifdef ENABLE_KEYBOARD_XKB
        if (display_is_x11 ())
                msd_keyboard_xkb_init (manager);
#endif

#ifdef GDK_WINDOWING_X11
        {
                GdkDisplay *gdpy = gdk_display_get_default ();

                if (GDK_IS_X11_DISPLAY (gdpy))
                        manager->priv->xdisplay =
                                XOpenDisplay (DisplayString (GDK_DISPLAY_XDISPLAY (gdpy)));
        }
#endif /* GDK_WINDOWING_X11 */

#ifdef MSD_KEYBOARD_X11_XKB
        if (display_is_x11 ())
                numlock_xkb_init (manager);
#endif /* MSD_KEYBOARD_X11_XKB */

        /* apply current settings before we install the callback */
        msd_keyboard_manager_apply_settings (manager);

        g_signal_connect (manager->priv->settings, "changed", G_CALLBACK (apply_settings), manager);

#ifdef MSD_KEYBOARD_X11_XKB
        numlock_install_xkb_callback (manager);
#endif /* MSD_KEYBOARD_X11_XKB */

        nexaris_settings_profile_end (NULL);

        return FALSE;
}

gboolean
msd_keyboard_manager_start (MsdKeyboardManager *manager,
                            GError            **error)
{
        nexaris_settings_profile_start (NULL);

        /* Works on both X11 (XKB/XInput) and Wayland (compositor IPC);
         * there is no display requirement at start time. */
        g_idle_add ((GSourceFunc) start_keyboard_idle_cb, manager);

        nexaris_settings_profile_end (NULL);

        return TRUE;
}

void
msd_keyboard_manager_stop (MsdKeyboardManager *manager)
{
        MsdKeyboardManagerPrivate *p = manager->priv;

        g_debug ("Stopping keyboard manager");

        if (p->settings != NULL) {
                g_object_unref (p->settings);
                p->settings = NULL;
        }

#ifdef GDK_WINDOWING_X11
        if (display_is_x11 ()) {
                if (p->event_thread != NULL) {
                        g_atomic_int_set (&p->events_running, FALSE);
                        g_thread_join (p->event_thread);
                        p->event_thread = NULL;
                }
                if (p->xdisplay != NULL) {
                        XCloseDisplay (p->xdisplay);
                        p->xdisplay = NULL;
                }
        }
#endif /* GDK_WINDOWING_X11 */

#ifdef ENABLE_KEYBOARD_XKB
        if (display_is_x11 ())
                msd_keyboard_xkb_shutdown ();
#endif
}

static void
msd_keyboard_manager_class_init (MsdKeyboardManagerClass *klass)
{
        GObjectClass   *object_class = G_OBJECT_CLASS (klass);

        object_class->finalize = msd_keyboard_manager_finalize;
}

static void
msd_keyboard_manager_init (MsdKeyboardManager *manager)
{
        manager->priv = msd_keyboard_manager_get_instance_private (manager);
}

static void
msd_keyboard_manager_finalize (GObject *object)
{
        MsdKeyboardManager *keyboard_manager;

        g_return_if_fail (object != NULL);
        g_return_if_fail (MSD_IS_KEYBOARD_MANAGER (object));

        keyboard_manager = MSD_KEYBOARD_MANAGER (object);

        g_return_if_fail (keyboard_manager->priv != NULL);

        G_OBJECT_CLASS (msd_keyboard_manager_parent_class)->finalize (object);
}

MsdKeyboardManager *
msd_keyboard_manager_new (void)
{
        if (manager_object != NULL) {
                g_object_ref (manager_object);
        } else {
                manager_object = g_object_new (MSD_TYPE_KEYBOARD_MANAGER, NULL);
                g_object_add_weak_pointer (manager_object,
                                           (gpointer *) &manager_object);
        }

        return MSD_KEYBOARD_MANAGER (manager_object);
}
