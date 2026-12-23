/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2001 Udaltsoft
 *
 * Written by Sergey V. Oudaltsov <svu@users.sourceforge.net>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 */

#include "config.h"

#include <string.h>
#include <time.h>

#include <glib/gi18n.h>
#include <gdk/gdk.h>
#include <gdk/x11/gdkx.h>
#include <gtk/gtk.h>
#include <gio/gio.h>

#include <libnexaris-kbd/nexariskbd-status.h>
#include <libnexaris-kbd/nexariskbd-status-icon.h>
#include <libnexaris-kbd/nexariskbd-keyboard-drawing.h>
#include <libnexaris-kbd/nexariskbd-desktop-config.h>
#include <libnexaris-kbd/nexariskbd-keyboard-config.h>
#include <libnexaris-kbd/nexariskbd-util.h>

#include "msd-keyboard-xkb.h"
#include "delayed-dialog.h"
#include "nexaris-settings-profile.h"

#define GTK_RESPONSE_PRINT 2

#define NexarisKBD_DESKTOP_SCHEMA "org.nexaris.peripherals-keyboard-xkb.general"
#define NexarisKBD_KBD_SCHEMA "org.nexaris.peripherals-keyboard-xkb.kbd"

#define KNOWN_FILES_KEY "known-file-list"
#define DISABLE_INDICATOR_KEY "disable-indicator"
#define DUPLICATE_LEDS_KEY "duplicate-leds"

static MsdKeyboardManager* manager = NULL;

static GSettings* settings_desktop;
static GSettings* settings_kbd;

static XklEngine* xkl_engine;
static XklConfigRegistry* xkl_registry = NULL;

static NexariskbdDesktopConfig current_desktop_config;
static NexariskbdKeyboardConfig current_kbd_config;

/* never terminated */
static NexariskbdKeyboardConfig initial_sys_kbd_config;

static gboolean inited_ok = FALSE;

static PostActivationCallback pa_callback = NULL;
static void *pa_callback_user_data = NULL;

static NexariskbdStatus* icon = NULL;

static GHashTable* preview_dialogs = NULL;

static Atom caps_lock;
static Atom num_lock;
static Atom scroll_lock;

static NexariskbdStatusIcon* indicator_icons[3];
static const gchar* indicator_on_icon_names[] = {
	"kbd-scrolllock-on",
	"kbd-numlock-on",
	"kbd-capslock-on"
};

static const gchar* indicator_off_icon_names[] = {
	"kbd-scrolllock-off",
	"kbd-numlock-off",
	"kbd-capslock-off"
};

static void
g_strv_behead (gchar **arr)
{
	if (arr == NULL || *arr == NULL)
		return;

	g_free (*arr);
	memmove (arr, arr + 1, g_strv_length (arr) * sizeof (gchar *));
}

static void
activation_error (void)
{
	char const *vendor = ServerVendor (GDK_DISPLAY_XDISPLAY (gdk_display_get_default ()));
	int release = VendorRelease (GDK_DISPLAY_XDISPLAY (gdk_display_get_default ()));
	GtkWidget *dialog;

	/* VNC viewers will not work, do not barrage them with warnings */
	if (NULL != vendor && NULL != strstr (vendor, "VNC"))
		return;

	dialog = gtk_message_dialog_new_with_markup (NULL,
						     0,
						     GTK_MESSAGE_ERROR,
						     GTK_BUTTONS_CLOSE,
						     _
						     ("Error activating XKB configuration.\n"
						      "It can happen under various circumstances:\n"
						      " • a bug in libxklavier library\n"
						      " • a bug in X server (xkbcomp, xmodmap utilities)\n"
						      " • X server with incompatible libxkbfile implementation\n\n"
						      "X server version data:\n%s\n%d\n"
						      "If you report this situation as a bug, please include:\n"
						      " • The result of <b>%s</b>\n"
						      " • The result of <b>%s</b>"),
						     vendor,
						     release,
						     "xprop -root | grep XKB",
						     "gsettings list-keys org.nexaris.peripherals-keyboard-xkb.kbd");
	g_signal_connect (dialog, "response",
			  G_CALLBACK (gtk_window_destroy), NULL);
	msd_delayed_show_dialog (dialog);
}

static void
apply_desktop_settings (void)
{
	gboolean show_leds;
	int i;
	if (!inited_ok)
		return;

	msd_keyboard_manager_apply_settings (manager);
	nexariskbd_desktop_config_load_from_gsettings (&current_desktop_config);
	/* again, probably it would be nice to compare things
	   before activating them */
	nexariskbd_desktop_config_activate (&current_desktop_config);

	show_leds = g_settings_get_boolean (settings_desktop, DUPLICATE_LEDS_KEY);
	for (i = G_N_ELEMENTS (indicator_icons); --i >= 0;) {
		nexariskbd_status_icon_set_visible (indicator_icons[i],
						  show_leds);
	}
}

static void
apply_desktop_settings_cb (GSettings *settings G_GNUC_UNUSED,
                           gchar     *key G_GNUC_UNUSED,
                           gpointer   user_data G_GNUC_UNUSED)
{
    apply_desktop_settings ();
}

static void
popup_menu_launch_capplet (void)
{
	GAppInfo *info;
	GdkAppLaunchContext *context;
	GError *error = NULL;

	info = g_app_info_create_from_commandline ("nexaris-keyboard-properties", NULL, 0, &error);

	if (info != NULL) {
		context = gdk_display_get_app_launch_context (gdk_display_get_default ());
		g_app_info_launch (info, NULL,
				   G_APP_LAUNCH_CONTEXT (context), &error);

		g_object_unref (info);
		g_object_unref (context);
	}

	if (error != NULL) {
		g_warning
		    ("Could not execute keyboard properties capplet: [%s]\n",
		     error->message);
		g_error_free (error);
	}
}

static void
show_layout_destroy (GtkWidget *dialog G_GNUC_UNUSED,
                     gint       group)
{
	g_hash_table_remove (preview_dialogs, GINT_TO_POINTER (group));
}

static void
popup_menu_show_layout (void)
{
	GtkWidget *dialog;
	XklEngine *engine = xkl_engine_get_instance (GDK_DISPLAY_XDISPLAY(gdk_display_get_default()));
	XklState *xkl_state = xkl_engine_get_current_state (engine);
	gpointer p = g_hash_table_lookup (preview_dialogs,
					  GINT_TO_POINTER
					  (xkl_state->group));
	gchar **group_names = nexariskbd_status_get_group_names ();

	if (xkl_state->group < 0
	    || xkl_state->group >= g_strv_length (group_names)) {
		return;
	}

	if (p != NULL) {
		/* existing window */
		gtk_window_present (GTK_WINDOW (p));
		return;
	}

	dialog =
	    nexariskbd_keyboard_drawing_new_dialog (xkl_state->group,
					      group_names
					      [xkl_state->group]);
	g_signal_connect (dialog, "destroy",
			  G_CALLBACK (show_layout_destroy),
			  GINT_TO_POINTER (xkl_state->group));
	g_hash_table_insert (preview_dialogs,
			     GINT_TO_POINTER (xkl_state->group), dialog);
}

static void
popup_menu_set_group_action (const char *action, gpointer data)
{
	gint group_number = atoi (action);
	NexariskbdStatusIcon *icon G_GNUC_UNUSED = data;
	XklEngine *engine = nexariskbd_status_get_xkl_engine ();
	XklState st;
	Window cur;

	st.group = group_number;
	xkl_engine_allow_one_switch_to_secondary_group (engine);
	cur = xkl_engine_get_current_window (engine);
	if (cur != (Window) NULL) {
		xkl_debug (150, "Enforcing the state %d for window %lx\n",
			   st.group, cur);
		xkl_engine_save_state (engine,
				       xkl_engine_get_current_window
				       (engine), &st);
/*    XSetInputFocus(GDK_DISPLAY_XDISPLAY(gdk_display_get_default()), cur, RevertToNone, CurrentTime );*/
	} else {
		xkl_debug (150,
			   "??? Enforcing the state %d for unknown window\n",
			   st.group);
		/* strange situation - bad things can happen */
	}
	xkl_engine_lock_group (engine, st.group);
}

static void
menu_item_activated_cb (NexariskbdStatusIcon *status_icon,
                        const char       *action,
                        gpointer          data G_GNUC_UNUSED)
{
	if (g_strcmp0 (action, "capplet") == 0) {
		popup_menu_launch_capplet ();
	} else if (g_strcmp0 (action, "show-layout") == 0) {
		popup_menu_show_layout ();
	} else if (g_str_has_prefix (action, "group:")) {
		popup_menu_set_group_action (action + 6, status_icon);
	}
}

static void
status_icon_popup_menu_cb (NexariskbdStatusIcon *status_icon,
                           guint              button G_GNUC_UNUSED,
                           guint              time G_GNUC_UNUSED,
                           gpointer            data G_GNUC_UNUSED)
{
	NexariskbdStatusIconMenu *menu = nexariskbd_status_icon_menu_new ();
	NexariskbdStatusIconMenuItem *layouts_item;
	NexariskbdStatusIconMenu *groups_menu;
	gchar **current_name = nexariskbd_status_get_group_names ();
	int i = 0;

	layouts_item = nexariskbd_status_icon_menu_append (menu, _("_Layouts"),
							NULL, NULL);
	groups_menu = nexariskbd_status_icon_menu_item_submenu (layouts_item);

	nexariskbd_status_icon_menu_append (menu, _("Keyboard _Preferences"),
					 NULL, "capplet");
	nexariskbd_status_icon_menu_append (menu, _("Show _Current Layout"),
					 NULL, "show-layout");

	for (i = 0; *current_name; i++, current_name++) {
		char *action = g_strdup_printf ("group:%d", i);
		gchar *image_file = nexariskbd_status_get_image_filename (i);
		const char *icon_name = NULL;

		if (image_file != NULL) {
			/* The flag icons are theme icons named after the layout;
			 * pass the layout name as the icon name when possible. */
			icon_name = strrchr (image_file, '/');
			if (icon_name != NULL)
				icon_name++;
			else
				icon_name = image_file;
			/* strip extension */
			{
				char *dot = strrchr ((char *) icon_name, '.');
				if (dot != NULL && dot != icon_name)
					((char *) icon_name)[dot - image_file] = '\0';
			}
			g_free (image_file);
		}

		nexariskbd_status_icon_menu_append (groups_menu, *current_name,
						 icon_name, action);
		g_free (action);
	}

	nexariskbd_status_icon_set_menu (status_icon, menu);
}

static void
show_hide_icon (void)
{
	if (g_strv_length (current_kbd_config.layouts_variants) > 1) {
		if (icon == NULL) {
			gboolean disable = g_settings_get_boolean (settings_desktop, DISABLE_INDICATOR_KEY);
			if (disable)
				return;

			xkl_debug (150, "Creating new icon\n");
			icon = nexariskbd_status_new ();
			g_signal_connect (nexariskbd_status_get_icon (icon),
					  "popup-menu",
					  G_CALLBACK
					  (status_icon_popup_menu_cb),
					  NULL);
			g_signal_connect (nexariskbd_status_get_icon (icon),
					  "menu-item-activated",
					  G_CALLBACK
					  (menu_item_activated_cb),
					  NULL);

		}
	} else {
		if (icon != NULL) {
			xkl_debug (150, "Destroying icon\n");
			g_object_unref (icon);
			icon = NULL;
		}
	}
}

static gboolean
try_activating_xkb_config_if_new (NexariskbdKeyboardConfig *
				  current_sys_kbd_config)
{
	/* Activate - only if different! */
	if (!nexariskbd_keyboard_config_equals
	    (&current_kbd_config, current_sys_kbd_config)) {
		if (nexariskbd_keyboard_config_activate (&current_kbd_config)) {
			if (pa_callback != NULL) {
				(*pa_callback) (pa_callback_user_data);
				return TRUE;
			}
		} else {
			return FALSE;
		}
	}
	return TRUE;
}

static gboolean
filter_xkb_config (void)
{
	XklConfigItem *item;
	gchar *lname;
	gchar *vname;
	gchar **lv;
	gboolean any_change = FALSE;

	xkl_debug (100, "Filtering configuration against the registry\n");
	if (!xkl_registry) {
		xkl_registry =
		    xkl_config_registry_get_instance (xkl_engine);
		/* load all materials, unconditionally! */
		if (!xkl_config_registry_load (xkl_registry, TRUE)) {
			g_object_unref (xkl_registry);
			xkl_registry = NULL;
			return FALSE;
		}
	}
	lv = current_kbd_config.layouts_variants;
	item = xkl_config_item_new ();
	while (*lv) {
		xkl_debug (100, "Checking [%s]\n", *lv);
		if (nexariskbd_keyboard_config_split_items (*lv, &lname, &vname)) {
			gboolean should_be_dropped = FALSE;
			g_snprintf (item->name, sizeof (item->name), "%s",
				    lname);
			if (!xkl_config_registry_find_layout
			    (xkl_registry, item)) {
				xkl_debug (100, "Bad layout [%s]\n",
					   lname);
				should_be_dropped = TRUE;
			} else if (vname) {
				g_snprintf (item->name,
					    sizeof (item->name), "%s",
					    vname);
				if (!xkl_config_registry_find_variant
				    (xkl_registry, lname, item)) {
					xkl_debug (100,
						   "Bad variant [%s(%s)]\n",
						   lname, vname);
					should_be_dropped = TRUE;
				}
			}
			if (should_be_dropped) {
				g_strv_behead (lv);
				any_change = TRUE;
				continue;
			}
		}
		lv++;
	}
	g_object_unref (item);
	return any_change;
}

static void
apply_xkb_settings (void)
{
	NexariskbdKeyboardConfig current_sys_kbd_config;

	if (!inited_ok)
		return;

	nexariskbd_keyboard_config_init (&current_sys_kbd_config, xkl_engine);

	nexariskbd_keyboard_config_load_from_gsettings (&current_kbd_config,
					      &initial_sys_kbd_config);

	nexariskbd_keyboard_config_load_from_x_current (&current_sys_kbd_config,
						  NULL);

	if (!try_activating_xkb_config_if_new (&current_sys_kbd_config)) {
		if (filter_xkb_config ()) {
			if (!try_activating_xkb_config_if_new
			    (&current_sys_kbd_config)) {
				g_warning
				    ("Could not activate the filtered XKB configuration");
				activation_error ();
			}
		} else {
			g_warning
			    ("Could not activate the XKB configuration");
			activation_error ();
		}
	} else
		xkl_debug (100,
			   "Actual KBD configuration was not changed: redundant notification\n");

	nexariskbd_keyboard_config_term (&current_sys_kbd_config);
	show_hide_icon ();
}

static void
apply_xkb_settings_cb (GSettings *settings G_GNUC_UNUSED,
                       gchar     *key G_GNUC_UNUSED,
                       gpointer   user_data G_GNUC_UNUSED)
{
    apply_xkb_settings ();
}

static void
msd_keyboard_xkb_analyze_sysconfig (void)
{
	if (!inited_ok)
		return;

	nexariskbd_keyboard_config_init (&initial_sys_kbd_config, xkl_engine);
	nexariskbd_keyboard_config_load_from_x_initial (&initial_sys_kbd_config,
						  NULL);
}

void
msd_keyboard_xkb_set_post_activation_callback (PostActivationCallback fun,
					       void *user_data)
{
	pa_callback = fun;
	pa_callback_user_data = user_data;
}

#ifdef GDK_WINDOWING_X11
static Display      *xkb_evt_display = NULL;
static GThread      *xkb_evt_thread = NULL;
static volatile gint xkb_evt_running = 0;

typedef struct {
	XEvent event;
} PendingXkbKeyEvent;

static gboolean
msd_keyboard_xkb_deliver (gpointer data)
{
	PendingXkbKeyEvent *pending = data;

	xkl_engine_filter_events (xkl_engine, &pending->event);
	g_free (pending);
	return G_SOURCE_REMOVE;
}

static gpointer
msd_keyboard_xkb_evt_thread (gpointer user_data G_GNUC_UNUSED)
{
	int fd = ConnectionNumber (xkb_evt_display);
	struct timeval tv;
	fd_set fds;

	while (g_atomic_int_get (&xkb_evt_running)) {
		FD_ZERO (&fds);
		FD_SET (fd, &fds);
		tv.tv_sec = 0;
		tv.tv_usec = 100 * 1000;
		if (select (fd + 1, &fds, NULL, NULL, &tv) <= 0)
			continue;
		while (XPending (xkb_evt_display) > 0) {
			XEvent xev;
			PendingXkbKeyEvent *pending;

			XNextEvent (xkb_evt_display, &xev);
			pending = g_new0 (PendingXkbKeyEvent, 1);
			pending->event = xev;
			g_main_context_invoke (NULL,
					       msd_keyboard_xkb_deliver,
					       pending);
		}
	}

	return NULL;
}
#endif /* GDK_WINDOWING_X11 */

/* When new Keyboard is plugged in - reload the settings */
static void
msd_keyboard_new_device (XklEngine * engine G_GNUC_UNUSED)
{
	apply_desktop_settings ();
	apply_xkb_settings ();
}

static void
msd_keyboard_update_indicator_icons (void)
{
	Bool state;
	int new_state, i;
	Display *display = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
	XkbGetNamedIndicator (display, caps_lock, NULL, &state,
			      NULL, NULL);
	new_state = state ? 1 : 0;
	XkbGetNamedIndicator (display, num_lock, NULL, &state, NULL, NULL);
	new_state <<= 1;
	new_state |= (state ? 1 : 0);
	XkbGetNamedIndicator (display, scroll_lock, NULL, &state,
			      NULL, NULL);
	new_state <<= 1;
	new_state |= (state ? 1 : 0);
	xkl_debug (160, "Indicators state: %d\n", new_state);

	for (i = G_N_ELEMENTS (indicator_icons); --i >= 0;) {
		nexariskbd_status_icon_set_from_icon_name (indicator_icons[i],
						    (new_state & (1 << i))
						    ?
						    indicator_on_icon_names
						    [i] :
						    indicator_off_icon_names
						    [i]);
	}
}

static void
msd_keyboard_state_changed (XklEngine           *engine G_GNUC_UNUSED,
                            XklEngineStateChange type,
                            gint                 new_group,
                            gboolean             restore)
{
	xkl_debug (160,
		   "State changed: type %d, new group: %d, restore: %d.\n",
		   type, new_group, restore);
	if (type == INDICATORS_CHANGED) {
		msd_keyboard_update_indicator_icons ();
	}
}

void
msd_keyboard_xkb_init (MsdKeyboardManager * kbd_manager)
{
	int i;
	Display *display = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
	nexaris_settings_profile_start (NULL);

	gtk_icon_theme_add_search_path (gtk_icon_theme_get_for_display
						 (gdk_display_get_default ()),
					 DATADIR G_DIR_SEPARATOR_S "icons");

	caps_lock = XInternAtom (display, "Caps Lock", False);
	num_lock = XInternAtom (display, "Num Lock", False);
	scroll_lock = XInternAtom (display, "Scroll Lock", False);

	for (i = G_N_ELEMENTS (indicator_icons); --i >= 0;) {
		indicator_icons[i] =
		    nexariskbd_status_icon_new_from_icon_name
		    (indicator_off_icon_names[i]);
	}

	msd_keyboard_update_indicator_icons ();

	manager = kbd_manager;
	nexaris_settings_profile_start ("xkl_engine_get_instance");
	xkl_engine = xkl_engine_get_instance (display);
	nexaris_settings_profile_end ("xkl_engine_get_instance");
	if (xkl_engine) {
		inited_ok = TRUE;

		settings_desktop = g_settings_new (NexarisKBD_DESKTOP_SCHEMA);
		settings_kbd = g_settings_new (NexarisKBD_KBD_SCHEMA);

		nexariskbd_desktop_config_init (&current_desktop_config,
		                             xkl_engine);
		nexariskbd_keyboard_config_init (&current_kbd_config,
		                              xkl_engine);

		xkl_engine_backup_names_prop (xkl_engine);
		msd_keyboard_xkb_analyze_sysconfig ();

		nexariskbd_desktop_config_start_listen (&current_desktop_config,
		                                     G_CALLBACK (apply_desktop_settings_cb),
		                                     NULL);

		nexariskbd_keyboard_config_start_listen (&current_kbd_config,
		                                      G_CALLBACK (apply_xkb_settings_cb),
		                                      NULL);

		g_signal_connect (settings_desktop, "changed",
		                  G_CALLBACK (apply_desktop_settings_cb), NULL);
		g_signal_connect (settings_kbd, "changed",
		                  G_CALLBACK (apply_xkb_settings_cb), NULL);

#ifdef GDK_WINDOWING_X11
		if (GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
			xkb_evt_display =
			    XOpenDisplay (DisplayString (display));
			if (xkb_evt_display != NULL) {
				Window xroot = XDefaultRootWindow (xkb_evt_display);
				XWindowAttributes atts;

				XGetWindowAttributes (xkb_evt_display, xroot, &atts);
				XSelectInput (xkb_evt_display, xroot,
					      atts.your_event_mask |
					      KeyPressMask | KeyReleaseMask |
					      FocusChangeMask |
					      EnterWindowMask | LeaveWindowMask);
				g_atomic_int_set (&xkb_evt_running, TRUE);
				xkb_evt_thread =
				    g_thread_new ("msd-keyboard-xkb-events",
						  msd_keyboard_xkb_evt_thread,
						  NULL);
			}
		}
#endif

		if (xkl_engine_get_features (xkl_engine) &
		    XKLF_DEVICE_DISCOVERY)
			g_signal_connect (xkl_engine, "X-new-device",
					  G_CALLBACK
					  (msd_keyboard_new_device), NULL);
		g_signal_connect (xkl_engine, "X-state-changed",
				  G_CALLBACK
				  (msd_keyboard_state_changed), NULL);

		nexaris_settings_profile_start ("xkl_engine_start_listen");
		xkl_engine_start_listen (xkl_engine,
					 XKLL_MANAGE_LAYOUTS |
					 XKLL_MANAGE_WINDOW_STATES);
		nexaris_settings_profile_end ("xkl_engine_start_listen");

		nexaris_settings_profile_start ("apply_desktop_settings");
		apply_desktop_settings ();
		nexaris_settings_profile_end ("apply_desktop_settings");
		nexaris_settings_profile_start ("apply_xkb_settings");
		apply_xkb_settings ();
		nexaris_settings_profile_end ("apply_xkb_settings");
	}
	preview_dialogs = g_hash_table_new (g_direct_hash, g_direct_equal);

	nexaris_settings_profile_end (NULL);
}

void
msd_keyboard_xkb_shutdown (void)
{
	int i;

	pa_callback = NULL;
	pa_callback_user_data = NULL;
	manager = NULL;

	for (i = G_N_ELEMENTS (indicator_icons); --i >= 0;) {
		g_object_unref (G_OBJECT (indicator_icons[i]));
		indicator_icons[i] = NULL;
	}

	g_hash_table_destroy (preview_dialogs);

	if (!inited_ok)
		return;

	xkl_engine_stop_listen (xkl_engine,
				XKLL_MANAGE_LAYOUTS |
				XKLL_MANAGE_WINDOW_STATES);

#ifdef GDK_WINDOWING_X11
	if (xkb_evt_thread != NULL) {
		g_atomic_int_set (&xkb_evt_running, FALSE);
		g_thread_join (xkb_evt_thread);
		xkb_evt_thread = NULL;
	}
	if (xkb_evt_display != NULL) {
		XCloseDisplay (xkb_evt_display);
		xkb_evt_display = NULL;
	}
#endif

	if (settings_desktop != NULL) {
		g_object_unref (settings_desktop);
	}

	if (settings_kbd != NULL) {
		g_object_unref (settings_kbd);
	}

	if (xkl_registry) {
		g_object_unref (xkl_registry);
	}

	g_object_unref (xkl_engine);

	xkl_engine = NULL;
	inited_ok = FALSE;
}
