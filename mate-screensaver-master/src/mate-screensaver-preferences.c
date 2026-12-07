/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2004-2006 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2012-2021 MATE Developers
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * Authors: William Jon McCann <mccann@jhu.edu>
 *          Rodrigo Moya <rodrigo@novell.com>
 *
 */

#include "config.h"

#define _GNU_SOURCE
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>          /* For uid_t, gid_t */

#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include <gio/gio.h>

#define MATE_DESKTOP_USE_UNSTABLE_API
#include <libmate-desktop/mate-desktop-utils.h>
#include <libmate-desktop/mate-desktop-thumbnail.h>

#include "gs-debug.h"

#include "copy-theme-dialog.h"

#include "gs-theme-manager.h"
#include "gs-job.h"
#include "gs-prefs.h" /* for GS_MODE enum */

#define LOCKDOWN_SETTINGS_SCHEMA "org.mate.lockdown"
#define KEY_LOCK_DISABLE "disable-lock-screen"

#define SESSION_SETTINGS_SCHEMA "org.mate.session"
#define KEY_IDLE_DELAY "idle-delay"

#define GSETTINGS_SCHEMA "org.mate.screensaver"
#define KEY_LOCK "lock-enabled"
#define KEY_IDLE_ACTIVATION_ENABLED "idle-activation-enabled"
#define KEY_MODE "mode"
#define KEY_LOCK_DELAY "lock-delay"
#define KEY_CYCLE_DELAY "cycle-delay"
#define KEY_THEMES "themes"

#define GPM_COMMAND "mate-power-preferences"

static GtkBuilder     *builder = NULL;
static GSThemeManager *theme_manager = NULL;
static GSJob          *job = NULL;
static GSettings      *screensaver_settings = NULL;
static GSettings      *session_settings = NULL;
static GSettings      *lockdown_settings = NULL;

static gdouble
config_get_activate_delay (gboolean *is_writable)
{
	gint delay;

	if (is_writable)
	{
		*is_writable = g_settings_is_writable (session_settings,
		               KEY_IDLE_DELAY);
	}

	if ((delay = g_settings_get_int (session_settings, KEY_IDLE_DELAY)) < 1)
	{
		return 1.0;
	}

	return (gdouble) delay;
}

static void
config_set_activate_delay (gint32 timeout)
{
	g_settings_set_int (session_settings, KEY_IDLE_DELAY, timeout);
}

static gdouble
config_get_lock_delay (gboolean *is_writable)
{
	gint delay;

	if (is_writable)
	{
		*is_writable = g_settings_is_writable (screensaver_settings,
		               KEY_LOCK_DELAY);
	}

	if ((delay = g_settings_get_int (screensaver_settings, KEY_LOCK_DELAY)) < 1)
	{
		return 0.0;
	}

	return (gdouble) delay;
}

static void
config_set_lock_delay (gint32 timeout)
{
	g_settings_set_int (screensaver_settings, KEY_LOCK_DELAY, timeout);
}

static int
config_get_mode (gboolean *is_writable)
{
	int mode;

	if (is_writable)
	{
		*is_writable = g_settings_is_writable (screensaver_settings,
		               KEY_MODE);
	}

	mode = g_settings_get_enum (screensaver_settings, KEY_MODE);

	return mode;
}

static void
config_set_mode (int mode)
{
	g_settings_set_enum (screensaver_settings, KEY_MODE, mode);
}

static char *
config_get_theme (gboolean *is_writable)
{
	char *name;
	int   mode;

	if (is_writable)
	{
		gboolean can_write_theme;
		gboolean can_write_mode;

		can_write_theme = g_settings_is_writable (screensaver_settings,
		                                          KEY_THEMES);
		can_write_mode = g_settings_is_writable (screensaver_settings,
		                                         KEY_MODE);
		*is_writable = can_write_theme && can_write_mode;
	}

	mode = config_get_mode (NULL);

	name = NULL;
	if (mode == GS_MODE_BLANK_ONLY)
	{
		name = g_strdup ("__blank-only");
	}
	else if (mode == GS_MODE_RANDOM)
	{
		name = g_strdup ("__random");
	}
	else
	{
		gchar **strv;
		strv = g_settings_get_strv (screensaver_settings,
	                                KEY_THEMES);
		if (strv != NULL) {
			name = g_strdup (strv[0]);
		}
		else
		{
			/* TODO: handle error */
			/* default to blank */
			name = g_strdup ("__blank-only");
		}

		g_strfreev (strv);
	}

	return name;
}

static gchar **
get_all_theme_ids (void)
{
	gchar **ids = NULL;
	GSList *entries;
	GSList *l;
        guint idx = 0;

	entries = gs_theme_manager_get_info_list (theme_manager);
        ids = g_new0 (gchar *, g_slist_length (entries) + 1);
	for (l = entries; l; l = l->next)
	{
		GSThemeInfo *info = l->data;

		ids[idx++] = g_strdup (gs_theme_info_get_id (info));
		gs_theme_info_unref (info);
	}
	g_slist_free (entries);

	return ids;
}

static void
config_set_theme (const char *theme_id)
{
	gchar **strv = NULL;
	int     mode;

	if (theme_id && strcmp (theme_id, "__blank-only") == 0)
	{
		mode = GS_MODE_BLANK_ONLY;
	}
	else if (theme_id && strcmp (theme_id, "__random") == 0)
	{
		mode = GS_MODE_RANDOM;

		/* set the themes key to contain all available screensavers */
		strv = get_all_theme_ids ();
	}
	else
	{
		mode = GS_MODE_SINGLE;
		strv = g_strsplit (theme_id, "%%%", 1);
	}

	config_set_mode (mode);

	g_settings_set_strv (screensaver_settings,
	                     KEY_THEMES,
	                     (const gchar * const*) strv);

	g_strfreev (strv);

}

static gboolean
config_get_enabled (gboolean *is_writable)
{
	int enabled;

	if (is_writable)
	{
		*is_writable = g_settings_is_writable (screensaver_settings,
		               KEY_IDLE_ACTIVATION_ENABLED);
	}

	enabled = g_settings_get_boolean (screensaver_settings, KEY_IDLE_ACTIVATION_ENABLED);

	return enabled;
}

static void
config_set_enabled (gboolean enabled)
{
	g_settings_set_boolean (screensaver_settings, KEY_IDLE_ACTIVATION_ENABLED, enabled);
}

static gboolean
config_get_lock (gboolean *is_writable)
{
	gboolean lock;

	if (is_writable)
	{
		*is_writable = g_settings_is_writable (screensaver_settings,
		               KEY_LOCK);
	}

	lock = g_settings_get_boolean (screensaver_settings, KEY_LOCK);

	return lock;
}

static gboolean
config_get_lock_disabled (void)
{
	return g_settings_get_boolean (lockdown_settings, KEY_LOCK_DISABLE);
}

static void
config_set_lock (gboolean lock)
{
	g_settings_set_boolean (screensaver_settings, KEY_LOCK, lock);
}

static void
job_set_theme (const char *theme)
{
	GSThemeInfo *info;
	const char  *command;

	command = NULL;

	info = gs_theme_manager_lookup_theme_info (theme_manager, theme);
	if (info != NULL)
	{
		command = gs_theme_info_get_exec (info);
	}

	gs_job_set_command (job, command);

	if (info != NULL)
	{
		gs_theme_info_unref (info);
	}
}

static void
preview_on_snapshot (GtkWidget   *widget,
                     GtkSnapshot *snapshot,
                     gpointer     data)
{
	if (job == NULL || !gs_job_is_running (job))
	{
		GdkRGBA         black = { 0.0, 0.0, 0.0, 1.0 };
		graphene_rect_t bounds;

		bounds = GRAPHENE_RECT_INIT (0, 0,
		                             gtk_widget_get_width (widget),
		                             gtk_widget_get_height (widget));
		gtk_snapshot_append_color (snapshot, &black, &bounds);
	}
}

static void
preview_set_theme (GtkWidget  *widget,
                   const char *theme,
                   const char *name)
{
	GtkWidget *label;
	char      *markup;

	if (job != NULL)
	{
		gs_job_stop (job);
	}

	gtk_widget_queue_draw (widget);

	label = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_theme_label"));
	markup = g_markup_printf_escaped ("<i>%s</i>", name);
	gtk_label_set_markup (GTK_LABEL (label), markup);
	g_free (markup);

	if ((theme && strcmp (theme, "__blank-only") == 0))
	{

	}
	else if (theme && strcmp (theme, "__random") == 0)
	{
		gchar **themes;

		themes = get_all_theme_ids ();
		if (themes != NULL)
		{
			gint32  i;

			i = g_random_int_range (0, g_strv_length (themes));
                        job_set_theme (themes[i]);
                        g_strfreev (themes);

			gs_job_start (job);
		}
	}
	else
	{
		job_set_theme (theme);
		gs_job_start (job);
	}
}

static void
help_display (void)
{
	GError *error;

	error = NULL;
	gtk_show_uri_on_window (NULL,
                                "help:mate-user-guide/prefs-screensaver",
                                GDK_CURRENT_TIME,
                                &error);

	if (error != NULL)
	{
		GtkWidget *d;

		d = gtk_message_dialog_new (NULL,
		                            GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
		                            GTK_MESSAGE_ERROR, GTK_BUTTONS_OK,
		                            "%s", error->message);
		gtk_dialog_run (GTK_DIALOG (d));
		gtk_widget_destroy (d);
		g_error_free (error);
	}

}

static void
activate_delay_value_changed_cb (GtkRange *range,
                                 gpointer  user_data)
{
	gdouble value;

	value = gtk_range_get_value (range);
	config_set_activate_delay ((gint32)value);
}

static void
lock_delay_value_changed_cb (GtkRange *range,
                             gpointer  user_data)
{
	gdouble value;

	value = gtk_range_get_value (range);
	config_set_lock_delay ((gint32)value);
}

static void
dialog_button_clicked_cb (GtkButton *button,
                          gpointer   response_id)
{
	GtkWidget *dialog;

	dialog = GTK_WIDGET (gtk_builder_get_object (builder, "prefs_dialog"));
	gtk_dialog_response (GTK_DIALOG (dialog), GPOINTER_TO_INT (response_id));
}

static void
response_cb (GtkWidget *widget,
             int        response_id)
{

	if (response_id == GTK_RESPONSE_HELP)
	{
		help_display ();
	}
	else if (response_id == GTK_RESPONSE_REJECT)
	{
		GError  *error;
		gboolean res;

		error = NULL;

		res = mate_gdk_spawn_command_line_on_screen (gdk_screen_get_default (),
		                                        GPM_COMMAND,
		                                        &error);
		if (! res)
		{
			g_warning ("Unable to start power management preferences: %s", error->message);
			g_error_free (error);
		}
	}
	else
	{
		gtk_widget_destroy (widget);
		gtk_main_quit ();
	}
}

static GSList *
get_theme_info_list (void)
{
	return gs_theme_manager_get_info_list (theme_manager);
}

static int
compare_theme_names (char *name_a,
                     char *name_b,
                     char *id_a,
                     char *id_b)
{

	if (id_a == NULL)
	{
		return 1;
	}
	else if (id_b == NULL)
	{
		return -1;
	}

	if (strcmp (id_a, "__blank-only") == 0)
	{
		return -1;
	}
	else if (strcmp (id_b, "__blank-only") == 0)
	{
		return 1;
	}
	else if (strcmp (id_a, "__random") == 0)
	{
		return -1;
	}
	else if (strcmp (id_b, "__random") == 0)
	{
		return 1;
	}
	else if (strcmp (id_a, "__separator") == 0)
	{
		return -1;
	}
	else if (strcmp (id_b, "__separator") == 0)
	{
		return 1;
	}

	if (name_a == NULL)
	{
		return 1;
	}
	else if (name_b == NULL)
	{
		return -1;
	}

	return g_utf8_collate (name_a, name_b);
}

typedef struct
{
	char *name;
	char *id;
} SaverEntry;

static int
compare_saver_entries (gconstpointer a,
                       gconstpointer b)
{
	const SaverEntry *ea = (const SaverEntry *) a;
	const SaverEntry *eb = (const SaverEntry *) b;

	return compare_theme_names (ea->name, eb->name, ea->id, eb->id);
}

static GtkWidget *
saver_row_new (const char *name,
               const char *id)
{
	GtkWidget *row;

	row = gtk_list_box_row_new ();

	if (id != NULL && strcmp (id, "__separator") == 0)
	{
		GtkWidget *separator;

		separator = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
		gtk_widget_set_margin_top (separator, 6);
		gtk_widget_set_margin_bottom (separator, 6);
		gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), separator);
		gtk_list_box_row_set_selectable (GTK_LIST_BOX_ROW (row), FALSE);
		return row;
	}

	{
		GtkWidget *label = gtk_label_new (name != NULL ? name : "");

		gtk_label_set_xalign (GTK_LABEL (label), 0.0);
		gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
		gtk_widget_set_margin_start (label, 10);
		gtk_widget_set_margin_end (label, 10);
		gtk_widget_set_margin_top (label, 4);
		gtk_widget_set_margin_bottom (label, 4);
		gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), label);
	}

	if (id != NULL)
	{
		g_object_set_data_full (G_OBJECT (row), "saver-id",
		                        g_strdup (id), g_free);
		g_object_set_data_full (G_OBJECT (row), "saver-name",
		                        name != NULL ? g_strdup (name) : NULL,
		                        g_free);
	}
	else
	{
		gtk_list_box_row_set_selectable (GTK_LIST_BOX_ROW (row), FALSE);
	}

	return row;
}

static void
populate_listbox (GtkWidget *list)
{
	GSList  *themes = NULL;
	GSList  *l;
	GList   *entries = NULL;
	GList   *le;

	gtk_list_box_insert (GTK_LIST_BOX (list),
	                     saver_row_new (_("Blank screen"), "__blank-only"),
	                     -1);
	gtk_list_box_insert (GTK_LIST_BOX (list),
	                     saver_row_new (_("Random"), "__random"),
	                     -1);
	gtk_list_box_insert (GTK_LIST_BOX (list),
	                     saver_row_new (NULL, "__separator"),
	                     -1);

	themes = get_theme_info_list ();

	for (l = themes; l; l = l->next)
	{
		GSThemeInfo *info = l->data;
		SaverEntry   *entry;

		if (info == NULL)
		{
			continue;
		}

		entry = g_new0 (SaverEntry, 1);
		entry->name = g_strdup (gs_theme_info_get_name (info));
		entry->id = g_strdup (gs_theme_info_get_id (info));
		entries = g_list_prepend (entries, entry);

		gs_theme_info_unref (info);
	}

	g_slist_free (themes);

	entries = g_list_sort (entries, compare_saver_entries);

	for (le = entries; le != NULL; le = le->next)
	{
		SaverEntry *entry = le->data;

		gtk_list_box_insert (GTK_LIST_BOX (list),
		                     saver_row_new (entry->name, entry->id),
		                     -1);
		g_free (entry->name);
		g_free (entry->id);
		g_free (entry);
	}

	g_list_free (entries);
}

static void
listbox_row_selected_cb (GtkListBox    *box,
                         GtkListBoxRow *row,
                         gpointer       user_data)
{
	const char *id;
	const char *name;

	if (row == NULL)
	{
		return;
	}

	id = g_object_get_data (G_OBJECT (row), "saver-id");
	if (id == NULL)
	{
		return;
	}

	name = g_object_get_data (G_OBJECT (row), "saver-name");

	preview_set_theme ((GtkWidget *) user_data, id,
	                   name != NULL ? name : "");
	config_set_theme (id);
}

static void
listbox_select_adjacent (GtkWidget *list, int delta)
{
	GtkListBox    *box = GTK_LIST_BOX (list);
	GtkListBoxRow *row;
	int            count = 0;
	int            i;

	while (gtk_list_box_get_row_at_index (box, count) != NULL)
	{
		count++;
	}

	row = gtk_list_box_get_selected_row (box);
	i = row != NULL ? gtk_list_box_row_get_index (row) + delta
	                : (delta > 0 ? 0 : count - 1);

	for (; i >= 0 && i < count; i += delta)
	{
		GtkListBoxRow *candidate;

		candidate = gtk_list_box_get_row_at_index (box, i);
		if (candidate != NULL &&
		    gtk_list_box_row_get_selectable (candidate))
		{
			gtk_list_box_select_row (box, candidate);
			return;
		}
	}
}

static void
setup_listbox (GtkWidget *list,
               GtkWidget *preview)
{
	populate_listbox (list);

	g_signal_connect (list, "row-selected",
	                  G_CALLBACK (listbox_row_selected_cb),
	                  preview);
}

static void
setup_listbox_selection (GtkWidget *list)
{
	char          *theme;
	gboolean       is_writable;
	GtkListBoxRow *match = NULL;
	guint          i;

	theme = config_get_theme (&is_writable);

	if (! is_writable)
	{
		gtk_widget_set_sensitive (list, FALSE);
	}

	if (theme != NULL)
	{
		for (i = 0; ; i++)
		{
			GtkListBoxRow *row;
			const char    *id;

			row = gtk_list_box_get_row_at_index (GTK_LIST_BOX (list), i);
			if (row == NULL)
			{
				break;
			}

			id = g_object_get_data (G_OBJECT (row), "saver-id");
			if (id != NULL && strcmp (id, theme) == 0)
			{
				match = row;
				break;
			}
		}
	}

	gtk_list_box_select_row (GTK_LIST_BOX (list), match);

	g_free (theme);
}

static void
reload_listbox (void)
{
	GtkWidget     *listbox;
	GtkListBoxRow *row;

	listbox = GTK_WIDGET (gtk_builder_get_object (builder, "savers_treeview"));

	while ((row = gtk_list_box_get_row_at_index (GTK_LIST_BOX (listbox), 0)) != NULL)
	{
		gtk_list_box_remove (GTK_LIST_BOX (listbox), GTK_WIDGET (row));
	}

	populate_listbox (listbox);
	setup_listbox_selection (listbox);
}

static void
theme_copy_complete_cb (GtkWidget *dialog, gpointer user_data)
{
	reload_listbox ();
	gtk_widget_destroy (dialog);
}

static void
theme_installer_run (GtkWidget *prefs_dialog, GList *files)
{
	GtkWidget *copy_dialog;

	copy_dialog = copy_theme_dialog_new (files);
	g_list_free_full (files, g_object_unref);

	gtk_window_set_transient_for (GTK_WINDOW (copy_dialog),
	                              GTK_WINDOW (prefs_dialog));
	gtk_window_set_icon_name (GTK_WINDOW (copy_dialog),
	                          "preferences-desktop-screensaver");

	g_signal_connect (copy_dialog, "complete",
	                  G_CALLBACK (theme_copy_complete_cb), NULL);

	copy_theme_dialog_begin (COPY_THEME_DIALOG (copy_dialog));
}

static gboolean
drag_drop_cb (GtkDropTarget *target,
              const GValue  *value,
              double         x,
              double         y,
              gpointer       data)
{
	GdkFileList *file_list;
	GSList     *files;
	GSList     *f;
	GList      *refs = NULL;
	GtkWidget  *prefs_dialog;

	if (!G_VALUE_HOLDS_BOXED (value))
	{
		return FALSE;
	}

	file_list = g_value_get_boxed (value);
	if (file_list == NULL)
	{
		return FALSE;
	}

	files = gdk_file_list_get_files (file_list);
	for (f = files; f != NULL; f = f->next)
	{
		refs = g_list_prepend (refs, g_object_ref (f->data));
	}
	refs = g_list_reverse (refs);

	if (refs == NULL)
	{
		return FALSE;
	}

	prefs_dialog = GTK_WIDGET (gtk_builder_get_object (builder, "prefs_dialog"));
	theme_installer_run (prefs_dialog, refs);

	return TRUE;
}


/* Adapted from totem_time_to_string_text */
static char *
time_to_string_text (long time)
{
	char  *secs, *mins, *hours, *string;
	int    sec, min, hour;

	sec = time % 60;
	time = time - sec;
	min = (time % (60 * 60)) / 60;
	time = time - (min * 60);
	hour = time / (60 * 60);

	hours = g_strdup_printf (ngettext ("%d hour",
	                                   "%d hours", hour), hour);

	mins = g_strdup_printf (ngettext ("%d minute",
	                                  "%d minutes", min), min);

	secs = g_strdup_printf (ngettext ("%d second",
	                                  "%d seconds", sec), sec);

	if (hour > 0)
	{
		if (sec > 0)
			/* hour:minutes:seconds */
			string = g_strdup_printf (_("%s %s %s"), hours, mins, secs);
		else if (min > 0)
			/* hour:minutes */
			string = g_strdup_printf (_("%s %s"), hours, mins);
		else
			/* hour */
			string = g_strdup_printf (_("%s"), hours);
	}
	else if (min > 0)
	{
		if (sec > 0)
		{
			/* minutes:seconds */
			string = g_strdup_printf (_("%s %s"), mins, secs);
		}
		else
		{
			/* minutes */
			string = g_strdup_printf (_("%s"), mins);
		}
	}
	else
	{
		/* seconds */
		string = g_strdup_printf (_("%s"), secs);
	}

	g_free (hours);
	g_free (mins);
	g_free (secs);

	return string;
}

static char *
format_value_callback_time (GtkScale *scale,
                            gdouble   value)
{
	gchar *time_str, *big_time_str;
	GtkAdjustment *adj;
	gdouble lower, range, delta;
	gint pad_size;

	/* get the value representation as a string */
	time_str = time_to_string_text ((long) (value * 60.0));

	/* Now, adjust the string so the representation for the bounds are the
	 * longest ones, and try and adjust the length as smoothly as possible.
	 * The issue here is that GTK is using the lower and upper value
	 * representations to compute the largest expected value's bounding box,
	 * so those need to be bigger than anything else we might represent,
	 * otherwise layout gets messed up (wraps and overflows).  To achieve this,
	 * we pad the values near each bound so its length is at least the same as
	 * the biggest actual value.  We cannot really do anything perfect here
	 * because what matters is the pango layout size for the largest value, but
	 * we don't have access to enough information to create one matching what
	 * GTK will actually use, and even so it'd be trial-and-error until the
	 * layout is big enough.  So the silly assumptions below are probably good
	 * enough. */
	adj = gtk_range_get_adjustment (GTK_RANGE (scale));
	lower = gtk_adjustment_get_lower (adj);
	range = gtk_adjustment_get_upper (adj) - lower;
	delta = range / 2 - (value - lower);
	/* the largest (character-wise) time string we expect */
	big_time_str = time_to_string_text (7199 /* 1:59:59 */);
	pad_size = ((g_utf8_strlen (big_time_str, -1) * (ABS (delta) / range)) -
	            g_utf8_strlen (time_str, -1));
	g_free (big_time_str);
	if (pad_size > 0)
	{
		/* pad string with EM SPACE (U+2003) */
		GString *padded = g_string_new (NULL);

		/* adjust pad side in RTL locales that aren't actually translated, as
		 * a properly translated one would have text drawn RTL already */
		if (gtk_widget_get_direction (GTK_WIDGET (scale)) == GTK_TEXT_DIR_RTL)
		{
			const gchar *msg_plural = "%d minutes";
			if (ngettext ("%d minute", msg_plural, 2) == msg_plural)
				delta *= -1;
		}

		if (delta < 0)
		{
			for (gint i = 0; i < pad_size; i++)
				g_string_append_unichar (padded, 0x2003);
			g_string_append (padded, time_str);
		}
		else
		{
			g_string_append (padded, time_str);
			for (gint i = 0; i < pad_size; i++)
				g_string_append_unichar (padded, 0x2003);
		}
		g_free (time_str);
		time_str = g_string_free (padded, FALSE);
	}

	return time_str;
}

static void
lock_checkbox_toggled (GtkToggleButton *button, gpointer user_data)
{
	config_set_lock (gtk_toggle_button_get_active (button));
}

static void
enabled_checkbox_toggled (GtkToggleButton *button, gpointer user_data)
{
	config_set_enabled (gtk_toggle_button_get_active (button));
}

static GtkFileDialog *picture_file_dialog = NULL;

static void
picture_filename_update_label (const char *path)
{
	GtkWidget *button;
	const char *label;

	button = GTK_WIDGET (gtk_builder_get_object (builder, "picture_filename"));
	label = (path != NULL && path[0] != '\0') ? path : _("(None)");
	gtk_button_set_label (GTK_BUTTON (button), label);
}

static void
picture_file_dialog_open_cb (GObject      *source,
                             GAsyncResult *result,
                             gpointer      user_data)
{
	GFile *file;

	file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source),
	                                    result, NULL);
	if (file != NULL)
	{
		char *path = g_file_get_path (file);

		if (path != NULL)
		{
			g_settings_set_string (screensaver_settings,
			                       "picture-filename", path);
			picture_filename_update_label (path);
			g_free (path);
		}

		g_object_unref (file);
	}
}

static void
picture_filename_clicked_cb (GtkButton *button,
                             gpointer   user_data)
{
	GtkWidget *prefs_dialog;

	if (picture_file_dialog == NULL)
	{
		GtkFileFilter *filter;

		picture_file_dialog = gtk_file_dialog_new ();
		gtk_file_dialog_set_title (picture_file_dialog,
		                           _("Select Background Image"));
		gtk_file_dialog_set_accept_label (picture_file_dialog, _("Open"));

		filter = GTK_FILE_FILTER (gtk_builder_get_object (builder,
		                                                "picture_filefilter"));
		gtk_file_dialog_set_default_filter (picture_file_dialog, filter);
	}

	prefs_dialog = GTK_WIDGET (gtk_builder_get_object (builder,
	                                                   "prefs_dialog"));
	gtk_file_dialog_open (picture_file_dialog,
	                      GTK_WINDOW (prefs_dialog),
	                      NULL,
	                      picture_file_dialog_open_cb,
	                      NULL);
}


static void
ui_disable_lock (gboolean disable)
{
	GtkWidget *widget;
	gboolean   is_writable;

	widget = GTK_WIDGET (gtk_builder_get_object (builder, "lock_checkbox"));
	config_get_lock (&is_writable);
	gtk_widget_set_sensitive (widget, is_writable && !disable);
	if (disable)
	{
		gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (widget), FALSE);
	}
}

static void
ui_set_lock (gboolean enabled)
{
	GtkWidget *widget;
	gboolean   active;
	gboolean   lock_disabled;

	widget = GTK_WIDGET (gtk_builder_get_object (builder, "lock_checkbox"));

	active = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (widget));
	if (active != enabled)
	{
		gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (widget), enabled);
	}
	lock_disabled = config_get_lock_disabled ();
	ui_disable_lock (lock_disabled);
}

static void
ui_set_enabled (gboolean enabled)
{
	GtkWidget *widget;
	gboolean   active;
	gboolean   is_writable;
	gboolean   lock_disabled;

	widget = GTK_WIDGET (gtk_builder_get_object (builder, "enable_checkbox"));
	active = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (widget));
	if (active != enabled)
	{
		gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (widget), enabled);
	}

	widget = GTK_WIDGET (gtk_builder_get_object (builder, "lock_checkbox"));
	config_get_lock (&is_writable);
	if (is_writable)
	{
		gtk_widget_set_sensitive (widget, enabled);
	}
	lock_disabled = config_get_lock_disabled ();
	ui_disable_lock(lock_disabled);
}

static void
ui_set_delay (const char *name, gdouble delay)
{
	GtkWidget *widget;

	widget = GTK_WIDGET (gtk_builder_get_object (builder, name));
	gtk_range_set_value (GTK_RANGE (widget), delay);
}

static void
key_changed_cb (GSettings *settings, const gchar *key, gpointer data)
{
	if (strcmp (key, KEY_IDLE_ACTIVATION_ENABLED) == 0)
	{
			gboolean enabled;

			enabled = g_settings_get_boolean (settings, key);

			ui_set_enabled (enabled);
	}
	else if (strcmp (key, KEY_LOCK) == 0)
	{
		        gboolean enabled;

			enabled = g_settings_get_boolean (settings, key);

			ui_set_lock (enabled);
	}
	else if (strcmp (key, KEY_LOCK_DISABLE) == 0)
	{
		        gboolean disabled;

			disabled = g_settings_get_boolean (settings, key);

			ui_disable_lock (disabled);
	}
	else if (strcmp (key, KEY_THEMES) == 0)
	{
		        GtkWidget *listbox;

			listbox = GTK_WIDGET (gtk_builder_get_object (builder, "savers_treeview"));
			setup_listbox_selection (listbox);
	}
	else if (strcmp (key, KEY_IDLE_DELAY) == 0)
	{
			int delay;

			delay = g_settings_get_int (settings, key);
			ui_set_delay ("activate_delay_hscale", (gdouble) delay);
	}
	else if (strcmp (key, KEY_LOCK_DELAY) == 0)
	{
		int delay;

		delay = g_settings_get_int (settings, key);
		ui_set_delay ("lock_delay_hscale", (gdouble) delay);
	}
	else
	{
		/*g_warning ("Config key not handled: %s", key);*/
	}
}

static void
fullscreen_preview_previous_cb (GtkWidget *fullscreen_preview_window,
                                gpointer   user_data)
{
	GtkWidget *listbox;

	listbox = GTK_WIDGET (gtk_builder_get_object (builder, "savers_treeview"));
	listbox_select_adjacent (listbox, -1);
}

static void
fullscreen_preview_next_cb (GtkWidget *fullscreen_preview_window,
                            gpointer   user_data)
{
	GtkWidget *listbox;

	listbox = GTK_WIDGET (gtk_builder_get_object (builder, "savers_treeview"));
	listbox_select_adjacent (listbox, 1);
}

static void
fullscreen_preview_cancelled_cb (GtkWidget *button,
                                 gpointer   user_data)
{

	GtkWidget *fullscreen_preview_area;
	GtkWidget *fullscreen_preview_window;
	GtkWidget *preview_area;
	GtkWidget *dialog;

	preview_area = GTK_WIDGET (gtk_builder_get_object (builder, "preview_area"));
	gs_job_set_widget (job, preview_area);

	fullscreen_preview_area = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_area"));
	gtk_widget_queue_draw (fullscreen_preview_area);

	fullscreen_preview_window = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_window"));
	gtk_widget_hide (fullscreen_preview_window);

	dialog = GTK_WIDGET (gtk_builder_get_object (builder, "prefs_dialog"));
	gtk_widget_show (dialog);
	gtk_window_present (GTK_WINDOW (dialog));
}

static void
fullscreen_preview_start_cb (GtkWidget *widget,
                             gpointer   user_data)
{
	GtkWidget *fullscreen_preview_area;
	GtkWidget *fullscreen_preview_window;
	GtkWidget *dialog;

	dialog = GTK_WIDGET (gtk_builder_get_object (builder, "prefs_dialog"));
	gtk_widget_hide (dialog);

	fullscreen_preview_window = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_window"));

	gtk_window_fullscreen (GTK_WINDOW (fullscreen_preview_window));
	gtk_window_set_keep_above (GTK_WINDOW (fullscreen_preview_window), TRUE);

	gtk_widget_show (fullscreen_preview_window);
	gtk_widget_grab_focus (fullscreen_preview_window);

	fullscreen_preview_area = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_area"));
	gtk_widget_queue_draw (fullscreen_preview_area);
	gs_job_set_widget (job, fullscreen_preview_area);
}

static void
constrain_list_size (GtkWidget      *widget,
                     GtkAllocation  *allocation,
                     GtkWidget      *to_size)
{
	GtkRequisition req;
	int            max_height;

	/* constrain height to be the list height up to a max */
	{
		GdkDisplay  *display;
		GListModel  *monitors;
		GdkMonitor  *monitor = NULL;
		GdkRectangle geometry;

		display = gtk_widget_get_display (widget);
		monitors = gdk_display_get_monitors (display);
		if (monitors != NULL && g_list_model_get_n_items (monitors) > 0)
		{
			monitor = g_list_model_get_item (monitors, 0);
		}
		if (monitor != NULL)
		{
			gdk_monitor_get_geometry (monitor, &geometry);
			max_height = geometry.height / 4;
			g_object_unref (monitor);
		}
		else
		{
			max_height = allocation->height;
		}
	}

	gtk_widget_get_preferred_size (to_size, &req, NULL);
	allocation->height = MIN (req.height, max_height);
}

static void
setup_list_size_constraint (GtkWidget *widget,
                            GtkWidget *to_size)
{
	g_signal_connect (widget, "size-allocate",
	                  G_CALLBACK (constrain_list_size), to_size);
}

static gboolean
check_is_root_user (void)
{
#ifndef G_OS_WIN32
	uid_t ruid, euid, suid; /* Real, effective and saved user ID's */
	gid_t rgid, egid, sgid; /* Real, effective and saved group ID's */

#ifdef HAVE_GETRESUID
	if (getresuid (&ruid, &euid, &suid) != 0 ||
	        getresgid (&rgid, &egid, &sgid) != 0)
#endif /* HAVE_GETRESUID */
	{
		suid = ruid = getuid ();
		sgid = rgid = getgid ();
		euid = geteuid ();
		egid = getegid ();
	}

	if (ruid == 0)
	{
		return TRUE;
	}

#endif
	return FALSE;
}

static void
setup_for_root_user (void)
{
	GtkWidget *lock_checkbox;
	GtkWidget *label;

	lock_checkbox = GTK_WIDGET (gtk_builder_get_object (builder, "lock_checkbox"));
	label = GTK_WIDGET (gtk_builder_get_object (builder, "root_warning_label"));

	gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (lock_checkbox), FALSE);
	gtk_widget_set_sensitive (lock_checkbox, FALSE);

	gtk_widget_show (label);
}

static gboolean
setup_listbox_idle (gpointer data)
{
	(void)data;			/* remove warning unused parameter ‘data’ */
	GtkWidget *preview;
	GtkWidget *listbox;

	preview  = GTK_WIDGET (gtk_builder_get_object (builder, "preview_area"));
	listbox  = GTK_WIDGET (gtk_builder_get_object (builder, "savers_treeview"));

	setup_listbox (listbox, preview);
	setup_listbox_selection (listbox);

	return FALSE;
}

static gboolean
is_program_in_path (const char *program)
{
	char *tmp = g_find_program_in_path (program);
	if (tmp != NULL)
	{
		g_free (tmp);
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

static void
init_capplet (void)
{
	GtkWidget *dialog;
	GtkWidget *preview;
	GtkWidget *treeview;
	GtkWidget *list_scroller;
	GtkWidget *activate_delay_hscale;
	GtkWidget *lock_delay_hscale;
	GtkWidget *enabled_checkbox;
	GtkWidget *lock_checkbox;
	GtkWidget *root_warning_label;
	GtkWidget *preview_button;
	GtkWidget *gpm_button;
	GtkWidget *help_button;
	GtkWidget *close_button;
	GtkWidget *fullscreen_preview_window;
	GtkWidget *fullscreen_preview_area;
	GtkWidget *fullscreen_preview_previous;
	GtkWidget *fullscreen_preview_next;
	GtkWidget *fullscreen_preview_close;
	GtkWidget *picture_filename;
	gdouble    activate_delay;
	gboolean   enabled;
	gboolean   is_writable;
	GError    *error=NULL;
	gint       mode;

	builder = gtk_builder_new();
	if (!gtk_builder_add_from_resource (builder, "/org/mate/screensaver/preferences.ui", &error))
	{
		g_warning("Couldn't load builder resource: %s", error->message);
		g_error_free(error);
	}

	if (builder == NULL)
	{

		dialog = gtk_message_dialog_new (NULL,
		                                 0, GTK_MESSAGE_ERROR,
		                                 GTK_BUTTONS_OK,
		                                 _("Could not load the main interface"));
		gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (dialog),
		        _("Please make sure that the screensaver is properly installed"));

		gtk_dialog_set_default_response (GTK_DIALOG (dialog),
		                                 GTK_RESPONSE_OK);
		gtk_dialog_run (GTK_DIALOG (dialog));
		gtk_widget_destroy (dialog);
		exit (1);
	}

	preview            = GTK_WIDGET (gtk_builder_get_object (builder, "preview_area"));
	dialog             = GTK_WIDGET (gtk_builder_get_object (builder, "prefs_dialog"));
	treeview           = GTK_WIDGET (gtk_builder_get_object (builder, "savers_treeview"));
	list_scroller      = GTK_WIDGET (gtk_builder_get_object (builder, "themes_scrolled_window"));
	activate_delay_hscale = GTK_WIDGET (gtk_builder_get_object (builder, "activate_delay_hscale"));
	lock_delay_hscale  = GTK_WIDGET (gtk_builder_get_object (builder, "lock_delay_hscale"));
	enabled_checkbox   = GTK_WIDGET (gtk_builder_get_object (builder, "enable_checkbox"));
	lock_checkbox      = GTK_WIDGET (gtk_builder_get_object (builder, "lock_checkbox"));
	root_warning_label = GTK_WIDGET (gtk_builder_get_object (builder, "root_warning_label"));
	preview_button     = GTK_WIDGET (gtk_builder_get_object (builder, "preview_button"));
	gpm_button         = GTK_WIDGET (gtk_builder_get_object (builder, "gpm_button"));
	help_button        = GTK_WIDGET (gtk_builder_get_object (builder, "helpbutton1"));
	close_button       = GTK_WIDGET (gtk_builder_get_object (builder, "button1"));
	fullscreen_preview_window = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_window"));
	fullscreen_preview_area = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_area"));
	fullscreen_preview_close = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_close"));
	fullscreen_preview_previous = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_previous_button"));
	fullscreen_preview_next = GTK_WIDGET (gtk_builder_get_object (builder, "fullscreen_preview_next_button"));
	picture_filename = GTK_WIDGET (gtk_builder_get_object (builder, "picture_filename"));

	gtk_widget_set_no_show_all (root_warning_label, TRUE);

	if (! is_program_in_path (GPM_COMMAND))
	{
		gtk_widget_set_no_show_all (gpm_button, TRUE);
		gtk_widget_hide (gpm_button);
	}

	screensaver_settings = g_settings_new (GSETTINGS_SCHEMA);
	g_signal_connect (screensaver_settings,
	                  "changed",
	                  G_CALLBACK (key_changed_cb),
	                  NULL);

	session_settings = g_settings_new (SESSION_SETTINGS_SCHEMA);
	g_signal_connect (session_settings,
	                  "changed::" KEY_IDLE_DELAY,
	                  G_CALLBACK (key_changed_cb),
	                  NULL);

	lockdown_settings = g_settings_new (LOCKDOWN_SETTINGS_SCHEMA);
	g_signal_connect (lockdown_settings,
	                  "changed::" KEY_LOCK_DISABLE,
	                  G_CALLBACK (key_changed_cb),
	                  NULL);

	activate_delay = config_get_activate_delay (&is_writable);
	ui_set_delay ("activate_delay_hscale", activate_delay);
	if (! is_writable)
	{
		gtk_widget_set_sensitive (activate_delay_hscale, FALSE);
	}
	g_signal_connect (activate_delay_hscale, "format-value",
	                  G_CALLBACK (format_value_callback_time), NULL);

	activate_delay = config_get_lock_delay (&is_writable);
	ui_set_delay ("lock_delay_hscale", activate_delay);
	if (! is_writable)
	{
		gtk_widget_set_sensitive (lock_delay_hscale, FALSE);
	}
	g_signal_connect (lock_delay_hscale, "format-value",
	                  G_CALLBACK (format_value_callback_time), NULL);

	gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (lock_checkbox), config_get_lock (&is_writable));
	if (! is_writable)
	{
		gtk_widget_set_sensitive (lock_checkbox, FALSE);
	}
	g_signal_connect (lock_checkbox, "toggled",
	                  G_CALLBACK (lock_checkbox_toggled), NULL);

	char *path = g_settings_get_string (screensaver_settings, "picture-filename");
	picture_filename_update_label (path);
	g_free (path);
	gtk_file_filter_add_pixbuf_formats (GTK_FILE_FILTER (gtk_builder_get_object (builder, "picture_filefilter")));
	g_signal_connect (picture_filename, "clicked",
	                  G_CALLBACK (picture_filename_clicked_cb), NULL);

	enabled = config_get_enabled (&is_writable);
	ui_set_enabled (enabled);
	if (! is_writable)
	{
		gtk_widget_set_sensitive (enabled_checkbox, FALSE);
	}
	g_signal_connect (enabled_checkbox, "toggled",
	                  G_CALLBACK (enabled_checkbox_toggled), NULL);

	setup_list_size_constraint (list_scroller, treeview);
	gtk_widget_set_size_request (preview, 480, 300);
	gtk_window_set_icon_name (GTK_WINDOW (dialog), "preferences-desktop-screensaver");
	gtk_window_set_icon_name (GTK_WINDOW (fullscreen_preview_window), "screensaver");

	g_signal_connect (fullscreen_preview_area,
	                  "snapshot", G_CALLBACK (preview_on_snapshot),
	                  NULL);

	{
		GtkDropTarget *drop_target;

		drop_target = gtk_drop_target_new (GDK_TYPE_FILE_LIST,
		                                   GDK_ACTION_COPY);
		g_signal_connect (drop_target, "drop",
		                  G_CALLBACK (drag_drop_cb), NULL);
		gtk_widget_add_controller (dialog,
		                           GTK_EVENT_CONTROLLER (drop_target));
	}

	gtk_widget_show_all (dialog);

	/* Update list of themes if using random screensaver */
	mode = g_settings_get_enum (screensaver_settings, KEY_MODE);
	if (mode == GS_MODE_RANDOM) {
		gchar **list;
		list = get_all_theme_ids ();
		g_settings_set_strv (screensaver_settings, KEY_THEMES, (const gchar * const*) list);
		g_strfreev (list);
	}

	g_signal_connect (preview, "snapshot", G_CALLBACK (preview_on_snapshot), NULL);
	gs_job_set_widget (job, preview);

	if (check_is_root_user ())
	{
		setup_for_root_user ();
	}

	g_signal_connect (activate_delay_hscale, "value-changed",
	                  G_CALLBACK (activate_delay_value_changed_cb), NULL);

	g_signal_connect (lock_delay_hscale, "value-changed",
	                  G_CALLBACK (lock_delay_value_changed_cb), NULL);

	g_signal_connect (dialog, "response",
	                  G_CALLBACK (response_cb), NULL);

	g_signal_connect (preview_button, "clicked",
	                  G_CALLBACK (fullscreen_preview_start_cb),
	                  treeview);

	g_signal_connect (help_button, "clicked",
	                  G_CALLBACK (dialog_button_clicked_cb),
	                  GINT_TO_POINTER (GTK_RESPONSE_HELP));
	g_signal_connect (gpm_button, "clicked",
	                  G_CALLBACK (dialog_button_clicked_cb),
	                  GINT_TO_POINTER (GTK_RESPONSE_REJECT));
	g_signal_connect (close_button, "clicked",
	                  G_CALLBACK (dialog_button_clicked_cb),
	                  GINT_TO_POINTER (GTK_RESPONSE_CLOSE));

	g_signal_connect (fullscreen_preview_close, "clicked",
	                  G_CALLBACK (fullscreen_preview_cancelled_cb), NULL);
	g_signal_connect (fullscreen_preview_previous, "clicked",
	                  G_CALLBACK (fullscreen_preview_previous_cb), NULL);
	g_signal_connect (fullscreen_preview_next, "clicked",
	                  G_CALLBACK (fullscreen_preview_next_cb), NULL);

	g_idle_add (setup_listbox_idle, NULL);
}

static void
finalize_capplet (void)
{
	g_object_unref (screensaver_settings);
	g_object_unref (session_settings);
	g_object_unref (lockdown_settings);
}

int
main (int    argc,
      char **argv)
{

#ifdef ENABLE_NLS
	bindtextdomain (GETTEXT_PACKAGE, MATELOCALEDIR);
# ifdef HAVE_BIND_TEXTDOMAIN_CODESET
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
# endif
	textdomain (GETTEXT_PACKAGE);
#endif

	gtk_init (&argc, &argv);

	job = gs_job_new ();
	theme_manager = gs_theme_manager_new ();

	init_capplet ();

	gtk_main ();

	finalize_capplet ();

	g_object_unref (theme_manager);
	g_object_unref (job);

	return 0;
}
