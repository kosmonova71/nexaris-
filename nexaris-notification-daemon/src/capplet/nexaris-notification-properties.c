/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*-
 *
 * Copyright (C) 2007 Jonh Wendell <wendell@bani.com.br>
 * Copyright (C) 2011 Perberos <perberos@gmail.com>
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

#include <glib/gi18n.h>
#include <glib.h>
#include <gmodule.h>
#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <gio/gio.h>
#include <string.h>
#include <libnotify/notify.h>

#include "stack.h"
#include "constants.h"
#include "../themes/mnd-theme-compat.h"

typedef struct {
	GSettings* gsettings;

	GtkWidget* dialog;
	GtkWidget* position_combo;
	GtkWidget* monitor_combo;
	GtkWidget* theme_combo;
	GtkWidget* preview_button;
	GtkWidget* active_checkbox;
	GtkWidget* dnd_checkbox;
	GtkWidget* history_checkbox;
	GtkWidget* monitor_label;
	GtkWidget* timeout_spin;
	GtkWidget* persistence_checkbox;
	GtkWidget* countdown_checkbox;
	GtkWidget* force_display_checkbox;

	NotifyNotification* preview1;
	NotifyNotification* preview2;

	GPtrArray* theme_names;
} NotificationAppletDialog;

static const char * const notify_position_ids[] = {
	"top_left",
	"top_right",
	"bottom_left",
	"bottom_right",
	NULL
};


static void notification_properties_position_notify(GSettings *settings, gchar *key, NotificationAppletDialog* dialog)
{
	char *location;
	guint i;

	location = g_settings_get_string(dialog->gsettings, key);

	for (i = 0; notify_position_ids[i] != NULL; i++)
	{
		if (g_str_equal(notify_position_ids[i], location))
		{
			gtk_drop_down_set_selected(GTK_DROP_DOWN(dialog->position_combo), i);
			break;
		}
	}

	g_free(location);
}

static void notification_properties_monitor_changed(GtkDropDown* widget, GParamSpec *pspec, NotificationAppletDialog* dialog)
{
	guint selected = gtk_drop_down_get_selected(widget);

	if (selected == GTK_INVALID_LIST_POSITION)
	{
		return;
	}

	g_settings_set_int(dialog->gsettings, GSETTINGS_KEY_MONITOR_NUMBER, (gint) selected);
}

static void notification_properties_monitor_notify(GSettings *settings, gchar *key, NotificationAppletDialog* dialog)
{
	gint monitor_number;
	GListModel *model;

	model = gtk_drop_down_get_model(GTK_DROP_DOWN(dialog->monitor_combo));
	monitor_number = g_settings_get_int(dialog->gsettings, GSETTINGS_KEY_MONITOR_NUMBER);

	if (model != NULL && monitor_number >= 0 && (guint) monitor_number < g_list_model_get_n_items(model))
	{
		gtk_drop_down_set_selected(GTK_DROP_DOWN(dialog->monitor_combo), (guint) monitor_number);
	}
}

static void notification_properties_location_changed(GtkDropDown* widget, GParamSpec *pspec, NotificationAppletDialog* dialog)
{
	guint selected = gtk_drop_down_get_selected(widget);

	if (selected == GTK_INVALID_LIST_POSITION || notify_position_ids[selected] == NULL)
	{
		return;
	}

	g_settings_set_string (dialog->gsettings, GSETTINGS_KEY_POPUP_LOCATION, notify_position_ids[selected]);
}

static void notification_properties_dialog_setup_positions(NotificationAppletDialog* dialog)
{
	char* location;
	guint i;
	GtkStringList *list;
	const char *labels[] = {
		_("Top Left"),
		_("Top Right"),
		_("Bottom Left"),
		_("Bottom Right"),
		NULL
	};

	list = gtk_string_list_new(labels);
	gtk_drop_down_set_model(GTK_DROP_DOWN(dialog->position_combo), G_LIST_MODEL(list));
	g_object_unref(list);

	g_signal_connect(dialog->gsettings, "changed::" GSETTINGS_KEY_POPUP_LOCATION, G_CALLBACK (notification_properties_position_notify), dialog);

	location = g_settings_get_string(dialog->gsettings, GSETTINGS_KEY_POPUP_LOCATION);

	for (i = 0; notify_position_ids[i] != NULL; i++)
	{
		if (g_str_equal(notify_position_ids[i], location))
		{
			gtk_drop_down_set_selected(GTK_DROP_DOWN(dialog->position_combo), i);
			break;
		}
	}

	g_free(location);

	g_signal_connect(dialog->position_combo, "notify::selected", G_CALLBACK(notification_properties_location_changed), dialog);
}

static void notification_properties_dialog_setup_monitors(NotificationAppletDialog* dialog)
{
	GtkStringList *list;
	GdkDisplay *display;
	GListModel *monitors;
	gint num_monitors;
	gint cur_monitor_number;
	gint i;

	// Assumes the user has only one display.
	// TODO: add support for multiple displays.
	display = gdk_display_get_default();
	g_assert(display != NULL);

	monitors = gdk_display_get_monitors(display);
	g_assert(monitors != NULL);

	num_monitors = (gint) g_list_model_get_n_items(monitors);
	g_assert(num_monitors >= 1);

	list = gtk_string_list_new(NULL);

	for (i = 0; i < num_monitors; i++)
	{
		char *text = g_strdup_printf("%d", i);
		gtk_string_list_append(list, text);
		g_free(text);
	}

	gtk_drop_down_set_model(GTK_DROP_DOWN(dialog->monitor_combo), G_LIST_MODEL(list));
	g_object_unref(list);

	g_signal_connect(dialog->gsettings, "changed::" GSETTINGS_KEY_MONITOR_NUMBER, G_CALLBACK (notification_properties_monitor_notify), dialog);
	cur_monitor_number = g_settings_get_int(dialog->gsettings, GSETTINGS_KEY_MONITOR_NUMBER);

	if (cur_monitor_number >= 0 && cur_monitor_number < num_monitors)
	{
		gtk_drop_down_set_selected(GTK_DROP_DOWN(dialog->monitor_combo), (guint) cur_monitor_number);
	}

	g_signal_connect(dialog->monitor_combo, "notify::selected", G_CALLBACK(notification_properties_monitor_changed), dialog);
}

static void notification_properties_theme_notify(GSettings *settings, gchar *key, NotificationAppletDialog* dialog)
{
	char* theme = g_settings_get_string(dialog->gsettings, key);
	guint i;

	for (i = 0; i < dialog->theme_names->len; i++)
	{
		const char *theme_name = g_ptr_array_index(dialog->theme_names, i);

		if (g_str_equal(theme_name, theme))
		{
			gtk_drop_down_set_selected(GTK_DROP_DOWN(dialog->theme_combo), i);
			break;
		}
	}

	g_free(theme);
}

static void notification_properties_theme_changed(GtkDropDown* widget, GParamSpec *pspec, NotificationAppletDialog* dialog)
{
	guint selected = gtk_drop_down_get_selected(widget);
	const char *theme;

	if (selected == GTK_INVALID_LIST_POSITION || selected >= dialog->theme_names->len)
	{
		return;
	}

	theme = g_ptr_array_index(dialog->theme_names, selected);
	g_settings_set_string(dialog->gsettings, GSETTINGS_KEY_THEME, theme);
}

static gchar* get_theme_name(const gchar* filename)
{
	/* TODO: Remove magic numbers. Strip "lib" and ".so" */
	gchar* result = g_strdup(filename + 3);
	result[strlen(result) - strlen("." G_MODULE_SUFFIX)] = '\0';
	return result;
}

static void notification_properties_dialog_setup_themes(NotificationAppletDialog* dialog)
{
	GDir* dir;
	const gchar* filename;
	char* theme;
	char* theme_name;
	char* theme_label;
	guint i;
	GtkStringList* list;

	dialog->theme_names = g_ptr_array_new_with_free_func(g_free);
	list = gtk_string_list_new(NULL);
	gtk_drop_down_set_model(GTK_DROP_DOWN(dialog->theme_combo), G_LIST_MODEL(list));

	g_signal_connect(dialog->gsettings, "changed::" GSETTINGS_KEY_THEME, G_CALLBACK (notification_properties_theme_notify), dialog);

	if ((dir = g_dir_open(ENGINES_DIR, 0, NULL)))
	{
		while ((filename = g_dir_read_name(dir)))
		{
			if (g_str_has_suffix(filename, "." G_MODULE_SUFFIX))
			{
				theme_name = get_theme_name(filename);

				/* FIXME: other solution than hardcode? */
				if (g_str_equal(theme_name, "coco"))
				{
					theme_label = g_strdup(_("Coco"));
				}
				else if (g_str_equal(theme_name, "nodoka"))
				{
					theme_label = g_strdup(_("Nodoka"));
				}
				else if (g_str_equal(theme_name, "slider"))
				{
					theme_label = g_strdup(_("Slider"));
				}
				else if (g_str_equal(theme_name, "standard"))
				{
					theme_label = g_strdup(_("Standard theme"));
				}
				else
				{
					theme_label = g_strdup(theme_name);
				}

				gtk_string_list_append(list, theme_label);
				g_ptr_array_add(dialog->theme_names, g_strdup(theme_name));
				g_free(theme_name);
				g_free(theme_label);
			}
		}

		g_dir_close(dir);
	}
	else
	{
		g_warning("Error opening themes dir %s", ENGINES_DIR);
	}

	g_object_unref(list);

	theme = g_settings_get_string(dialog->gsettings, GSETTINGS_KEY_THEME);

	for (i = 0; i < dialog->theme_names->len; i++)
	{
		const char *key = g_ptr_array_index(dialog->theme_names, i);

		if (g_str_equal(key, theme))
		{
			gtk_drop_down_set_selected(GTK_DROP_DOWN(dialog->theme_combo), i);
			break;
		}
	}

	g_free(theme);

	g_signal_connect(dialog->theme_combo, "notify::selected", G_CALLBACK(notification_properties_theme_changed), dialog);
}

static void show_message_response(GObject *source, GAsyncResult *res, gpointer user_data)
{
	GtkAlertDialog *alert = GTK_ALERT_DIALOG(source);
	GError *error = NULL;

	gtk_alert_dialog_choose_finish(alert, res, &error);
	g_clear_error(&error);
	g_object_unref(alert);
}

static void show_message(NotificationAppletDialog* dialog, const gchar* message)
{
	GtkAlertDialog *d = gtk_alert_dialog_new("%s", message);

	gtk_alert_dialog_set_buttons(d, (const char * const []) { _("_OK"), NULL });
	gtk_alert_dialog_set_default_button(d, 0);
	gtk_alert_dialog_set_cancel_button(d, 0);
	gtk_alert_dialog_choose(d, GTK_WINDOW(dialog->dialog), NULL, show_message_response, NULL);
}

static void notification_properties_dialog_preview_closed(NotifyNotification* preview, NotificationAppletDialog* dialog)
{
	if (preview == dialog->preview1)
		dialog->preview1 = NULL;
	else if (preview == dialog->preview2)
		dialog->preview2 = NULL;

	g_object_unref(preview);
}

static gboolean notification_properties_dialog_preview_action(void *data) {
	// @todo call notification_properties_dialog_preview_closed
	return FALSE;
}

static void notification_properties_dialog_preview(NotificationAppletDialog* dialog)
{
	if (!notify_is_initted() && !notify_init("n-d"))
	{
		show_message(dialog, _("Error initializing libnexaris-notify"));
		return;
	}

	GError* error = NULL;

	if (dialog->preview1)
	{
		notify_notification_close(dialog->preview1, NULL);
		g_object_unref(dialog->preview1);
		dialog->preview1 = NULL;
	}
	if (dialog->preview2)
	{
		notify_notification_close(dialog->preview2, NULL);
		g_object_unref(dialog->preview2);
		dialog->preview2 = NULL;
	}

	dialog->preview1 = notify_notification_new(_("Notification Test"), _("Just a test"), "dialog-information");
	notify_notification_set_timeout (dialog->preview1, 50000);

	if (!notify_notification_show(dialog->preview1, &error))
	{
		char* message = g_strdup_printf(_("Error while displaying notification: %s"), error->message);
		show_message(dialog, message);
		g_error_free(error);
		g_free(message);
	}

	dialog->preview2 = notify_notification_new(_("Notification Test"), _("Just a test"), "dialog-information");
	notify_notification_add_action (dialog->preview2, "nothing", _("Close"), NOTIFY_ACTION_CALLBACK (notification_properties_dialog_preview_action), NULL, NULL);
	notify_notification_set_timeout (dialog->preview2, 50000);

	if (!notify_notification_show(dialog->preview2, &error))
	{
		char* message = g_strdup_printf(_("Error while displaying notification: %s"), error->message);
		show_message(dialog, message);
		g_error_free(error);
		g_free(message);
	}

	g_signal_connect(dialog->preview1, "closed", G_CALLBACK(notification_properties_dialog_preview_closed), dialog);
	g_signal_connect(dialog->preview2, "closed", G_CALLBACK(notification_properties_dialog_preview_closed), dialog);
}

static void notification_properties_dialog_preview_clicked(GtkWidget* widget, NotificationAppletDialog* dialog)
{
	notification_properties_dialog_preview(dialog);
}

static void notification_properties_dialog_close_clicked(GtkWidget* widget, NotificationAppletDialog* dialog)
{
	gtk_window_destroy(GTK_WINDOW(dialog->dialog));
}

static GMainLoop *notify_props_loop = NULL;

static void notification_properties_dialog_destroyed(GtkWidget* widget, NotificationAppletDialog* dialog)
{
	dialog->dialog = NULL;

	g_main_loop_quit (notify_props_loop);
}

static gboolean notification_properties_dialog_init(NotificationAppletDialog* dialog)
{
	GtkBuilder* builder = gtk_builder_new();
	GError* error = NULL;
	gboolean inv_active_checkbox;

	gtk_builder_add_from_resource (builder, "/org/nexaris/notifications/properties/nexaris-notification-properties.ui", &error);
	if (error != NULL)
	{
		g_warning(_("Could not load user interface: %s"), error->message);
		g_error_free(error);
		return FALSE;
	}

	dialog->dialog = GTK_WIDGET(gtk_builder_get_object(builder, "dialog"));
	dialog->position_combo = GTK_WIDGET(gtk_builder_get_object(builder, "position_combo"));
	dialog->monitor_combo = GTK_WIDGET(gtk_builder_get_object(builder, "monitor_combo"));
	dialog->theme_combo = GTK_WIDGET(gtk_builder_get_object(builder, "theme_combo"));
	dialog->active_checkbox = GTK_WIDGET(gtk_builder_get_object(builder, "use_active_check"));
	dialog->dnd_checkbox = GTK_WIDGET(gtk_builder_get_object(builder, "do_not_disturb_check"));
	dialog->history_checkbox = GTK_WIDGET(gtk_builder_get_object(builder, "history_enabled_check"));
	dialog->monitor_label = GTK_WIDGET(gtk_builder_get_object(builder, "monitor_label"));
	dialog->timeout_spin = GTK_WIDGET(gtk_builder_get_object(builder, "timeout_spin"));
	dialog->persistence_checkbox = GTK_WIDGET(gtk_builder_get_object(builder, "enable_persistence_check"));
	dialog->countdown_checkbox = GTK_WIDGET(gtk_builder_get_object(builder, "show_countdown_check"));
	dialog->force_display_checkbox = GTK_WIDGET(gtk_builder_get_object(builder, "force_display_check"));

	dialog->preview_button = GTK_WIDGET(gtk_builder_get_object(builder, "button1"));
	{
		GtkWidget *close_button = GTK_WIDGET(gtk_builder_get_object(builder, "button2"));
		g_signal_connect (dialog->preview_button, "clicked", G_CALLBACK(notification_properties_dialog_preview_clicked), dialog);
		g_signal_connect (close_button, "clicked", G_CALLBACK(notification_properties_dialog_close_clicked), dialog);
	}
	g_object_unref (builder);

	dialog->gsettings = g_settings_new (GSETTINGS_SCHEMA);

	g_signal_connect (dialog->dialog, "destroy", G_CALLBACK(notification_properties_dialog_destroyed), dialog);

	g_settings_bind (dialog->gsettings, GSETTINGS_KEY_USE_ACTIVE_MONITOR, dialog->active_checkbox, "active", G_SETTINGS_BIND_DEFAULT);
	g_settings_bind (dialog->gsettings, GSETTINGS_KEY_DO_NOT_DISTURB, dialog->dnd_checkbox, "active", G_SETTINGS_BIND_DEFAULT);
	g_settings_bind (dialog->gsettings, GSETTINGS_KEY_HISTORY_ENABLED, dialog->history_checkbox, "active", G_SETTINGS_BIND_DEFAULT);

	GtkAdjustment *timeout_adjustment = gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(dialog->timeout_spin));
	g_settings_bind (dialog->gsettings, GSETTINGS_KEY_DEFAULT_TIMEOUT, timeout_adjustment, "value", G_SETTINGS_BIND_DEFAULT);
	g_settings_bind (dialog->gsettings, GSETTINGS_KEY_ENABLE_PERSISTENCE, dialog->persistence_checkbox, "active", G_SETTINGS_BIND_DEFAULT);
	g_settings_bind (dialog->gsettings, GSETTINGS_KEY_SHOW_COUNTDOWN, dialog->countdown_checkbox, "active", G_SETTINGS_BIND_DEFAULT);
	g_settings_bind (dialog->gsettings, GSETTINGS_KEY_FORCE_DISPLAY, dialog->force_display_checkbox, "active", G_SETTINGS_BIND_DEFAULT);

	notification_properties_dialog_setup_themes (dialog);
	notification_properties_dialog_setup_positions (dialog);
	notification_properties_dialog_setup_monitors (dialog);

	/* GtkCheckButton is not a GtkToggleButton subclass in GTK4, so read the
	 * "active" property instead of using gtk_toggle_button_get_active(). */
	g_object_get (dialog->active_checkbox, "active", &inv_active_checkbox, NULL);
	inv_active_checkbox = !inv_active_checkbox;
	gtk_widget_set_sensitive (dialog->monitor_combo, inv_active_checkbox);
	gtk_widget_set_sensitive (dialog->monitor_label, inv_active_checkbox);
	g_object_bind_property (dialog->active_checkbox, "active", dialog->monitor_combo, "sensitive", G_BINDING_INVERT_BOOLEAN);
	g_object_bind_property (dialog->active_checkbox, "active", dialog->monitor_label, "sensitive", G_BINDING_INVERT_BOOLEAN);

	mnd_show_all (dialog->dialog);

	dialog->preview1 = NULL;
	dialog->preview2 = NULL;

	return TRUE;
}

static void notification_properties_dialog_finalize(NotificationAppletDialog* dialog)
{
	if (dialog->dialog != NULL)
	{
		gtk_window_destroy(GTK_WINDOW(dialog->dialog));
		dialog->dialog = NULL;
	}

	if (dialog->preview1)
	{
		notify_notification_close(dialog->preview1, NULL);
		dialog->preview1 = NULL;
	}
	if (dialog->preview2)
	{
		notify_notification_close(dialog->preview2, NULL);
		dialog->preview2 = NULL;
	}

	if (dialog->theme_names != NULL)
	{
		g_ptr_array_free(dialog->theme_names, TRUE);
	}

	g_free (dialog);
}

int main(int argc, char** argv)
{
	NotificationAppletDialog *dialog;
	static gboolean show_version = FALSE;
	GOptionContext *option_context;
	GError *error = NULL;

	static GOptionEntry option_entries[] = {
		{ "version", 'v', 0, G_OPTION_ARG_NONE, &show_version, N_("Version of this application"), NULL },
		{ NULL }
	};

#ifdef ENABLE_NLS
	bindtextdomain(GETTEXT_PACKAGE, NOTIFICATION_LOCALEDIR);
	bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
	textdomain(GETTEXT_PACKAGE);
#endif /* ENABLE_NLS */

	option_context = g_option_context_new (NULL);
	g_option_context_add_main_entries (option_context, option_entries, GETTEXT_PACKAGE);

	if (!g_option_context_parse (option_context, &argc, &argv, &error))
	{
		g_warning ("%s", error->message);
		g_error_free (error);
		g_option_context_free (option_context);
		return 1;
	}

	g_option_context_free (option_context);

	if (show_version)
	{
		g_print ("%s %s\n", PACKAGE, VERSION);
		return 0;
	}

	gtk_init();
	notify_init("nexaris-notification-properties");

	dialog = g_new0 (NotificationAppletDialog, 1);
	if (!notification_properties_dialog_init (dialog))
	{
		notification_properties_dialog_finalize (dialog);
		return 1;
	}

	notify_props_loop = g_main_loop_new(NULL, FALSE);
	g_main_loop_run(notify_props_loop);
	g_main_loop_unref(notify_props_loop);

	notification_properties_dialog_finalize (dialog);

	return 0;
}
