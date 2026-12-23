/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2007 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2007, 2008 Red Hat, Inc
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
#include <sys/stat.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

#include <locale.h>

#include <glib.h>
#include <glib/gi18n.h>
#include <gdk/gdk.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#endif /* GDK_WINDOWING_X11 */
#include <gtk/gtk.h>
#include <gio/gio.h>

#define Nexaris_DESKTOP_USE_UNSTABLE_API
#include <libnexaris-desktop/nexaris-rr-config.h>
#include <libnexaris-desktop/nexaris-rr.h>
#include <libnexaris-desktop/nexaris-rr-labeler.h>
#include <libnexaris-desktop/nexaris-desktop-utils.h>

#ifdef HAVE_LIBNOTIFY
#include <libnotify/notify.h>
#endif

#include "nexaris-settings-profile.h"
#include "msd-xrandr-manager.h"
#include "msd-status-icon.h"

#define CONF_SCHEMA                                    "org.nexaris.SettingsDaemon.plugins.xrandr"
#define CONF_KEY_SHOW_NOTIFICATION_ICON                "show-notification-icon"
#define CONF_KEY_USE_XORG_MONITOR_SETTINGS             "use-xorg-monitor-settings"
#define CONF_KEY_TURN_ON_EXTERNAL_MONITORS_AT_STARTUP  "turn-on-external-monitors-at-startup"
#define CONF_KEY_TURN_ON_LAPTOP_MONITOR_AT_STARTUP     "turn-on-laptop-monitor-at-startup"
#define CONF_KEY_DEFAULT_CONFIGURATION_FILE            "default-configuration-file"

#define VIDEO_KEYSYM    "XF86Display"
#define ROTATE_KEYSYM   "XF86RotateWindows"

/* Number of seconds that the confirmation dialog will last before it resets the
 * RANDR configuration to its old state.
 */
#define CONFIRMATION_DIALOG_SECONDS 30

/* name of the icon files (msd-xrandr.svg, etc.) */
#define MSD_XRANDR_ICON_NAME "msd-xrandr"

/* executable of the control center's display configuration capplet */
#define MSD_XRANDR_DISPLAY_CAPPLET "nexaris-display-properties"

#define MSD_DBUS_PATH "/org/nexaris/SettingsDaemon"
#define MSD_DBUS_NAME "org.nexaris.SettingsDaemon"
#define MSD_XRANDR_DBUS_NAME MSD_DBUS_NAME ".XRANDR"
#define MSD_XRANDR_DBUS_PATH MSD_DBUS_PATH "/XRANDR"

static const gchar introspection_xml[] =
"<node>"
"  <interface name='org.nexaris.SettingsDaemon.XRANDR'>"
"    <method name='ApplyConfiguration'>"
"    </method>"
"  </interface>"
""
"  <interface name='org.nexaris.SettingsDaemon.XRANDR_2'>"
"    <method name='ApplyConfiguration'>"
"      <arg name='parent_window_id' type='x' direction='in'/>"
"      <arg name='timestamp' type='x' direction='in'/>"
"    </method>"
"  </interface>"
"</node>";

struct MsdXrandrManagerPrivate
{
        GDBusConnection *connection;
        GDBusNodeInfo   *introspection_data;
        GCancellable    *bus_cancellable;
        guint            owner_id;

        /* Key code of the XF86Display key (Fn-F7 on Thinkpads, Fn-F4 on HP machines, etc.) */
        guint switch_video_mode_keycode;

        /* Key code of the XF86RotateWindows key (present on some tablets) */
        guint rotate_windows_keycode;

        NexarisRRScreen *rw_screen;
        gboolean running;

        MsdStatusIcon *status_icon;
        MsdStatusIconMenu *popup_menu;
#ifdef GDK_WINDOWING_X11
        Display *key_xdisplay;
        GThread *key_thread;
        volatile gint key_events_running;
#endif
        NexarisRRConfig *configuration;
        NexarisRRLabeler *labeler;
        GSettings *settings;

        /* fn-F7 status */
        int             current_fn_f7_config;             /* -1 if no configs */
        NexarisRRConfig **fn_f7_configs;  /* NULL terminated, NULL if there are no configs */

        /* Last time at which we got a "screen got reconfigured" event; see on_randr_event() */
        guint32 last_config_timestamp;
};

static const NexarisRRRotation possible_rotations[] = {
        Nexaris_RR_ROTATION_0,
        Nexaris_RR_ROTATION_90,
        Nexaris_RR_ROTATION_180,
        Nexaris_RR_ROTATION_270
        /* We don't allow REFLECT_X or REFLECT_Y for now, as nexaris-display-properties doesn't allow them, either */
};

static void msd_xrandr_manager_finalize (GObject *object);

static void error_message (MsdXrandrManager *mgr, const char *primary_text, GError *error_to_display, const char *secondary_text);
static void rebuild_popup_menu (MsdXrandrManager *manager);
static void ensure_current_configuration_is_saved (void);

static void run_display_capplet (GtkWidget *widget);
static void get_allowed_rotations_for_output (NexarisRRConfig *config,
                                              NexarisRRScreen *rr_screen,
                                              NexarisRROutputInfo *output,
                                              int *out_num_rotations,
                                              NexarisRRRotation *out_rotations);

G_DEFINE_TYPE_WITH_PRIVATE (MsdXrandrManager, msd_xrandr_manager, G_TYPE_OBJECT)

static gpointer manager_object = NULL;

static FILE *log_file;

static void
log_open (void)
{
        char *toggle_filename;
        char *log_filename;
        struct stat st;

        if (log_file)
                return;

        toggle_filename = g_build_filename (g_get_home_dir (), "msd-debug-randr", NULL);
        log_filename = g_build_filename (g_get_home_dir (), "msd-debug-randr.log", NULL);

        if (stat (toggle_filename, &st) != 0)
                goto out;

        log_file = fopen (log_filename, "a");

        if (log_file && ftell (log_file) == 0)
                fprintf (log_file, "To keep this log from being created, please rm ~/msd-debug-randr\n");

out:
        g_free (toggle_filename);
        g_free (log_filename);
}

static void
log_close (void)
{
        if (log_file) {
                fclose (log_file);
                log_file = NULL;
        }
}

static void
log_msg (const char *format, ...)
{
        if (log_file) {
                va_list args;

                va_start (args, format);
                vfprintf (log_file, format, args);
                va_end (args);
        }
}

static void
log_output (NexarisRROutputInfo *output)
{
        gchar *name = nexaris_rr_output_info_get_name (output);
        gchar *display_name = nexaris_rr_output_info_get_display_name (output);

        log_msg ("        %s: ", name ? name : "unknown");

        if (nexaris_rr_output_info_is_connected (output)) {
                if (nexaris_rr_output_info_is_active (output)) {
                        int x, y, width, height;
                        nexaris_rr_output_info_get_geometry (output, &x, &y, &width, &height);
                        log_msg ("%dx%d@%d +%d+%d",
                                 width,
                                 height,
                                 nexaris_rr_output_info_get_refresh_rate (output),
                                 x,
                                 y);
                } else
                        log_msg ("off");
        } else
                log_msg ("disconnected");

        if (display_name)
                log_msg (" (%s)", display_name);

        if (nexaris_rr_output_info_get_primary (output))
                log_msg (" (primary output)");

        log_msg ("\n");
}

static void
log_configuration (NexarisRRConfig *config)
{
        int i;
        NexarisRROutputInfo **outputs = nexaris_rr_config_get_outputs (config);

        log_msg ("        cloned: %s\n", nexaris_rr_config_get_clone (config) ? "yes" : "no");

        for (i = 0; outputs[i] != NULL; i++)
                log_output (outputs[i]);

        if (i == 0)
                log_msg ("        no outputs!\n");
}

static char
timestamp_relationship (guint32 a, guint32 b)
{
        if (a < b)
                return '<';
        else if (a > b)
                return '>';
        else
                return '=';
}

static void
log_screen (NexarisRRScreen *screen)
{
        NexarisRRConfig *config;
        int min_w, min_h, max_w, max_h;
        guint32 change_timestamp, config_timestamp;

        if (!log_file)
                return;

        config = nexaris_rr_config_new_current (screen, NULL);

        nexaris_rr_screen_get_ranges (screen, &min_w, &max_w, &min_h, &max_h);
        nexaris_rr_screen_get_timestamps (screen, &change_timestamp, &config_timestamp);

        log_msg ("        Screen min(%d, %d), max(%d, %d), change=%u %c config=%u\n",
                 min_w, min_h,
                 max_w, max_h,
                 change_timestamp,
                 timestamp_relationship (change_timestamp, config_timestamp),
                 config_timestamp);

        log_configuration (config);
        g_object_unref (config);
}

static void
log_configurations (NexarisRRConfig **configs)
{
        int i;

        if (!configs) {
                log_msg ("    No configurations\n");
                return;
        }

        for (i = 0; configs[i]; i++) {
                log_msg ("    Configuration %d\n", i);
                log_configuration (configs[i]);
        }
}

static void
show_timestamps_dialog (MsdXrandrManager *manager, const char *msg)
{
#if 1
        return;
#else
        struct MsdXrandrManagerPrivate *priv = manager->priv;
        GtkWidget *dialog;
        guint32 change_timestamp, config_timestamp;
        static int serial;

        nexaris_rr_screen_get_timestamps (priv->rw_screen, &change_timestamp, &config_timestamp);

        dialog = gtk_message_dialog_new (NULL,
                                         0,
                                         GTK_MESSAGE_INFO,
                                         GTK_BUTTONS_CLOSE,
                                         "RANDR timestamps (%d):\n%s\nchange: %u\nconfig: %u",
                                         serial++,
                                         msg,
                                         change_timestamp,
                                         config_timestamp);
        g_signal_connect (dialog, "response",
                          G_CALLBACK (gtk_widget_destroy), NULL);
        gtk_widget_set_visible (dialog, TRUE);
#endif
}

/* This function centralizes the use of nexaris_rr_config_apply_from_filename_with_time().
 *
 * Optionally filters out Nexaris_RR_ERROR_NO_MATCHING_CONFIG from
 * nexaris_rr_config_apply_from_filename_with_time(), since that is not usually an error.
 */
static gboolean
apply_configuration_from_filename (MsdXrandrManager *manager,
                                   const char       *filename,
                                   gboolean          no_matching_config_is_an_error,
                                   guint32           timestamp,
                                   GError          **error)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;
        GError *my_error;
        gboolean success;
        char *str;

        str = g_strdup_printf ("Applying %s with timestamp %d", filename, timestamp);
        show_timestamps_dialog (manager, str);
        g_free (str);

        my_error = NULL;
        success = nexaris_rr_config_apply_from_filename_with_time (priv->rw_screen, filename, timestamp, &my_error);
        if (success)
                return TRUE;

        if (g_error_matches (my_error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_NO_MATCHING_CONFIG)) {
                if (no_matching_config_is_an_error)
                        goto fail;

                /* This is not an error; the user probably changed his monitors
                 * and so they don't match any of the stored configurations.
                 */
                g_error_free (my_error);
                return TRUE;
        }

fail:
        g_propagate_error (error, my_error);
        return FALSE;
}

/* This function centralizes the use of nexaris_rr_config_apply_with_time().
 *
 * Applies a configuration and displays an error message if an error happens.
 * We just return whether setting the configuration succeeded.
 */
static gboolean
apply_configuration_and_display_error (MsdXrandrManager *manager, NexarisRRConfig *config, guint32 timestamp)
{
        MsdXrandrManagerPrivate *priv = manager->priv;
        GError *error;
        gboolean success;

        error = NULL;
        success = nexaris_rr_config_apply_with_time (config, priv->rw_screen, timestamp, &error);
        if (!success) {
                log_msg ("Could not switch to the following configuration (timestamp %u): %s\n", timestamp, error->message);
                log_configuration (config);
                error_message (manager, _("Could not switch the monitor configuration"), error, NULL);
                g_error_free (error);
        }

        return success;
}

static void
restore_backup_configuration_without_messages (const char *backup_filename, const char *intended_filename)
{
        backup_filename = nexaris_rr_config_get_backup_filename ();
        rename (backup_filename, intended_filename);
}

static void
restore_backup_configuration (MsdXrandrManager *manager, const char *backup_filename, const char *intended_filename, guint32 timestamp)
{
        int saved_errno;

        if (rename (backup_filename, intended_filename) == 0) {
                GError *error;

                error = NULL;
                if (!apply_configuration_from_filename (manager, intended_filename, FALSE, timestamp, &error)) {
                        error_message (manager, _("Could not restore the display's configuration"), error, NULL);

                        if (error)
                                g_error_free (error);
                }

                return;
        }

        saved_errno = errno;

        /* ENOENT means the original file didn't exist.  That is *not* an error;
         * the backup was not created because there wasn't even an original
         * monitors.xml (such as on a first-time login).  Note that *here* there
         * is a "didn't work" monitors.xml, so we must delete that one.
         */
        if (saved_errno == ENOENT)
                unlink (intended_filename);
        else {
                char *msg;

                msg = g_strdup_printf ("Could not rename %s to %s: %s",
                                       backup_filename, intended_filename,
                                       g_strerror (saved_errno));
                error_message (manager,
                               _("Could not restore the display's configuration from a backup"),
                               NULL,
                               msg);
                g_free (msg);
        }

        unlink (backup_filename);
}

typedef struct {
        MsdXrandrManager *manager;
        GtkWidget *dialog;
        GMainLoop *loop;

        int countdown;
        int response_id;
} TimeoutDialog;

static void
print_countdown_text (TimeoutDialog *timeout)
{
        gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (timeout->dialog),
                                                  ngettext ("The display will be reset to its previous configuration in %d second",
                                                            "The display will be reset to its previous configuration in %d seconds",
                                                            timeout->countdown),
                                                  timeout->countdown);
}

static gboolean
timeout_cb (gpointer data)
{
        TimeoutDialog *timeout = data;

        timeout->countdown--;

        if (timeout->countdown == 0) {
                timeout->response_id = GTK_RESPONSE_CANCEL;
                g_main_loop_quit (timeout->loop);
        } else {
                print_countdown_text (timeout);
        }

        return TRUE;
}

static void
timeout_response_cb (GtkDialog *dialog G_GNUC_UNUSED,
                     int        response_id,
                     gpointer   data)
{
        TimeoutDialog *timeout = data;

        if (response_id == GTK_RESPONSE_DELETE_EVENT) {
                /* The user closed the dialog or pressed ESC, revert */
                timeout->response_id = GTK_RESPONSE_CANCEL;
        } else
                timeout->response_id = response_id;

        g_main_loop_quit (timeout->loop);
}

static gboolean
user_says_things_are_ok (MsdXrandrManager *manager, gpointer parent_window G_GNUC_UNUSED)
{
        TimeoutDialog timeout;
        guint timeout_id;
        g_autoptr(GMainLoop) loop = g_main_loop_new (NULL, FALSE);
        timeout.loop = loop;

        timeout.manager = manager;

        timeout.dialog = gtk_message_dialog_new (NULL,
                                                 GTK_DIALOG_MODAL,
                                                 GTK_MESSAGE_QUESTION,
                                                 GTK_BUTTONS_NONE,
                                                 _("Does the display look OK?"));

        timeout.countdown = CONFIRMATION_DIALOG_SECONDS;

        print_countdown_text (&timeout);

        gtk_window_set_icon_name (GTK_WINDOW (timeout.dialog), "preferences-desktop-display");
        gtk_dialog_add_button (GTK_DIALOG (timeout.dialog), _("_Restore Previous Configuration"), GTK_RESPONSE_CANCEL);
        gtk_dialog_add_button (GTK_DIALOG (timeout.dialog), _("_Keep This Configuration"), GTK_RESPONSE_ACCEPT);
        gtk_dialog_set_default_response (GTK_DIALOG (timeout.dialog), GTK_RESPONSE_ACCEPT); /* ah, the optimism */

        g_signal_connect (timeout.dialog, "response",
                          G_CALLBACK (timeout_response_cb),
                          &timeout);

        gtk_widget_realize (timeout.dialog);

        gtk_window_present (GTK_WINDOW (timeout.dialog));
        /* We don't use g_timeout_add_seconds() since we actually care that the user sees "real" second ticks in the dialog */
        timeout_id = g_timeout_add (1000,
                                    timeout_cb,
                                    &timeout);
        g_main_loop_run (loop);

        gtk_window_destroy (GTK_WINDOW (timeout.dialog));
        g_source_remove (timeout_id);

        if (timeout.response_id == GTK_RESPONSE_ACCEPT)
                return TRUE;
        else
                return FALSE;
}

struct confirmation {
        MsdXrandrManager *manager;
        gpointer parent_window G_GNUC_UNUSED;
        guint32 timestamp;
};

static gboolean
confirm_with_user_idle_cb (gpointer data)
{
        struct confirmation *confirmation = data;
        char *backup_filename;
        char *intended_filename;

        backup_filename = nexaris_rr_config_get_backup_filename ();
        intended_filename = nexaris_rr_config_get_intended_filename ();

        if (user_says_things_are_ok (confirmation->manager, confirmation->parent_window))
                unlink (backup_filename);
        else
                restore_backup_configuration (confirmation->manager, backup_filename, intended_filename, confirmation->timestamp);

        g_free (confirmation);

        return FALSE;
}

static void
queue_confirmation_by_user (MsdXrandrManager *manager, gpointer parent_window, guint32 timestamp)
{
        struct confirmation *confirmation;

        confirmation = g_new (struct confirmation, 1);
        confirmation->manager = manager;
        confirmation->parent_window = parent_window;
        confirmation->timestamp = timestamp;

        g_idle_add (confirm_with_user_idle_cb, confirmation);
}

static gboolean
try_to_apply_intended_configuration (MsdXrandrManager *manager, gpointer parent_window, guint32 timestamp, GError **error)
{
        char *backup_filename;
        char *intended_filename;
        gboolean result;

        /* Try to apply the intended configuration */

        backup_filename = nexaris_rr_config_get_backup_filename ();
        intended_filename = nexaris_rr_config_get_intended_filename ();

        result = apply_configuration_from_filename (manager, intended_filename, FALSE, timestamp, error);
        if (!result) {
                error_message (manager, _("The selected configuration for displays could not be applied"), error ? *error : NULL, NULL);
                restore_backup_configuration_without_messages (backup_filename, intended_filename);
                goto out;
        } else {
                /* We need to return as quickly as possible, so instead of
                 * confirming with the user right here, we do it in an idle
                 * handler.  The caller only expects a status for "could you
                 * change the RANDR configuration?", not "is the user OK with it
                 * as well?".
                 */
                queue_confirmation_by_user (manager, parent_window, timestamp);
        }

out:
        g_free (backup_filename);
        g_free (intended_filename);

        return result;
}

/* DBus method for org.nexaris.SettingsDaemon.XRANDR ApplyConfiguration; see msd-xrandr-manager.xml for the interface definition */
static gboolean
msd_xrandr_manager_apply_configuration (MsdXrandrManager *manager,
                                        GError          **error)
{
        return try_to_apply_intended_configuration (manager, NULL, GDK_CURRENT_TIME, error);
}

/* DBus method for org.nexaris.SettingsDaemon.XRANDR_2 ApplyConfiguration; see msd-xrandr-manager.xml for the interface definition */
static gboolean
msd_xrandr_manager_2_apply_configuration (MsdXrandrManager *manager,
                                          gint64            parent_window_id,
                                          gint64            timestamp,
                                          GError          **error)
{
        gboolean result;

        /* GTK4 cannot wrap a foreign X window as a GdkSurface for
         * transient parenting; the confirmation dialog is simply not
         * transient in that case. */
        result = try_to_apply_intended_configuration (manager, NULL,
                                                      (guint32) timestamp, error);

        return result;
}

static gboolean
is_laptop (NexarisRRScreen *screen, NexarisRROutputInfo *output)
{
        NexarisRROutput *rr_output;

        rr_output = nexaris_rr_screen_get_output_by_name (screen, nexaris_rr_output_info_get_name (output));
        return nexaris_rr_output_is_laptop (rr_output);
}

static gboolean
get_clone_size (NexarisRRScreen *screen, int *width, int *height)
{
        NexarisRRMode **modes = nexaris_rr_screen_list_clone_modes (screen);
        int best_w, best_h;
        int i;

        best_w = 0;
        best_h = 0;

        for (i = 0; modes[i] != NULL; ++i) {
                NexarisRRMode *mode = modes[i];
                int w, h;

                w = nexaris_rr_mode_get_width (mode);
                h = nexaris_rr_mode_get_height (mode);

                if (w * h > best_w * best_h) {
                        best_w = w;
                        best_h = h;
                }
        }

        if (best_w > 0 && best_h > 0) {
                if (width)
                        *width = best_w;
                if (height)
                        *height = best_h;

                return TRUE;
        }

        return FALSE;
}

static void
print_output (NexarisRROutputInfo *info)
{
        int x, y, width, height;

        g_print ("  Output: %s attached to %s\n", nexaris_rr_output_info_get_display_name (info), nexaris_rr_output_info_get_name (info));
        g_print ("     status: %s\n", nexaris_rr_output_info_is_active (info) ? "on" : "off");

        nexaris_rr_output_info_get_geometry (info, &x, &y, &width, &height);
        g_print ("     width: %d\n", width);
        g_print ("     height: %d\n", height);
        g_print ("     rate: %d\n", nexaris_rr_output_info_get_refresh_rate (info));
        g_print ("     position: %d %d\n", x, y);
}

static void
print_configuration (NexarisRRConfig *config, const char *header)
{
        int i;
        NexarisRROutputInfo **outputs;

        g_print ("=== %s Configuration ===\n", header);
        if (!config) {
                g_print ("  none\n");
                return;
        }

        outputs = nexaris_rr_config_get_outputs (config);
        for (i = 0; outputs[i] != NULL; ++i)
                print_output (outputs[i]);
}

static gboolean
config_is_all_off (NexarisRRConfig *config)
{
        int j;
        NexarisRROutputInfo **outputs;

        outputs = nexaris_rr_config_get_outputs (config);

        for (j = 0; outputs[j] != NULL; ++j) {
                if (nexaris_rr_output_info_is_active (outputs[j])) {
                        return FALSE;
                }
        }

        return TRUE;
}

static NexarisRRConfig *
make_clone_setup (NexarisRRScreen *screen)
{
        NexarisRRConfig *result;
        NexarisRROutputInfo **outputs;
        int width, height;
        int i;

        if (!get_clone_size (screen, &width, &height))
                return NULL;

        result = nexaris_rr_config_new_current (screen, NULL);
        outputs = nexaris_rr_config_get_outputs (result);

        for (i = 0; outputs[i] != NULL; ++i) {
                NexarisRROutputInfo *info = outputs[i];

                nexaris_rr_output_info_set_active (info, FALSE);
                if (nexaris_rr_output_info_is_connected (info)) {
                        NexarisRROutput *output =
                                nexaris_rr_screen_get_output_by_name (screen, nexaris_rr_output_info_get_name (info));
                        NexarisRRMode **modes = nexaris_rr_output_list_modes (output);
                        int j;
                        int best_rate = 0;

                        for (j = 0; modes[j] != NULL; ++j) {
                                NexarisRRMode *mode = modes[j];
                                int w, h;

                                w = nexaris_rr_mode_get_width (mode);
                                h = nexaris_rr_mode_get_height (mode);

                                if (w == width && h == height) {
                                        best_rate = nexaris_rr_mode_get_freq (mode);
                                }
                        }

                        if (best_rate > 0) {
                                nexaris_rr_output_info_set_active (info, TRUE);
                                nexaris_rr_output_info_set_rotation (info, Nexaris_RR_ROTATION_0);
                                nexaris_rr_output_info_set_refresh_rate (info, best_rate);
                                nexaris_rr_output_info_set_geometry (info, 0, 0, width, height);
                        }
                }
        }

        if (config_is_all_off (result)) {
                g_object_unref (result);
                result = NULL;
        }

        print_configuration (result, "clone setup");

        return result;
}

static NexarisRRMode *
find_best_mode (NexarisRROutput *output)
{
        NexarisRRMode *preferred;
        NexarisRRMode **modes;
        int best_size;
        int best_rate;
        int i;
        NexarisRRMode *best_mode;

        preferred = nexaris_rr_output_get_preferred_mode (output);
        if (preferred)
                return preferred;

        modes = nexaris_rr_output_list_modes (output);
        if (!modes)
                return NULL;

        best_size = best_rate = 0;
        best_mode = NULL;

        for (i = 0; modes[i] != NULL; i++) {
                int w, h, r;
                int size;

                w = nexaris_rr_mode_get_width (modes[i]);
                h = nexaris_rr_mode_get_height (modes[i]);
                r = nexaris_rr_mode_get_freq  (modes[i]);

                size = w * h;

                if (size > best_size) {
                        best_size   = size;
                        best_rate   = r;
                        best_mode   = modes[i];
                } else if (size == best_size) {
                        if (r > best_rate) {
                                best_rate = r;
                                best_mode = modes[i];
                        }
                }
        }

        return best_mode;
}

static gboolean
turn_on (NexarisRRScreen *screen,
         NexarisRROutputInfo *info,
         int x, int y)
{
        NexarisRROutput *output = nexaris_rr_screen_get_output_by_name (screen, nexaris_rr_output_info_get_name (info));
        NexarisRRMode *mode = find_best_mode (output);

        if (mode) {
                nexaris_rr_output_info_set_active (info, TRUE);
                nexaris_rr_output_info_set_geometry (info, x, y, nexaris_rr_mode_get_width (mode), nexaris_rr_mode_get_height (mode));
                nexaris_rr_output_info_set_rotation (info, Nexaris_RR_ROTATION_0);
                nexaris_rr_output_info_set_refresh_rate (info, nexaris_rr_mode_get_freq (mode));

                return TRUE;
        }

        return FALSE;
}

static NexarisRRConfig *
make_primary_only_setup (NexarisRRScreen *screen)
{
        /*Leave all of the monitors turned on, just change from mirror to xinerama layout*/
        NexarisRRConfig *result = nexaris_rr_config_new_current (screen, NULL);
        NexarisRROutputInfo **outputs = nexaris_rr_config_get_outputs (result);
        int i, x, width,height;
        x = 0;

        for (i = 0; outputs[i] != NULL; ++i) {
                NexarisRROutputInfo *info = outputs[i];
                width = nexaris_rr_output_info_get_preferred_width (info);
                height = nexaris_rr_output_info_get_preferred_height (info);
                nexaris_rr_output_info_set_geometry (info, x, 0, width, height);
                nexaris_rr_output_info_set_active (info, TRUE);
                x = x + width;
        }

        if (result && config_is_all_off (result)) {
                g_object_unref (G_OBJECT (result));
                result = NULL;
        }

        nexaris_rr_config_set_clone (result, FALSE);
        print_configuration (result, "Primary only setup");

        return result;
}

static NexarisRRConfig *
make_laptop_setup (NexarisRRScreen *screen)
{
        /* Turn on the laptop, disable everything else */
        NexarisRRConfig *result = nexaris_rr_config_new_current (screen, NULL);
        NexarisRROutputInfo **outputs = nexaris_rr_config_get_outputs (result);
        int i;

        for (i = 0; outputs[i] != NULL; ++i) {
                NexarisRROutputInfo *info = outputs[i];

                if (is_laptop (screen, info)) {
                        if (!turn_on (screen, info, 0, 0)) {
                                g_object_unref (G_OBJECT (result));
                                result = NULL;
                                break;
                        }
                }
                else {
                        nexaris_rr_output_info_set_active (info, FALSE);
                }
        }

        if (result && config_is_all_off (result)) {
                g_object_unref (G_OBJECT (result));
                result = NULL;
        }

        print_configuration (result, "Laptop setup");

        /* FIXME - Maybe we should return NULL if there is more than
         * one connected "laptop" screen?
         */
        return result;
}

static int
turn_on_and_get_rightmost_offset (NexarisRRScreen *screen, NexarisRROutputInfo *info, int x)
{
        if (turn_on (screen, info, x, 0)) {
                int width;
                nexaris_rr_output_info_get_geometry (info, NULL, NULL, &width, NULL);
                x += width;
        }

        return x;
}

static NexarisRRConfig *
make_xinerama_setup (NexarisRRScreen *screen)
{
        /* Turn on everything that has a preferred mode, and
         * position it from left to right
         */
        NexarisRRConfig *result = nexaris_rr_config_new_current (screen, NULL);
	NexarisRROutputInfo **outputs = nexaris_rr_config_get_outputs (result);
        int i;
        int x;

        x = 0;
        for (i = 0; outputs[i] != NULL; ++i) {
                NexarisRROutputInfo *info = outputs[i];

                if (is_laptop (screen, info))
                        x = turn_on_and_get_rightmost_offset (screen, info, x);
        }

        for (i = 0; outputs[i] != NULL; ++i) {
                NexarisRROutputInfo *info = outputs[i];

                if (nexaris_rr_output_info_is_connected (info) && !is_laptop (screen, info))
                        x = turn_on_and_get_rightmost_offset (screen, info, x);
        }

        if (config_is_all_off (result)) {
                g_object_unref (G_OBJECT (result));
                result = NULL;
        }

        print_configuration (result, "xinerama setup");

        return result;
}

static NexarisRRConfig *
make_other_setup (NexarisRRScreen *screen)
{
        /* Turn off all laptops, and make all external monitors clone
         * from (0, 0)
         */

        NexarisRRConfig *result = nexaris_rr_config_new_current (screen, NULL);
        NexarisRROutputInfo **outputs = nexaris_rr_config_get_outputs (result);
        int i;

        for (i = 0; outputs[i] != NULL; ++i) {
                NexarisRROutputInfo *info = outputs[i];

                if (is_laptop (screen, info)) {
                        nexaris_rr_output_info_set_active (info, FALSE);
                }
                else {
                        if (nexaris_rr_output_info_is_connected (info))
                                turn_on (screen, info, 0, 0);
               }
        }

        if (config_is_all_off (result)) {
                g_object_unref (G_OBJECT (result));
                result = NULL;
        }

        print_configuration (result, "other setup");

        return result;
}

static GPtrArray *
sanitize (MsdXrandrManager *manager, GPtrArray *array)
{
        int i;
        GPtrArray *new;

        g_debug ("before sanitizing");

        for (i = 0; i < array->len; ++i) {
                if (array->pdata[i]) {
                        print_configuration (array->pdata[i], "before");
                }
        }

        /* Remove configurations that are duplicates of
         * configurations earlier in the cycle
         */
        for (i = 0; i < array->len; i++) {
                int j;

                for (j = i + 1; j < array->len; j++) {
                        NexarisRRConfig *this = array->pdata[j];
                        NexarisRRConfig *other = array->pdata[i];

                        if (this && other && nexaris_rr_config_equal (this, other)) {
                                g_debug ("removing duplicate configuration");
                                g_object_unref (this);
                                array->pdata[j] = NULL;
                                break;
                        }
                }
        }

        for (i = 0; i < array->len; ++i) {
                NexarisRRConfig *config = array->pdata[i];

                if (config && config_is_all_off (config)) {
                        g_debug ("removing configuration as all outputs are off");
                        g_object_unref (array->pdata[i]);
                        array->pdata[i] = NULL;
                }
        }

        /* Do a final sanitization pass.  This will remove configurations that
         * don't fit in the framebuffer's Virtual size.
         */

        for (i = 0; i < array->len; i++) {
                NexarisRRConfig *config = array->pdata[i];

                if (config) {
                        GError *error;

                        error = NULL;
                        if (!nexaris_rr_config_applicable (config, manager->priv->rw_screen, &error)) { /* NULL-GError */
                                g_debug ("removing configuration which is not applicable because %s", error->message);
                                g_error_free (error);

                                g_object_unref (config);
                                array->pdata[i] = NULL;
                        }
                }
        }

        /* Remove NULL configurations */
        new = g_ptr_array_new ();

        for (i = 0; i < array->len; ++i) {
                if (array->pdata[i]) {
                        g_ptr_array_add (new, array->pdata[i]);
                        print_configuration (array->pdata[i], "Final");
                }
        }

        if (new->len > 0) {
                g_ptr_array_add (new, NULL);
        } else {
                g_ptr_array_free (new, TRUE);
                new = NULL;
        }

        g_ptr_array_free (array, TRUE);

        return new;
}

static void
generate_fn_f7_configs (MsdXrandrManager *mgr)
{
        GPtrArray *array = g_ptr_array_new ();
        NexarisRRScreen *screen = mgr->priv->rw_screen;

        g_debug ("Generating configurations");

        /* Free any existing list of configurations */
        if (mgr->priv->fn_f7_configs) {
                int i;

                for (i = 0; mgr->priv->fn_f7_configs[i] != NULL; ++i)
                        g_object_unref (mgr->priv->fn_f7_configs[i]);
                g_free (mgr->priv->fn_f7_configs);

                mgr->priv->fn_f7_configs = NULL;
                mgr->priv->current_fn_f7_config = -1;
        }

        g_ptr_array_add (array, nexaris_rr_config_new_current (screen, NULL));
        g_ptr_array_add (array, make_clone_setup (screen));
        g_ptr_array_add (array, make_xinerama_setup (screen));
        g_ptr_array_add (array, make_laptop_setup (screen));
        g_ptr_array_add (array, make_other_setup (screen));

        array = sanitize (mgr, array);

        if (array) {
                mgr->priv->fn_f7_configs = (NexarisRRConfig **)g_ptr_array_free (array, FALSE);
                mgr->priv->current_fn_f7_config = 0;
        }
}

static void
error_message (MsdXrandrManager *mgr, const char *primary_text, GError *error_to_display, const char *secondary_text)
{
#ifdef HAVE_LIBNOTIFY
        MsdXrandrManagerPrivate *priv = mgr->priv;
        NotifyNotification *notification;

        g_assert (error_to_display == NULL || secondary_text == NULL);

        if (priv->status_icon)
                notification = notify_notification_new (primary_text,
                                                        error_to_display ? error_to_display->message : secondary_text,
                                                        msd_status_icon_get_icon_name (priv->status_icon));
        else
                notification = notify_notification_new (primary_text,
                                                        error_to_display ? error_to_display->message : secondary_text,
                                                        MSD_XRANDR_ICON_NAME);

        notify_notification_show (notification, NULL); /* NULL-GError */
#else
        GtkWidget *dialog;

        dialog = gtk_message_dialog_new (NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
                                         "%s", primary_text);
        gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (dialog), "%s",
                                                  error_to_display ? error_to_display->message : secondary_text);

        g_signal_connect (dialog, "response",
                          G_CALLBACK (gtk_window_destroy), NULL);
        gtk_window_present (GTK_WINDOW (dialog));
#endif /* HAVE_LIBNOTIFY */
}

static void
handle_fn_f7 (MsdXrandrManager *mgr, guint32 timestamp)
{
        MsdXrandrManagerPrivate *priv = mgr->priv;
        NexarisRRScreen *screen = priv->rw_screen;
        NexarisRRConfig *current;
        GError *error;

        /* Theory of fn-F7 operation
         *
         * We maintain a datastructure "fn_f7_status", that contains
         * a list of NexarisRRConfig's. Each of the NexarisRRConfigs has a
         * mode (or "off") for each connected output.
         *
         * When the user hits fn-F7, we cycle to the next NexarisRRConfig
         * in the data structure. If the data structure does not exist, it
         * is generated. If the configs in the data structure do not match
         * the current hardware reality, it is regenerated.
         *
         */
        g_debug ("Handling fn-f7");

        log_open ();
        log_msg ("Handling XF86Display hotkey - timestamp %u\n", timestamp);

        error = NULL;
        if (!nexaris_rr_screen_refresh (screen, &error) && error) {
                char *str;

                str = g_strdup_printf (_("Could not refresh the screen information: %s"), error->message);
                g_error_free (error);

                log_msg ("%s\n", str);
                error_message (mgr, str, NULL, _("Trying to switch the monitor configuration anyway."));
                g_free (str);
        }

        if (!priv->fn_f7_configs) {
                log_msg ("Generating stock configurations:\n");
                generate_fn_f7_configs (mgr);
                log_configurations (priv->fn_f7_configs);
        }

        current = nexaris_rr_config_new_current (screen, NULL);

        if (priv->fn_f7_configs &&
            (!nexaris_rr_config_match (current, priv->fn_f7_configs[0]) ||
             !nexaris_rr_config_equal (current, priv->fn_f7_configs[mgr->priv->current_fn_f7_config]))) {
                    /* Our view of the world is incorrect, so regenerate the
                     * configurations
                     */
                    generate_fn_f7_configs (mgr);
                    log_msg ("Regenerated stock configurations:\n");
                    log_configurations (priv->fn_f7_configs);
            }

        g_object_unref (current);

        if (priv->fn_f7_configs) {
                guint32 server_timestamp;
                gboolean success;

                mgr->priv->current_fn_f7_config++;

                if (priv->fn_f7_configs[mgr->priv->current_fn_f7_config] == NULL)
                        mgr->priv->current_fn_f7_config = 0;

                g_debug ("cycling to next configuration (%d)", mgr->priv->current_fn_f7_config);

                print_configuration (priv->fn_f7_configs[mgr->priv->current_fn_f7_config], "new config");

                g_debug ("applying");

                /* See https://bugzilla.gnome.org/show_bug.cgi?id=610482
                 *
                 * Sometimes we'll get two rapid XF86Display keypress events,
                 * but their timestamps will be out of order with respect to the
                 * RANDR timestamps.  This *may* be due to stupid BIOSes sending
                 * out display-switch keystrokes "to make Windows work".
                 *
                 * The X server will error out if the timestamp provided is
                 * older than a previous change configuration timestamp. We
                 * assume here that we do want this event to go through still,
                 * since kernel timestamps may be skewed wrt the X server.
                 */
                nexaris_rr_screen_get_timestamps (screen, NULL, &server_timestamp);
                if (timestamp < server_timestamp)
                        timestamp = server_timestamp;

                success = apply_configuration_and_display_error (mgr, priv->fn_f7_configs[mgr->priv->current_fn_f7_config], timestamp);

                if (success) {
                        log_msg ("Successfully switched to configuration (timestamp %u):\n", timestamp);
                        log_configuration (priv->fn_f7_configs[mgr->priv->current_fn_f7_config]);
                }
        }
        else {
                g_debug ("no configurations generated");
        }

        log_close ();

        g_debug ("done handling fn-f7");
}

static NexarisRROutputInfo *
get_laptop_output_info (NexarisRRScreen *screen, NexarisRRConfig *config)
{
        int i;
        NexarisRROutputInfo **outputs = nexaris_rr_config_get_outputs (config);

        for (i = 0; outputs[i] != NULL; i++) {
                if (is_laptop (screen, outputs[i]))
                        return outputs[i];
        }

        return NULL;

}

static NexarisRRRotation
get_next_rotation (NexarisRRRotation allowed_rotations, NexarisRRRotation current_rotation)
{
        int i;
        int current_index;

        /* First, find the index of the current rotation */

        current_index = -1;

        for (i = 0; i < G_N_ELEMENTS (possible_rotations); i++) {
                NexarisRRRotation r;

                r = possible_rotations[i];
                if (r == current_rotation) {
                        current_index = i;
                        break;
                }
        }

        if (current_index == -1) {
                /* Huh, the current_rotation was not one of the supported rotations.  Bail out. */
                return current_rotation;
        }

        /* Then, find the next rotation that is allowed */

        i = (current_index + 1) % G_N_ELEMENTS (possible_rotations);

        while (1) {
                NexarisRRRotation r;

                r = possible_rotations[i];
                if (r == current_rotation) {
                        /* We wrapped around and no other rotation is suported.  Bummer. */
                        return current_rotation;
                } else if (r & allowed_rotations)
                        return r;

                i = (i + 1) % G_N_ELEMENTS (possible_rotations);
        }
}

/* We use this when the XF86RotateWindows key is pressed.  That key is present
 * on some tablet PCs; they use it so that the user can rotate the tablet
 * easily.
 */
static void
handle_rotate_windows (MsdXrandrManager *mgr, guint32 timestamp)
{
        MsdXrandrManagerPrivate *priv = mgr->priv;
        NexarisRRScreen *screen = priv->rw_screen;
        NexarisRRConfig *current;
        NexarisRROutputInfo *rotatable_output_info;
        int num_allowed_rotations;
        NexarisRRRotation allowed_rotations;
        NexarisRRRotation next_rotation;

        g_debug ("Handling XF86RotateWindows");

        /* Which output? */

        current = nexaris_rr_config_new_current (screen, NULL);

        rotatable_output_info = get_laptop_output_info (screen, current);
        if (rotatable_output_info == NULL) {
                g_debug ("No laptop outputs found to rotate; XF86RotateWindows key will do nothing");
                goto out;
        }

        /* Which rotation? */

        get_allowed_rotations_for_output (current, priv->rw_screen, rotatable_output_info, &num_allowed_rotations, &allowed_rotations);
        next_rotation = get_next_rotation (allowed_rotations, nexaris_rr_output_info_get_rotation (rotatable_output_info));

        if (next_rotation == nexaris_rr_output_info_get_rotation (rotatable_output_info)) {
                g_debug ("No rotations are supported other than the current one; XF86RotateWindows key will do nothing");
                goto out;
        }

        /* Rotate */

        nexaris_rr_output_info_set_rotation (rotatable_output_info, next_rotation);

        apply_configuration_and_display_error (mgr, current, timestamp);

out:
        g_object_unref (current);
}

static void
xrandr_handle_key_event (MsdXrandrManager *manager, XEvent *xev)
{
        if (!manager->priv->running)
                return;

        /* verify we have a key event */
        if (xev->xany.type != KeyPress)
                return;

        if (xev->xkey.keycode == manager->priv->switch_video_mode_keycode)
                handle_fn_f7 (manager, xev->xkey.time);
        else if (xev->xkey.keycode == manager->priv->rotate_windows_keycode)
                handle_rotate_windows (manager, xev->xkey.time);
}

#ifdef GDK_WINDOWING_X11
typedef struct {
        XEvent event;
        MsdXrandrManager *manager;
} PendingXrandrKeyEvent;

static gboolean
xrandr_deliver_cb (gpointer data)
{
        PendingXrandrKeyEvent *pending = data;

        xrandr_handle_key_event (pending->manager, &pending->event);

        g_object_unref (pending->manager);
        g_free (pending);
        return G_SOURCE_REMOVE;
}

static gpointer
xrandr_events_thread (gpointer user_data)
{
        MsdXrandrManager *manager = user_data;
        MsdXrandrManagerPrivate *p = manager->priv;
        Display *dpy = p->key_xdisplay;
        int fd = ConnectionNumber (dpy);
        struct timeval tv;
        fd_set fds;

        while (g_atomic_int_get (&p->key_events_running)) {
                FD_ZERO (&fds);
                FD_SET (fd, &fds);
                tv.tv_sec = 0;
                tv.tv_usec = 100 * 1000;
                if (select (fd + 1, &fds, NULL, NULL, &tv) <= 0)
                        continue;
                while (XPending (dpy) > 0) {
                        XEvent xev;
                        PendingXrandrKeyEvent *pending;

                        XNextEvent (dpy, &xev);
                        if (xev.type != KeyPress)
                                continue;
                        pending = g_new0 (PendingXrandrKeyEvent, 1);
                        pending->event = xev;
                        pending->manager = g_object_ref (manager);
                        g_main_context_invoke (NULL, xrandr_deliver_cb,
                                               pending);
                }
        }

        return NULL;
}
#endif /* GDK_WINDOWING_X11 */

static void
refresh_tray_icon_menu_if_active (MsdXrandrManager *manager, guint32 timestamp G_GNUC_UNUSED)
{
        MsdXrandrManagerPrivate *priv = manager->priv;

        if (priv->popup_menu) {
                /* Free the old configuration/labeler, then rebuild and
                 * re-attach the menu on the status icon. */
                nexaris_rr_labeler_hide (priv->labeler);
                g_object_unref (priv->labeler);
                priv->labeler = NULL;
                g_object_unref (priv->configuration);
                priv->configuration = NULL;
                priv->popup_menu = NULL;

                rebuild_popup_menu (manager);
        }
}

static void
auto_configure_outputs (MsdXrandrManager *manager, guint32 timestamp)
{
        MsdXrandrManagerPrivate *priv = manager->priv;
        NexarisRRConfig *config;
        NexarisRROutputInfo **outputs;
        int i;
        GList *just_turned_on;
        GList *l;
        int x;
        GError *error;
        gboolean applicable;

        config = nexaris_rr_config_new_current (priv->rw_screen, NULL);

        /* For outputs that are connected and on (i.e. they have a CRTC assigned
         * to them, so they are getting a signal), we leave them as they are
         * with their current modes.
         *
         * For other outputs, we will turn on connected-but-off outputs and turn
         * off disconnected-but-on outputs.
         *
         * FIXME: If an output remained connected+on, it would be nice to ensure
         * that the output's CRTCs still has a reasonable mode (think of
         * changing one monitor for another with different capabilities).
         */

        just_turned_on = NULL;
        outputs = nexaris_rr_config_get_outputs (config);

        for (i = 0; outputs[i] != NULL; i++) {
                NexarisRROutputInfo *output = outputs[i];

                if (nexaris_rr_output_info_is_connected (output) && !nexaris_rr_output_info_is_active (output)) {
                        nexaris_rr_output_info_set_active (output, TRUE);
                        nexaris_rr_output_info_set_rotation (output, Nexaris_RR_ROTATION_0);
                        just_turned_on = g_list_prepend (just_turned_on, GINT_TO_POINTER (i));
                } else if (!nexaris_rr_output_info_is_connected (output) && nexaris_rr_output_info_is_active (output))
                        nexaris_rr_output_info_set_active (output, FALSE);
        }

        /* Now, lay out the outputs from left to right.  Put first the outputs
         * which remained on; put last the outputs that were newly turned on.
         */

        x = 0;

        /* First, outputs that remained on */

        for (i = 0; outputs[i] != NULL; i++) {
                NexarisRROutputInfo *output = outputs[i];

                if (g_list_find (just_turned_on, GINT_TO_POINTER (i)))
                        continue;

                if (nexaris_rr_output_info_is_active (output)) {
                        int width, height;
                        g_assert (nexaris_rr_output_info_is_connected (output));

                        nexaris_rr_output_info_get_geometry (output, NULL, NULL, &width, &height);
			nexaris_rr_output_info_set_geometry (output, x, 0, width, height);

                        x += width;
                }
        }

        /* Second, outputs that were newly-turned on */

        for (l = just_turned_on; l; l = l->next) {
                NexarisRROutputInfo *output;
		int width;

                i = GPOINTER_TO_INT (l->data);
                output = outputs[i];

                g_assert (nexaris_rr_output_info_is_active (output) && nexaris_rr_output_info_is_connected (output));

                /* since the output was off, use its preferred width/height (it doesn't have a real width/height yet) */
                width = nexaris_rr_output_info_get_preferred_width (output);
                nexaris_rr_output_info_set_geometry (output, x, 0, width, nexaris_rr_output_info_get_preferred_height (output));

                x += width;
        }

        /* Check if we have a large enough framebuffer size.  If not, turn off
         * outputs from right to left until we reach a usable size.
         */

        just_turned_on = g_list_reverse (just_turned_on); /* now the outputs here are from right to left */

        l = just_turned_on;
        while (1) {
                NexarisRROutputInfo *output;
                gboolean is_bounds_error;

                error = NULL;
                applicable = nexaris_rr_config_applicable (config, priv->rw_screen, &error);

                if (applicable)
                        break;

                is_bounds_error = g_error_matches (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_BOUNDS_ERROR);
                g_error_free (error);

                if (!is_bounds_error)
                        break;

                if (l) {
                        i = GPOINTER_TO_INT (l->data);
                        l = l->next;

                        output = outputs[i];
                        nexaris_rr_output_info_set_active (output, FALSE);
                } else
                        break;
        }

        /* Apply the configuration! */

        if (applicable)
                apply_configuration_and_display_error (manager, config, timestamp);

        g_list_free (just_turned_on);
        g_object_unref (config);

        /* Finally, even though we did a best-effort job in sanitizing the
         * outputs, we don't know the physical layout of the monitors.  We'll
         * start the display capplet so that the user can tweak things to his
         * liking.
         */

#if 0
        /* FIXME: This is disabled for now.  The capplet is not a single-instance application.
         * If you do this:
         *
         *   1. Start the display capplet
         *
         *   2. Plug an extra monitor
         *
         *   3. Hit the "Detect displays" button
         *
         * Then we will get a RANDR event because X re-probes the outputs.  We don't want to
         * start up a second display capplet right there!
         */

        run_display_capplet (NULL);
#endif
}

static void
apply_color_profiles (void)
{
        gboolean ret;
        GError *error = NULL;

        /* run the nexaris-color-manager apply program */
        ret = g_spawn_command_line_async (BINDIR "/gcm-apply", &error);
        if (!ret) {
                /* only print the warning if the binary is installed */
                if (error->code != G_SPAWN_ERROR_NOENT) {
                        g_warning ("failed to apply color profiles: %s", error->message);
                }
                g_error_free (error);
        }
}

static gboolean
has_hotplug_mode_update (NexarisRRScreen *screen)
{
        NexarisRROutput **outputs;
        int i;

        outputs = nexaris_rr_screen_list_outputs (screen);

        for (i = 0; outputs[i] != NULL; i++) {
                if (nexaris_rr_output_get_hotplug_mode_update (outputs[i]))
                        return TRUE;
        }

        return FALSE;
}

static void
on_randr_event (NexarisRRScreen *screen, gpointer data)
{
        MsdXrandrManager *manager = MSD_XRANDR_MANAGER (data);
        MsdXrandrManagerPrivate *priv = manager->priv;
        guint32 change_timestamp, config_timestamp;

        if (!priv->running)
                return;

        nexaris_rr_screen_get_timestamps (screen, &change_timestamp, &config_timestamp);

        log_open ();
        log_msg ("Got RANDR event with timestamps change=%u %c config=%u\n",
                 change_timestamp,
                 timestamp_relationship (change_timestamp, config_timestamp),
                 config_timestamp);

        if (change_timestamp >= config_timestamp) {
                /* The event is due to an explicit configuration change.
                 *
                 * If the change was performed by us, then we need to do nothing.
                 *
                 * If the change was done by some other X client, we don't need
                 * to do anything, either; the screen is already configured.
                 */
                show_timestamps_dialog (manager, "ignoring since change > config");
                log_msg ("  Ignoring event since change >= config\n");
        } else if (has_hotplug_mode_update (screen)) {
                /* An output has the hotplug_mode_update property, which
                 * means that the driver is requesting that the desktop
                 * environment apply a new preferred mode on hotplug events
                 * to handle dynamic guest resizing (e.g. SPICE/QXL in VMs).
                 *
                 * In this case, always auto-configure to use the new
                 * preferred mode rather than applying stored configurations.
                 */

                show_timestamps_dialog (manager, "hotplug_mode_update detected, auto-configuring");

                if (config_timestamp != priv->last_config_timestamp) {
                        priv->last_config_timestamp = config_timestamp;
                        auto_configure_outputs (manager, config_timestamp);
                        log_msg ("  Automatically configured outputs for hotplug_mode_update\n");
                } else
                        log_msg ("  Ignored hotplug_mode_update event as timestamps are the same\n");
        } else {
                /* Here, config_timestamp > change_timestamp.  This means that
                 * the screen got reconfigured because of hotplug/unplug; the X
                 * server is just notifying us, and we need to configure the
                 * outputs in a sane way.
                 */

                char *intended_filename;
                GError *error;
                gboolean success;

                show_timestamps_dialog (manager, "need to deal with reconfiguration, as config > change");

                intended_filename = nexaris_rr_config_get_intended_filename ();

                error = NULL;
                success = apply_configuration_from_filename (manager, intended_filename, TRUE, config_timestamp, &error);
                g_free (intended_filename);

                if (!success) {
                        /* We don't bother checking the error type.
                         *
                         * Both G_FILE_ERROR_NOENT and
                         * Nexaris_RR_ERROR_NO_MATCHING_CONFIG would mean, "there
                         * was no configuration to apply, or none that matched
                         * the current outputs", and in that case we need to run
                         * our fallback.
                         *
                         * Any other error means "we couldn't do the smart thing
                         * of using a previously- saved configuration, anyway,
                         * for some other reason.  In that case, we also need to
                         * run our fallback to avoid leaving the user with a
                         * bogus configuration.
                         */

                        if (error)
                                g_error_free (error);

                        if (config_timestamp != priv->last_config_timestamp) {
                                priv->last_config_timestamp = config_timestamp;
                                auto_configure_outputs (manager, config_timestamp);
                                log_msg ("  Automatically configured outputs to deal with event\n");
                        } else
                                log_msg ("  Ignored event as old and new config timestamps are the same\n");
                } else
                        log_msg ("Applied stored configuration to deal with event\n");
        }

        /* poke nexaris-color-manager */
        apply_color_profiles ();

        refresh_tray_icon_menu_if_active (manager, MAX (change_timestamp, config_timestamp));

        log_close ();
}

static void
run_display_capplet (GtkWidget *widget G_GNUC_UNUSED)
{
        GError *error;

        error = NULL;
        if (!nexaris_gdk_spawn_command_line_on_screen ((GdkScreen *) gdk_display_get_default (),
                                                   MSD_XRANDR_DISPLAY_CAPPLET, &error)) {
                GtkWidget *dialog;

                dialog = gtk_message_dialog_new_with_markup (NULL, 0, GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
                                                             "<span weight=\"bold\" size=\"larger\">"
                                                             "Display configuration could not be run"
                                                             "</span>\n\n"
                                                             "%s", error->message);
                g_signal_connect (dialog, "response",
                                  G_CALLBACK (gtk_window_destroy), NULL);
                gtk_window_present (GTK_WINDOW (dialog));

                g_error_free (error);
        }
}

/* The popup menu is exported over D-Bus via MsdStatusIcon; menu item
 * activations arrive as action strings through "menu-item-activated".
 * Actions: "enable:<output>", "rotate:<output>:<rot>", "mirror",
 * "configure". */

static NexarisRROutputInfo *
find_output_info_by_name (MsdXrandrManager *manager, const char *name)
{
        NexarisRROutputInfo **outputs;
        int i;

        outputs = nexaris_rr_config_get_outputs (manager->priv->configuration);
        for (i = 0; outputs[i] != NULL; i++) {
                if (g_strcmp0 (nexaris_rr_output_info_get_name (outputs[i]), name) == 0)
                        return outputs[i];
        }
        return NULL;
}

static void
monitor_action_cb (MsdXrandrManager *manager, const char *output_name)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;
        NexarisRROutputInfo *output;
        GError *error;

        output = find_output_info_by_name (manager, output_name);
        if (output == NULL)
                return;

        ensure_current_configuration_is_saved ();

        /*The item state was toggled by the watcher; invert the stored state*/
        if (nexaris_rr_output_info_is_active (output)){
                nexaris_rr_output_info_set_active (output, FALSE);
        }
        else {
                int x, y, width, height;
                nexaris_rr_output_info_get_geometry (output, &x, &y, NULL, NULL);
                width = nexaris_rr_output_info_get_preferred_width (output);
                height = nexaris_rr_output_info_get_preferred_height (output);
                nexaris_rr_output_info_set_geometry (output, x, y, width, height);
                nexaris_rr_output_info_set_active (output, TRUE);
        }

        error = NULL;
        if (!nexaris_rr_config_save (priv->configuration, &error)) {
                error_message (manager, _("Could not save monitor configuration"), error, NULL);
                if (error)
                        g_error_free (error);

                return;
        }

        try_to_apply_intended_configuration (manager, NULL, GDK_CURRENT_TIME, NULL);
}

static void
rotation_action_cb (MsdXrandrManager *manager,
                    const char      *output_name,
                    int              rotation)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;
        NexarisRROutputInfo *output;
        GError *error;

        output = find_output_info_by_name (manager, output_name);
        if (output == NULL)
                return;

        ensure_current_configuration_is_saved ();

        nexaris_rr_output_info_set_rotation (output, rotation);

        error = NULL;
        if (!nexaris_rr_config_save (priv->configuration, &error)) {
                error_message (manager, _("Could not save monitor configuration"), error, NULL);
                if (error)
                        g_error_free (error);

                return;
        }

        try_to_apply_intended_configuration (manager, NULL, GDK_CURRENT_TIME, NULL);
}

static void
mirror_action_cb (MsdXrandrManager *manager)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;
        NexarisRRScreen *screen = priv->rw_screen;
        NexarisRRConfig *config;

        ensure_current_configuration_is_saved ();

        if (nexaris_rr_config_get_clone (priv->configuration)) {
                config = make_primary_only_setup (screen);
                /*If nothing worked, bring up the display capplet so the user can reconfigure*/
                if (config == NULL)
                         run_display_capplet (NULL);
        } else {
                config = make_clone_setup (screen);
                if (config == NULL) {
                        error_message (manager, _("Mirroring outputs not supported"), NULL, NULL);
                        return;
                }
        }

        nexaris_rr_config_save (config, NULL);
        try_to_apply_intended_configuration (manager, NULL, GDK_CURRENT_TIME, NULL);

        g_object_unref (config);
}

static void
configure_action_cb (MsdXrandrManager *manager G_GNUC_UNUSED)
{
        run_display_capplet (NULL);
}

static void
xrandr_menu_item_activated_cb (MsdStatusIcon *icon G_GNUC_UNUSED,
                               const char    *action,
                               gpointer       data)
{
        MsdXrandrManager *manager = MSD_XRANDR_MANAGER (data);
        char **parts;
        gsize n_parts;

        parts = g_strsplit (action, ":", -1);
        n_parts = g_strv_length ((char **) parts);

        if (g_strcmp0 (parts[0], "enable") == 0 && n_parts == 2) {
                monitor_action_cb (manager, parts[1]);
        } else if (g_strcmp0 (parts[0], "rotate") == 0 && n_parts == 3) {
                rotation_action_cb (manager, parts[1], atoi (parts[2]));
        } else if (g_strcmp0 (parts[0], "mirror") == 0) {
                mirror_action_cb (manager);
        } else if (g_strcmp0 (parts[0], "configure") == 0) {
                configure_action_cb (manager);
        }

        g_strfreev (parts);
}

static void
get_allowed_rotations_for_output (NexarisRRConfig *config,
                                  NexarisRRScreen *rr_screen,
                                  NexarisRROutputInfo *output,
                                  int *out_num_rotations,
                                  NexarisRRRotation *out_rotations)
{
        NexarisRRRotation current_rotation;
        int i;

        *out_num_rotations = 0;
        *out_rotations = 0;

        current_rotation = nexaris_rr_output_info_get_rotation (output);

        /* Yay for brute force */

        for (i = 0; i < G_N_ELEMENTS (possible_rotations); i++) {
                NexarisRRRotation rotation_to_test;

                rotation_to_test = possible_rotations[i];

                nexaris_rr_output_info_set_rotation (output, rotation_to_test);

                if (nexaris_rr_config_applicable (config, rr_screen, NULL)) { /* NULL-GError */
                        (*out_num_rotations)++;
                        (*out_rotations) |= rotation_to_test;
                }
        }

        nexaris_rr_output_info_set_rotation (output, current_rotation);

        if (*out_num_rotations == 0 || *out_rotations == 0) {
                g_warning ("Huh, output %p says it doesn't support any rotations, and yet it has a current rotation?", output);
                *out_num_rotations = 1;
                *out_rotations = nexaris_rr_output_info_get_rotation (output);
        }
}

static void
add_unsupported_rotation_item (MsdXrandrManager *manager,
                               MsdStatusIconMenu *menu)
{
        msd_status_icon_menu_append (menu,
                                     _("Rotation not supported"),
                                     NULL, NULL);
}

static void
ensure_current_configuration_is_saved (void)
{
        NexarisRRScreen *rr_screen;
        NexarisRRConfig *rr_config;

        /* Normally, nexaris_rr_config_save() creates a backup file based on the
         * old monitors.xml.  However, if *that* file didn't exist, there is
         * nothing from which to create a backup.  So, here we'll save the
         * current/unchanged configuration and then let our caller call
         * nexaris_rr_config_save() again with the new/changed configuration, so
         * that there *will* be a backup file in the end.
         */

        rr_screen = nexaris_rr_screen_new (gdk_display_get_default (), NULL); /* NULL-GError */
        if (!rr_screen)
                return;

        rr_config = nexaris_rr_config_new_current (rr_screen, NULL);
        nexaris_rr_config_save (rr_config, NULL); /* NULL-GError */

        g_object_unref (rr_config);
        g_object_unref (rr_screen);
}

static void
add_items_for_rotations (MsdXrandrManager *manager,
                         MsdStatusIconMenu *menu,
                         NexarisRROutputInfo *output,
                         NexarisRRRotation allowed_rotations)
{
        typedef struct {
                NexarisRRRotation	rotation;
                const char *	name;
        } RotationInfo;
        static const RotationInfo rotations[] = {
                { Nexaris_RR_ROTATION_0, N_("Normal") },
                { Nexaris_RR_ROTATION_90, N_("Left") },
                { Nexaris_RR_ROTATION_270, N_("Right") },
                { Nexaris_RR_ROTATION_180, N_("Upside Down") },
                /* We don't allow REFLECT_X or REFLECT_Y for now, as nexaris-display-properties doesn't allow them, either */
        };

        struct MsdXrandrManagerPrivate *priv = manager->priv;
        int i;
        char *output_name;

        output_name = g_strdup (nexaris_rr_output_info_get_name (output));

        for (i = 0; i < G_N_ELEMENTS (rotations); i++) {
                NexarisRRRotation rot;
                char *action;
                MsdStatusIconMenuItem *item;

                rot = rotations[i].rotation;

                if ((allowed_rotations & rot) == 0) {
                        /* don't display items for rotations which are
                         * unavailable.  Their availability is not under the
                         * user's control, anyway.
                         */
                        continue;
                }

                action = g_strdup_printf ("rotate:%s:%d", output_name, rot);
                item = msd_status_icon_menu_append_checkable
                        (menu, _(rotations[i].name), NULL, action,
                         rot == nexaris_rr_output_info_get_rotation (output), TRUE);
                g_free (action);

                if (!(nexaris_rr_output_info_is_active (output)))
                        msd_status_icon_menu_item_set_sensitive (item, FALSE); /*Rotation can't be set from the OFF state*/
        }

        g_free (output_name);
        (void) priv;
}

static void
add_rotation_items_for_output (MsdXrandrManager *manager,
                               MsdStatusIconMenu *menu,
                               NexarisRROutputInfo *output)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;
        int num_rotations;
        NexarisRRRotation rotations;

        get_allowed_rotations_for_output (priv->configuration, priv->rw_screen, output, &num_rotations, &rotations);

        if (num_rotations == 1)
                add_unsupported_rotation_item (manager, menu);
        else
                add_items_for_rotations (manager, menu, output, rotations);
}

static void
add_enable_option_for_output (MsdXrandrManager *manager,
                              MsdStatusIconMenu *menu,
                              NexarisRROutputInfo *output)
{
        const char *label;
        const char *tooltip;
        char *action;

        if (nexaris_rr_output_info_is_active (output)){
                label = _("ON");
                tooltip = _("Turn this monitor off");
        }
        else {
                label = _("OFF");
                tooltip = _("Turn this monitor on");
        }

        action = g_strdup_printf ("enable:%s", nexaris_rr_output_info_get_name (output));
        {
                MsdStatusIconMenuItem *item;

                item = msd_status_icon_menu_append_checkable
                        (menu, label, NULL, action,
                         nexaris_rr_output_info_is_active (output), TRUE);
                msd_status_icon_menu_item_set_label (item, label);
        }
        g_free (action);
}

static void
add_menu_items_for_output (MsdXrandrManager *manager,
                           MsdStatusIconMenu *menu,
                           NexarisRROutputInfo *output)
{
        /* title item: plain label, no action */
        msd_status_icon_menu_append (menu,
                                     nexaris_rr_output_info_get_display_name (output),
                                     "computer", NULL);

        add_enable_option_for_output (manager, menu, output);
        add_rotation_items_for_output (manager, menu, output);
}

static void
add_menu_items_for_outputs (MsdXrandrManager *manager,
                            MsdStatusIconMenu *menu)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;
        int i;
        NexarisRROutputInfo **outputs;

        outputs = nexaris_rr_config_get_outputs (priv->configuration);
        for (i = 0; outputs[i] != NULL; i++) {
                if (nexaris_rr_output_info_is_connected (outputs[i])) {
                        if (i > 0)
                                msd_status_icon_menu_append_separator (menu);
                        add_menu_items_for_output (manager, menu, outputs[i]);
                }
        }
}

static void
add_menu_items_for_clone (MsdXrandrManager *manager,
                          MsdStatusIconMenu *menu)
{
        MsdStatusIconMenuItem *item;

        msd_status_icon_menu_append_separator (menu);

        item = msd_status_icon_menu_append_checkable
                (menu, _("Same output on all monitors"), NULL, "mirror",
                 nexaris_rr_config_get_clone (manager->priv->configuration), TRUE);
        (void) item;
}

static void
rebuild_popup_menu (MsdXrandrManager *manager)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;
        MsdStatusIconMenu *menu;

        g_assert (priv->configuration == NULL);
        priv->configuration = nexaris_rr_config_new_current (priv->rw_screen, NULL);

        g_assert (priv->labeler == NULL);
        priv->labeler = nexaris_rr_labeler_new (priv->configuration);

        menu = msd_status_icon_menu_new ();

        add_menu_items_for_outputs (manager, menu);
        add_menu_items_for_clone (manager, menu);

        msd_status_icon_menu_append_separator (menu);
        msd_status_icon_menu_append (menu,
                                     _("Configure Display Settings…"),
                                     "preferences-system", "configure");

        /* set_menu() takes ownership of the menu tree */
        msd_status_icon_set_menu (priv->status_icon, menu);
        priv->popup_menu = menu;
}

static void
free_popup_menu_data (MsdXrandrManager *manager)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;

        priv->popup_menu = NULL; /* owned by the status icon now */

        nexaris_rr_labeler_hide (priv->labeler);
        g_object_unref (priv->labeler);
        priv->labeler = NULL;

        g_object_unref (priv->configuration);
        priv->configuration = NULL;
}

static void
status_icon_popup_menu (MsdXrandrManager *manager,
                        guint              button G_GNUC_UNUSED,
                        guint32            timestamp G_GNUC_UNUSED)
{
        if (manager->priv->popup_menu)
                return; /* already built */

        rebuild_popup_menu (manager);
}

static void
status_icon_activate_cb (MsdStatusIcon *status_icon G_GNUC_UNUSED,
                         gpointer       data)
{
        MsdXrandrManager *manager = MSD_XRANDR_MANAGER (data);

        status_icon_popup_menu (manager, 0, GDK_CURRENT_TIME);
}

static void
status_icon_popup_menu_cb (MsdStatusIcon *status_icon G_GNUC_UNUSED,
                           guint          button,
                           guint32        timestamp,
                           gpointer       data)
{
        MsdXrandrManager *manager = MSD_XRANDR_MANAGER (data);

        status_icon_popup_menu (manager, button, timestamp);
}

static void
status_icon_start (MsdXrandrManager *manager)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;

        /* Ideally, we should detect if we are on a tablet and only display
         * the icon in that case.
         */
        if (!priv->status_icon) {
                priv->status_icon = msd_status_icon_new_from_icon_name (MSD_XRANDR_ICON_NAME);
                msd_status_icon_set_tooltip_text (priv->status_icon, _("Configure display settings"));

                g_signal_connect (priv->status_icon, "activate",
                                  G_CALLBACK (status_icon_activate_cb), manager);
                g_signal_connect (priv->status_icon, "popup-menu",
                                  G_CALLBACK (status_icon_popup_menu_cb), manager);
                g_signal_connect (priv->status_icon, "menu-item-activated",
                                  G_CALLBACK (xrandr_menu_item_activated_cb), manager);
        }
}

static void
status_icon_stop (MsdXrandrManager *manager)
{
        struct MsdXrandrManagerPrivate *priv = manager->priv;

        if (priv->status_icon) {
                g_signal_handlers_disconnect_by_func (
                        priv->status_icon, G_CALLBACK (status_icon_activate_cb), manager);
                g_signal_handlers_disconnect_by_func (
                        priv->status_icon, G_CALLBACK (status_icon_popup_menu_cb), manager);
                g_signal_handlers_disconnect_by_func (
                        priv->status_icon, G_CALLBACK (xrandr_menu_item_activated_cb), manager);

                msd_status_icon_set_visible (priv->status_icon, FALSE);
                g_object_unref (priv->status_icon);
                priv->status_icon = NULL;
        }
}

static void
start_or_stop_icon (MsdXrandrManager *manager)
{
        if (g_settings_get_boolean (manager->priv->settings, CONF_KEY_SHOW_NOTIFICATION_ICON)) {
                status_icon_start (manager);
        }
        else {
                status_icon_stop (manager);
        }
}

static void
on_config_changed (GSettings        *settings G_GNUC_UNUSED,
                   gchar            *key,
                   MsdXrandrManager *manager)
{
        if (g_strcmp0 (key, CONF_KEY_SHOW_NOTIFICATION_ICON) == 0)
                start_or_stop_icon (manager);
}

static gboolean
apply_intended_configuration (MsdXrandrManager *manager, const char *intended_filename, guint32 timestamp)
{
        GError *my_error;
        gboolean result;

        my_error = NULL;
        result = apply_configuration_from_filename (manager, intended_filename, TRUE, timestamp, &my_error);
        if (!result) {
                if (my_error) {
                        if (!g_error_matches (my_error, G_FILE_ERROR, G_FILE_ERROR_NOENT) &&
                            !g_error_matches (my_error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_NO_MATCHING_CONFIG))
                                error_message (manager, _("Could not apply the stored configuration for monitors"), my_error, NULL);

                        g_error_free (my_error);
                }
        }

        return result;
}

static void
apply_default_boot_configuration (MsdXrandrManager *mgr, guint32 timestamp)
{
        MsdXrandrManagerPrivate *priv = mgr->priv;
        NexarisRRScreen *screen = priv->rw_screen;
        NexarisRRConfig *config;
        gboolean turn_on_external, turn_on_laptop;

        turn_on_external =
                g_settings_get_boolean (mgr->priv->settings, CONF_KEY_TURN_ON_EXTERNAL_MONITORS_AT_STARTUP);
        turn_on_laptop =
                g_settings_get_boolean (mgr->priv->settings, CONF_KEY_TURN_ON_LAPTOP_MONITOR_AT_STARTUP);

        if (turn_on_external && turn_on_laptop)
                config = make_clone_setup (screen);
        else if (!turn_on_external && turn_on_laptop)
                config = make_laptop_setup (screen);
        else if (turn_on_external && !turn_on_laptop)
                config = make_other_setup (screen);
        else
                config = make_laptop_setup (screen);

        if (config) {
                apply_configuration_and_display_error (mgr, config, timestamp);
                g_object_unref (config);
        }
}

static gboolean
apply_stored_configuration_at_startup (MsdXrandrManager *manager, guint32 timestamp)
{
        GError *my_error;
        gboolean success;
        char *backup_filename;
        char *intended_filename;

        backup_filename = nexaris_rr_config_get_backup_filename ();
        intended_filename = nexaris_rr_config_get_intended_filename ();

        /* 1. See if there was a "saved" configuration.  If there is one, it means
         * that the user had selected to change the display configuration, but the
         * machine crashed.  In that case, we'll apply *that* configuration and save it on top of the
         * "intended" one.
         */

        my_error = NULL;

        success = apply_configuration_from_filename (manager, backup_filename, FALSE, timestamp, &my_error);
        if (success) {
                /* The backup configuration existed, and could be applied
                 * successfully, so we must restore it on top of the
                 * failed/intended one.
                 */
                restore_backup_configuration (manager, backup_filename, intended_filename, timestamp);
                goto out;
        }

        if (!g_error_matches (my_error, G_FILE_ERROR, G_FILE_ERROR_NOENT)) {
                /* Epic fail:  there (probably) was a backup configuration, but
                 * we could not apply it.  The only thing we can do is delete
                 * the backup configuration.  Let's hope that the user doesn't
                 * get left with an unusable display...
                 */

                unlink (backup_filename);
                goto out;
        }

        /* 2. There was no backup configuration!  This means we are
         * good.  Apply the intended configuration instead.
         */

        success = apply_intended_configuration (manager, intended_filename, timestamp);

out:
        if (my_error)
                g_error_free (my_error);

        g_free (backup_filename);
        g_free (intended_filename);

        return success;
}

static gboolean
apply_default_configuration_from_file (MsdXrandrManager *manager, guint32 timestamp)
{
        MsdXrandrManagerPrivate *priv = manager->priv;
        char *default_config_filename;
        gboolean result;

        default_config_filename = g_settings_get_string (priv->settings, CONF_KEY_DEFAULT_CONFIGURATION_FILE);
        if (!default_config_filename)
                return FALSE;

        result = apply_configuration_from_filename (manager, default_config_filename, TRUE, timestamp, NULL);

        g_free (default_config_filename);
        return result;
}

gboolean
msd_xrandr_manager_start (MsdXrandrManager *manager,
                          GError          **error)
{
        GdkDisplay      *display;

        g_debug ("Starting xrandr manager");
        nexaris_settings_profile_start (NULL);

#ifdef GDK_WINDOWING_X11
        if (!GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
                g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                             "X11 display is required for the xrandr plugin");
                nexaris_settings_profile_end (NULL);
                return FALSE;
        }
#else
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                     "The xrandr plugin was built without X11 support");
        nexaris_settings_profile_end (NULL);
        return FALSE;
#endif /* GDK_WINDOWING_X11 */

        log_open ();
        log_msg ("------------------------------------------------------------\nSTARTING XRANDR PLUGIN\n");

        manager->priv->rw_screen = nexaris_rr_screen_new ((GdkScreen *) gdk_display_get_default (), error);

        if (manager->priv->rw_screen == NULL) {
                log_msg ("Could not initialize the RANDR plugin%s%s\n",
                         (error && *error) ? ": " : "",
                         (error && *error) ? (*error)->message : "");
                log_close ();
                return FALSE;
        }

        g_signal_connect (manager->priv->rw_screen, "changed", G_CALLBACK (on_randr_event), manager);

        log_msg ("State of screen at startup:\n");
        log_screen (manager->priv->rw_screen);

        manager->priv->running = TRUE;
        manager->priv->settings = g_settings_new (CONF_SCHEMA);

        g_signal_connect (manager->priv->settings,
                          "changed::" CONF_KEY_SHOW_NOTIFICATION_ICON,
                          G_CALLBACK (on_config_changed),
                          manager);

        display = gdk_display_get_default ();

        /* Private X connection for the key grabs and grabbed-key events:
         * GTK4 has no Gdk event filters. */
        manager->priv->key_xdisplay =
                XOpenDisplay (DisplayString (GDK_DISPLAY_XDISPLAY (display)));
        if (manager->priv->key_xdisplay != NULL) {
                Window xroot = XDefaultRootWindow (manager->priv->key_xdisplay);
                XWindowAttributes atts;

                XGetWindowAttributes (manager->priv->key_xdisplay, xroot, &atts);
                XSelectInput (manager->priv->key_xdisplay, xroot,
                              atts.your_event_mask | KeyPressMask);

                if (manager->priv->switch_video_mode_keycode) {
                        XGrabKey (manager->priv->key_xdisplay,
                                  manager->priv->switch_video_mode_keycode, AnyModifier,
                                  xroot, True, GrabModeAsync, GrabModeAsync);
                }

                if (manager->priv->rotate_windows_keycode) {
                        XGrabKey (manager->priv->key_xdisplay,
                                  manager->priv->rotate_windows_keycode, AnyModifier,
                                  xroot, True, GrabModeAsync, GrabModeAsync);
                }

                manager->priv->key_events_running = TRUE;
                manager->priv->key_thread =
                        g_thread_new ("msd-xrandr-key-events",
                                      xrandr_events_thread, manager);
        }

        show_timestamps_dialog (manager, "Startup");
        if (!apply_stored_configuration_at_startup (manager, GDK_CURRENT_TIME)) /* we don't have a real timestamp at startup anyway */
                if (!apply_default_configuration_from_file (manager, GDK_CURRENT_TIME))
                        if (!g_settings_get_boolean (manager->priv->settings, CONF_KEY_USE_XORG_MONITOR_SETTINGS))
                                apply_default_boot_configuration (manager, GDK_CURRENT_TIME);

        log_msg ("State of screen after initial configuration:\n");
        log_screen (manager->priv->rw_screen);



        start_or_stop_icon (manager);

        log_close ();

        nexaris_settings_profile_end (NULL);

        return TRUE;
}

void
msd_xrandr_manager_stop (MsdXrandrManager *manager)
{
        GdkDisplay      *display;

        g_debug ("Stopping xrandr manager");

#ifdef GDK_WINDOWING_X11
        if (!GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
                return;
#endif /* GDK_WINDOWING_X11 */

        manager->priv->running = FALSE;

        display = gdk_display_get_default ();

        if (manager->priv->key_thread != NULL) {
                g_atomic_int_set (&manager->priv->key_events_running, FALSE);
                g_thread_join (manager->priv->key_thread);
                manager->priv->key_thread = NULL;
        }
        if (manager->priv->key_xdisplay != NULL) {
                if (manager->priv->switch_video_mode_keycode) {
                        XUngrabKey (manager->priv->key_xdisplay,
                                    manager->priv->switch_video_mode_keycode, AnyModifier,
                                    XDefaultRootWindow (manager->priv->key_xdisplay));
                }
                if (manager->priv->rotate_windows_keycode) {
                        XUngrabKey (manager->priv->key_xdisplay,
                                    manager->priv->rotate_windows_keycode, AnyModifier,
                                    XDefaultRootWindow (manager->priv->key_xdisplay));
                }
                XCloseDisplay (manager->priv->key_xdisplay);
                manager->priv->key_xdisplay = NULL;
        }

        if (manager->priv->settings != NULL) {
                g_object_unref (manager->priv->settings);
                manager->priv->settings = NULL;
        }

        if (manager->priv->popup_menu != NULL) {
                free_popup_menu_data (manager);
        }

        if (manager->priv->rw_screen != NULL) {
                g_object_unref (manager->priv->rw_screen);
                manager->priv->rw_screen = NULL;
        }

        if (manager->priv->owner_id > 0) {
                g_bus_unown_name (manager->priv->owner_id);
                manager->priv->owner_id = 0;
        }

        if (manager->priv->connection != NULL) {
                g_object_unref (manager->priv->connection);
                manager->priv->connection = NULL;
        }


        g_clear_pointer (&manager->priv->introspection_data, g_dbus_node_info_unref);
        status_icon_stop (manager);

        log_open ();
        log_msg ("STOPPING XRANDR PLUGIN\n------------------------------------------------------------\n");
        log_close ();
}

static void
msd_xrandr_manager_class_init (MsdXrandrManagerClass *klass)
{
        GObjectClass *object_class = G_OBJECT_CLASS (klass);

        object_class->finalize = msd_xrandr_manager_finalize;
}

static guint
get_keycode_for_keysym_name (const char *name)
{
        Display *dpy;
        guint keyval;

        dpy = GDK_DISPLAY_XDISPLAY (gdk_display_get_default ());

        keyval = gdk_keyval_from_name (name);
        return XKeysymToKeycode (dpy, keyval);
}

static void
msd_xrandr_manager_init (MsdXrandrManager *manager)
{
        manager->priv = msd_xrandr_manager_get_instance_private (manager);

        manager->priv->switch_video_mode_keycode = get_keycode_for_keysym_name (VIDEO_KEYSYM);
        manager->priv->rotate_windows_keycode = get_keycode_for_keysym_name (ROTATE_KEYSYM);

        manager->priv->current_fn_f7_config = -1;
        manager->priv->fn_f7_configs = NULL;
}

static void
msd_xrandr_manager_finalize (GObject *object)
{
        MsdXrandrManager *xrandr_manager;

        g_return_if_fail (object != NULL);
        g_return_if_fail (MSD_IS_XRANDR_MANAGER (object));

        xrandr_manager = MSD_XRANDR_MANAGER (object);

        g_return_if_fail (xrandr_manager->priv != NULL);

        G_OBJECT_CLASS (msd_xrandr_manager_parent_class)->finalize (object);
}

static void
handle_method_call (GDBusConnection       *connection,
                    const gchar           *sender,
                    const gchar           *object_path,
                    const gchar           *interface_name,
                    const gchar           *method_name,
                    GVariant              *parameters,
                    GDBusMethodInvocation *invocation,
                    gpointer               user_data)
{
        MsdXrandrManager *manager = (MsdXrandrManager *) user_data;
        g_autoptr (GError) error = NULL;

        g_debug ("Calling method '%s' for xrandr", method_name);

        if (g_strcmp0 (method_name, "ApplyConfiguration") == 0) {
                msd_xrandr_manager_apply_configuration(manager, &error);
                if (error != NULL)
                        g_dbus_method_invocation_return_gerror (invocation, error);
                else
                        g_dbus_method_invocation_return_value (invocation, NULL);
        }
}

static void
handle_method_call2 (GDBusConnection       *connection,
                     const gchar           *sender,
                     const gchar           *object_path,
                     const gchar           *interface_name,
                     const gchar           *method_name,
                     GVariant              *parameters,
                     GDBusMethodInvocation *invocation,
                     gpointer               user_data)
{
        MsdXrandrManager *manager = (MsdXrandrManager *) user_data;
        g_autoptr (GError) error = NULL;

        g_debug ("Calling method '%s' for xrandr", method_name);

        if (g_strcmp0 (method_name, "ApplyConfiguration") == 0) {
                gint64 parent_window_id;
                gint64 timestamp;
                g_variant_get (parameters, "(xx)", &parent_window_id, &timestamp);
                msd_xrandr_manager_2_apply_configuration (manager, parent_window_id, timestamp, &error);
                if (error != NULL)
                        g_dbus_method_invocation_return_gerror (invocation, error);
                else
                        g_dbus_method_invocation_return_value (invocation, NULL);
        }
}

static const GDBusInterfaceVTable interface_vtable =
{
        .method_call = handle_method_call,
};

static const GDBusInterfaceVTable interface_vtable2 =
{
        .method_call = handle_method_call2,
};

static void
on_bus_gotten (GObject          *source_object,
               GAsyncResult     *res,
               MsdXrandrManager *manager)
{
        GDBusConnection *connection;
        GError *error = NULL;

        connection = g_bus_get_finish (res, &error);
        if (connection == NULL) {
                if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
                        g_warning ("Could not get session bus: %s", error->message);
                g_error_free (error);
                return;
        }
        manager->priv->connection = connection;

        g_dbus_connection_register_object (connection,
                                           MSD_XRANDR_DBUS_PATH,
                                           manager->priv->introspection_data->interfaces[0],
                                           &interface_vtable,
                                           manager,
                                           NULL,
                                           NULL);
        g_dbus_connection_register_object (connection,
                                           MSD_XRANDR_DBUS_PATH,
                                           manager->priv->introspection_data->interfaces[1],
                                           &interface_vtable2,
                                           manager,
                                           NULL,
                                           NULL);

        manager->priv->owner_id = g_bus_own_name_on_connection (manager->priv->connection,
                                                                MSD_DBUS_NAME,
                                                                G_BUS_NAME_OWNER_FLAGS_ALLOW_REPLACEMENT,
                                                                NULL, NULL, NULL, NULL);
}

static void
register_manager_dbus (MsdXrandrManager *manager)
{
        manager->priv->introspection_data = g_dbus_node_info_new_for_xml (introspection_xml, NULL);
        manager->priv->bus_cancellable = g_cancellable_new ();
        g_bus_get (G_BUS_TYPE_SESSION,
                   manager->priv->bus_cancellable,
                   (GAsyncReadyCallback) on_bus_gotten,
                   manager);
}

MsdXrandrManager *
msd_xrandr_manager_new (void)
{
        if (manager_object != NULL) {
                g_object_ref (manager_object);
        } else {
                manager_object = g_object_new (MSD_TYPE_XRANDR_MANAGER, NULL);
                g_object_add_weak_pointer (manager_object,
                                           (gpointer *) &manager_object);

                register_manager_dbus (manager_object);
        }

        return MSD_XRANDR_MANAGER (manager_object);
}
