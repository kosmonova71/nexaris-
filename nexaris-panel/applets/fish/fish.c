/* fish.c:
 *
 * Copyright (C) 1998-2002 Free Software Foundation, Inc.
 * Copyright (C) 2002-2005 Vincent Untz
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
 * Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Authors:
 *      George Lebl  <jirka@5z.com>
 *      Mark McLoughlin <mark@skynet.ie>
 *      Vincent Untz <vuntz@gnome.org>
 *      Stefano Karapetsas <stefano@karapetsas.com>
 */

#include <config.h>

#include <string.h>
#include <time.h>

#include <cairo.h>

#include <glib/gi18n.h>
#include <glib-object.h>
#include <gtk/gtk.h>
#include <nexaris-panel-compat.h>
#include <nexaris-panel-dialog.h>
#include <gio/gio.h>

#include <nexaris-panel-applet.h>
#include <nexaris-panel-applet-gsettings.h>

#define FISH_APPLET(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), fish_applet_get_type(), FishApplet))
#define FISH_IS_APPLET(o) \
	(G_TYPE_CHECK_INSTANCE_TYPE((o), FISH_TYPE_APPLET))

#define FISH_ICON "nexaris-panel-fish"
#define FISH_RESOURCE_PATH "/org/nexaris/panel/applet/fish/"

#define FISH_SCHEMA      "org.nexaris.panel.applet.fish"
#define FISH_NAME_KEY    "name"
#define FISH_IMAGE_KEY   "image"
#define FISH_COMMAND_KEY "command"
#define FISH_FRAMES_KEY  "frames"
#define FISH_SPEED_KEY   "speed"
#define FISH_ROTATE_KEY  "rotate"

#define LOCKDOWN_SCHEMA                       "org.nexaris.lockdown"
#define LOCKDOWN_DISABLE_COMMAND_LINE_KEY     "disable-command-line"

typedef struct {
	NexarisPanelApplet        applet;

	GSettings         *settings;
	GSettings         *lockdown_settings;

	char              *name;
	char              *image;
	char              *command;
	int                n_frames;
	gdouble            speed;
	gboolean           rotate;

	NexarisPanelAppletOrient  orientation;

	GtkWidget         *frame_box;
	GtkWidget         *drawing_area;
	GtkRequisition     requisition;
	int                prev_width;
	int                prev_height;
	cairo_surface_t   *surface;
	gint               surface_width;
	gint               surface_height;

	guint              timeout;
	int                current_frame;
	gboolean           in_applet;

	GdkPixbuf         *pixbuf;

	GtkWidget         *preferences_dialog;
	GtkWidget         *name_entry;
	GtkWidget         *command_label;
	GtkWidget         *command_entry;
	GtkWidget         *preview_image;
	GtkWidget         *image_button;
	GtkWidget         *frames_spin;
	GtkWidget         *speed_spin;
	GtkWidget         *rotate_toggle;

	GtkWidget         *fortune_dialog;
	GtkWidget         *fortune_view;
	GtkWidget         *fortune_label;
	GtkWidget         *fortune_cmd_label;
	GtkTextBuffer	  *fortune_buffer;

	unsigned int       source_id;
	GIOChannel        *io_channel;

	gboolean           april_fools;
	gboolean           disposed;
} FishApplet;

typedef struct {
	NexarisPanelAppletClass klass;
} FishAppletClass;

static gboolean load_fish_image          (FishApplet *fish);
static void     update_pixmap            (FishApplet *fish);
static void     something_fishy_going_on (FishApplet *fish, const char *message);
static void     display_fortune_dialog   (FishApplet *fish);
static void     set_tooltip              (FishApplet *fish);
static void     apply_image_path         (FishApplet *fish, const char *path);
static void     fish_file_dialog_open    (FishApplet *fish);

static GType fish_applet_get_type (void);

static GObjectClass *parent_class;

static int fools_day        = 0;
static int fools_month      = 0;
static int fools_hour_start = 0;
static int fools_hour_end   = 0;

static char* get_image_path(FishApplet* fish)
{
	char *path;

	if (g_path_is_absolute (fish->image))
		path = g_strdup (fish->image);
	else
		path = g_strdup_printf ("%s/%s", FISH_ICONDIR, fish->image);

	return path;
}

static void show_help_error_dialog(FishApplet* fish, GError* error)
{
	GtkWidget *dialog;
	char      *primary;

	primary = g_markup_printf_escaped (
			_("Could not display help document '%s'"),
			"nexaris-fish");
	dialog = nexaris_panel_message_dialog_new (
			NULL,
			GTK_MESSAGE_ERROR,
			primary);

	nexaris_panel_message_dialog_set_secondary_text (
				dialog,
				error->message);
	nexaris_panel_dialog_add_button (Nexaris_PANEL_DIALOG (dialog),
				      _("_Close"), NULL, GTK_RESPONSE_CLOSE);
	g_signal_connect (dialog, "response",
			  G_CALLBACK (gtk_window_destroy),
			  NULL);

	g_free (primary);

	g_signal_connect (dialog, "response",
			  G_CALLBACK (gtk_window_destroy),
			  NULL);

	gtk_window_set_icon_name (GTK_WINDOW (dialog), FISH_ICON);
	gtk_window_set_display (GTK_WINDOW (dialog),
				gtk_widget_get_display (GTK_WIDGET (fish)));
	gtk_window_set_title (GTK_WINDOW (dialog),
			      _("Error displaying help document"));

	gtk_window_present (GTK_WINDOW (dialog));
}

static void show_help_finish(GObject* source, GAsyncResult* result, gpointer data)
{
	FishApplet *fish = FISH_APPLET (data);
	GError     *error = NULL;

	if (!gtk_uri_launcher_launch_finish (GTK_URI_LAUNCHER (source),
					     result, &error)) {
		if (!fish->disposed &&
		    !g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
			show_help_error_dialog (fish, error);
		g_error_free (error);
	}

	g_object_unref (source);
	g_object_unref (fish);
}

static void show_help(FishApplet* fish, const char* link_id)
{
	char           *uri;
	GtkUriLauncher *launcher;
#define FISH_HELP_DOC "nexaris-fish"

	if (link_id)
		uri = g_strdup_printf ("help:%s/%s", FISH_HELP_DOC, link_id);
	else
		uri = g_strdup_printf ("help:%s", FISH_HELP_DOC);

	launcher = gtk_uri_launcher_new (uri);
	g_object_ref (fish);
	gtk_uri_launcher_launch (launcher, NULL, NULL,
				 show_help_finish, fish);
	g_free (uri);
}

static void name_value_changed(GtkEntry* entry, FishApplet* fish)
{
	const char *text;

	text = gtk_editable_get_text (GTK_EDITABLE (entry));

	if (!text || !text [0])
		return;

	g_settings_set_string (fish->settings, FISH_NAME_KEY, text);
}

static void apply_image_path(FishApplet* fish, const char* path)
{
	char *image;
	char *path_gsettings;

	if (!path || !path[0])
		return;

	path_gsettings = get_image_path (fish);
	if (!strcmp (path, path_gsettings)) {
		g_free (path_gsettings);
		return;
	}
	g_free (path_gsettings);

	if (!strncmp (path, FISH_ICONDIR, strlen (FISH_ICONDIR))) {
		image = (char *) path + strlen (FISH_ICONDIR);
		while (*image && *image == G_DIR_SEPARATOR)
			image++;
	} else
		image = (char *) path;

	g_settings_set_string (fish->settings, FISH_IMAGE_KEY, image);
}

static void fish_file_dialog_finish(GObject* source, GAsyncResult* result, gpointer data)
{
	FishApplet *fish = FISH_APPLET (data);
	GFile      *file;
	GError     *error = NULL;
	char       *path;

	file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source), result, &error);
	if (file == NULL) {
		if (error != NULL &&
		    !g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
			g_warning ("Failed to choose fish image: %s", error->message);
		g_clear_error (&error);
		g_object_unref (fish);
		return;
	}

	if (fish->disposed) {
		g_object_unref (file);
		g_object_unref (fish);
		return;
	}

	path = g_file_get_path (file);
	if (path != NULL) {
		apply_image_path (fish, path);
		if (fish->image_button != NULL) {
			char *display_path = get_image_path (fish);
			gtk_button_set_label (GTK_BUTTON (fish->image_button),
					      display_path);
			g_free (display_path);
		}
		g_free (path);
	}

	g_object_unref (file);
	g_object_unref (fish);
}

static void fish_file_dialog_open(FishApplet* fish)
{
	GtkFileDialog *dialog;
	GtkFileFilter *filter;
	GListStore    *filters;
	GtkWidget     *parent;
	char          *path;
	GFile         *file;

	parent = gtk_widget_get_ancestor (GTK_WIDGET (fish), GTK_TYPE_WINDOW);

	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (dialog, _("Select an animation"));

	filter = gtk_file_filter_new ();
	gtk_file_filter_set_name (filter, _("Images"));
	gtk_file_filter_add_mime_type (filter, "image/*");

	filters = g_list_store_new (GTK_TYPE_FILE_FILTER);
	g_list_store_append (filters, filter);
	gtk_file_dialog_set_filters (dialog, G_LIST_MODEL (filters));
	gtk_file_dialog_set_default_filter (dialog, filter);
	g_object_unref (filters);

	path = get_image_path (fish);
	file = g_file_new_for_path (path);
	if (g_file_query_exists (file, NULL))
		gtk_file_dialog_set_initial_file (dialog, file);
	g_object_unref (file);
	g_free (path);

	g_object_ref (fish);
	gtk_file_dialog_open (dialog,
			      parent ? GTK_WINDOW (parent) : NULL,
			      NULL,
			      fish_file_dialog_finish,
			      fish);
	g_object_unref (dialog);
}

static void command_value_changed(GtkEntry* entry, FishApplet *fish)
{
	const char *text;

	text = gtk_editable_get_text (GTK_EDITABLE (entry));

	if (!text || !text [0]) {
		g_settings_set_string (fish->settings, FISH_COMMAND_KEY, "");
		return;
	}

	if (!strncmp (text, "ps ", 3)  ||
	    !strcmp  (text, "ps")      ||
	    !strncmp (text, "who ", 4) ||
	    !strcmp  (text, "who")     ||
	    !strcmp  (text, "uptime")  ||
	    !strncmp (text, "tail ", 5)) {
		static gboolean message_given = FALSE;
		const char *warning_format =
				_("Warning:  The command "
				  "appears to be something actually useful.\n"
				   "Since this is a useless applet, you "
				   "may not want to do this.\n"
				   "We strongly advise you against "
				   "using %s for anything\n"
				   "which would make the applet "
				   "\"practical\" or useful.");

		if (!message_given) {
			char *message = g_strdup_printf (warning_format, fish->name);
			something_fishy_going_on (fish, message);
			g_free (message);
			message_given = TRUE;
		}
	}

	g_settings_set_string (fish->settings, FISH_COMMAND_KEY, text);
}

static void n_frames_value_changed(GtkSpinButton* button, FishApplet* fish)
{
        g_settings_set_int (
			fish->settings,
			FISH_FRAMES_KEY,
			gtk_spin_button_get_value_as_int (button));
}

static void speed_value_changed (GtkSpinButton* button, FishApplet* fish)
{
        g_settings_set_double (
			fish->settings,
			FISH_SPEED_KEY,
			gtk_spin_button_get_value (button));
}

static void rotate_value_changed(GtkToggleButton* toggle, FishApplet* fish)
{
		g_settings_set_boolean (
			fish->settings,
			FISH_ROTATE_KEY,
			gtk_toggle_button_get_active (toggle));
}

static void setup_sensitivity(FishApplet* fish, GtkBuilder* builder, const char* wid, const char* label, const char* label_post, const char* key)
{
	GtkWidget *w;

	if (g_settings_is_writable (fish->settings, key)) {
		return;
	}

	w = GTK_WIDGET (gtk_builder_get_object (builder, wid));
	g_assert (w != NULL);
	gtk_widget_set_sensitive (w, FALSE);

	if (label != NULL) {
		w = GTK_WIDGET (gtk_builder_get_object (builder, label));
		g_assert (w != NULL);
		gtk_widget_set_sensitive (w, FALSE);
	}
	if (label_post != NULL) {
		w = GTK_WIDGET (gtk_builder_get_object (builder, label_post));
		g_assert (w != NULL);
		gtk_widget_set_sensitive (w, FALSE);
	}

}

static void image_button_clicked(GtkButton* button, FishApplet* fish)
{
	fish_file_dialog_open (fish);
}

static void help_button_clicked(GtkButton* button, FishApplet* fish)
{
	show_help (fish, "fish-settings");
}

static void display_preferences_dialog(FishApplet* fish)
{
	GtkBuilder    *builder;
	GtkWidget     *button;
	char          *path;

	if (fish->preferences_dialog) {
		gtk_window_set_display (GTK_WINDOW (fish->preferences_dialog),
					gtk_widget_get_display (GTK_WIDGET (fish)));
		gtk_window_present (GTK_WINDOW (fish->preferences_dialog));
		return;
	}

	builder = gtk_builder_new ();
	gtk_builder_set_translation_domain (builder, GETTEXT_PACKAGE);
	gtk_builder_add_from_resource (builder, FISH_RESOURCE_PATH "fish.ui", NULL);

	fish->preferences_dialog = GTK_WIDGET (gtk_builder_get_object (builder, "fish_preferences_dialog"));

	g_object_add_weak_pointer (G_OBJECT (fish->preferences_dialog),
				   (void**) &fish->preferences_dialog);

	gtk_window_set_icon_name (GTK_WINDOW (fish->preferences_dialog),
				  FISH_ICON);

	fish->name_entry = GTK_WIDGET (gtk_builder_get_object (builder, "name_entry"));
	gtk_editable_set_text (GTK_EDITABLE (fish->name_entry), fish->name);

	g_signal_connect (fish->name_entry, "changed",
			  G_CALLBACK (name_value_changed), fish);

	setup_sensitivity (fish, builder,
			   "name_entry" /* wid */,
			   "name_label" /* label */,
			   NULL /* label_post */,
			   FISH_NAME_KEY /* key */);

	fish->preview_image = GTK_WIDGET (gtk_builder_get_object (builder, "preview_image"));
	if (fish->pixbuf)
		panel_image_set_from_pixbuf (GTK_IMAGE (fish->preview_image),
					     fish->pixbuf);

	fish->image_button = GTK_WIDGET (gtk_builder_get_object (builder, "image_chooser"));
	path = get_image_path (fish);
	gtk_button_set_label (GTK_BUTTON (fish->image_button), path);
	g_free (path);

	g_signal_connect (fish->image_button, "clicked",
			  G_CALLBACK (image_button_clicked), fish);

	setup_sensitivity (fish, builder,
			   "image_chooser" /* wid */,
			   "image_label" /* label */,
			   NULL /* label_post */,
			   FISH_IMAGE_KEY /* key */);

	fish->command_label = GTK_WIDGET (gtk_builder_get_object (builder, "command_label"));
	fish->command_entry = GTK_WIDGET (gtk_builder_get_object (builder, "command_entry"));
	gtk_editable_set_text (GTK_EDITABLE (fish->command_entry), fish->command);

	g_signal_connect (fish->command_entry, "changed",
			  G_CALLBACK (command_value_changed), fish);

	setup_sensitivity (fish, builder,
			   "command_entry" /* wid */,
			   "command_label" /* label */,
			   NULL /* label_post */,
			   FISH_COMMAND_KEY /* key */);

	if (g_settings_get_boolean (fish->lockdown_settings, LOCKDOWN_DISABLE_COMMAND_LINE_KEY)) {
		gtk_widget_set_sensitive (fish->command_label, FALSE);
		gtk_widget_set_sensitive (fish->command_entry, FALSE);
	}

	fish->frames_spin = GTK_WIDGET (gtk_builder_get_object (builder, "frames_spin"));
	gtk_spin_button_set_value (GTK_SPIN_BUTTON (fish->frames_spin),
				   fish->n_frames);

	g_signal_connect (fish->frames_spin, "value-changed",
			  G_CALLBACK (n_frames_value_changed), fish);

	setup_sensitivity (fish, builder,
			   "frames_spin" /* wid */,
			   "frames_label" /* label */,
			   "frames_post_label" /* label_post */,
			   FISH_FRAMES_KEY /* key */);

	fish->speed_spin = GTK_WIDGET (gtk_builder_get_object (builder, "speed_spin"));
	gtk_spin_button_set_value (GTK_SPIN_BUTTON (fish->speed_spin), fish->speed);

	g_signal_connect (fish->speed_spin, "value-changed",
			  G_CALLBACK (speed_value_changed), fish);

	setup_sensitivity (fish, builder,
			   "speed_spin" /* wid */,
			   "speed_label" /* label */,
			   "speed_post_label" /* label_post */,
			   FISH_SPEED_KEY /* key */);

	fish->rotate_toggle = GTK_WIDGET (gtk_builder_get_object (builder, "rotate_toggle"));
	gtk_toggle_button_set_active (
		GTK_TOGGLE_BUTTON (fish->rotate_toggle), fish->rotate);

	g_signal_connect (fish->rotate_toggle, "toggled",
			  G_CALLBACK (rotate_value_changed), fish);

	setup_sensitivity (fish, builder,
			   "rotate_toggle" /* wid */,
			   NULL /* label */,
			   NULL /* label_post */,
			   FISH_ROTATE_KEY /* key */);

	g_signal_connect (GTK_WIDGET (gtk_builder_get_object (builder, "help_button")),
			  "clicked",
			  G_CALLBACK (help_button_clicked), fish);

	button = GTK_WIDGET (gtk_builder_get_object (builder, "done_button"));
        g_signal_connect_swapped (button, "clicked",
				  (GCallback) gtk_window_destroy,
				  fish->preferences_dialog);

	gtk_window_set_display (GTK_WINDOW (fish->preferences_dialog),
			gtk_widget_get_display (GTK_WIDGET (fish)));
	gtk_window_set_resizable (GTK_WINDOW (fish->preferences_dialog), FALSE);
	gtk_window_present (GTK_WINDOW (fish->preferences_dialog));

	g_object_unref (builder);
}

static void display_help_dialog(GSimpleAction* action, GVariant* param, FishApplet* fish)
{
	show_help(fish, NULL);
}

static void display_about_dialog(GSimpleAction* action, GVariant* param, FishApplet* fish)
{
	const char* author_format = _("%s the Fish");
	const char* about_format = _("%s has no use what-so-ever. "
				     "It only takes up disk space and "
				     "compilation time, and if loaded it also "
				     "takes up precious panel space and "
				     "memory. Anybody found using it should be "
				     "promptly sent for a psychiatric "
				     "evaluation.");
	const char* documenters [] = {
		"Telsa Gwynne <hobbit@aloss.ukuu.org.uk>",
		"Sun GNOME Documentation Team <gdocteam@sun.com>",
          	NULL
	};

	char* authors[3];
	char* descr;

	authors[0] = g_strdup_printf(author_format, fish->name);
	authors[1] = _("(with minor help from George)");
	authors[2] = NULL;

	descr = g_strdup_printf(about_format, fish->name);

	GtkWidget *about = g_object_new (GTK_TYPE_ABOUT_DIALOG,
		"program-name", _("Fish"),
		"title", _("About Fish"),
		"authors", authors,
		"comments", descr,
		"copyright", _("Copyright \xc2\xa9 1998-2002 Free Software Foundation, Inc.\n"
		               "Copyright \xc2\xa9 2002-2005 Vincent Untz\n"
		               "Copyright \xc2\xa9 2012-2021 Nexaris developers"),
		"documenters", documenters,
		"logo-icon-name", FISH_ICON,
		"translator-credits", _("translator-credits"),
		"version", VERSION, /* "3.4.7.4ac19" */
		"website", PACKAGE_URL,
		NULL);

	g_signal_connect_swapped (about, "response",
	                          G_CALLBACK (gtk_window_destroy), about);
	gtk_window_present (GTK_WINDOW (about));
	g_free(descr);
	g_free(authors[0]);
}

static void set_ally_name_desc(GtkWidget* widget, FishApplet* fish)
{
	const char *name_format = _("%s the Fish");
	const char *desc_format = _("%s the Fish, a contemporary oracle");
	char       *desc, *name;

	if (gtk_accessible_get_at_context (GTK_ACCESSIBLE (widget)) == NULL)
		return;

	name = g_strdup_printf (name_format, fish->name);
	gtk_accessible_update_property (GTK_ACCESSIBLE (widget),
					GTK_ACCESSIBLE_PROPERTY_LABEL,
					name, -1);
	g_free (name);

	desc = g_strdup_printf (desc_format, fish->name);
	gtk_accessible_update_property (GTK_ACCESSIBLE (widget),
					GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
					desc, -1);
	g_free (desc);
}

static void something_fishy_going_on(FishApplet* fish, const char* message)
{
	GtkWidget *dialog;

	dialog = nexaris_panel_message_dialog_new (NULL,
					 GTK_MESSAGE_ERROR,
					 message);
	nexaris_panel_dialog_add_button (Nexaris_PANEL_DIALOG (dialog),
				      _("_Close"), NULL, GTK_RESPONSE_CLOSE);

	g_signal_connect (dialog, "response",
			  G_CALLBACK (gtk_window_destroy),
			  NULL);

	gtk_window_set_icon_name (GTK_WINDOW (dialog), FISH_ICON);
	gtk_window_set_resizable (GTK_WINDOW (dialog), FALSE);
	gtk_window_set_display (GTK_WINDOW (dialog),
				gtk_widget_get_display (GTK_WIDGET (fish)));
	gtk_window_present (GTK_WINDOW (dialog));
}

static gboolean locate_fortune_command (FishApplet* fish, int* argcp, char*** argvp)
{
	char *prog = NULL;

	if (fish->command
	    && g_shell_parse_argv (fish->command, argcp, argvp, NULL)) {
		prog = g_find_program_in_path ((*argvp)[0]);
		if (prog) {
			g_free (prog);
			return TRUE;
		}

		g_strfreev (*argvp);
	}

	prog = g_find_program_in_path ("fortune");
	if (prog) {
		g_free (prog);
		if (g_shell_parse_argv ("fortune", argcp, argvp, NULL))
			return FALSE;
	}

	if (g_file_test ("/usr/games/fortune", G_FILE_TEST_IS_EXECUTABLE)
	    && g_shell_parse_argv ("/usr/games/fortune", argcp, argvp, NULL))
		return FALSE;

	something_fishy_going_on (fish,
				  _("Unable to locate the command to execute"));
	*argvp = NULL;
	return FALSE;
}

#define FISH_RESPONSE_SPEAK 1
static inline void fish_close_channel(FishApplet* fish)
{
	if (fish->io_channel) {
		g_io_channel_shutdown (fish->io_channel, TRUE, NULL);
		g_io_channel_unref (fish->io_channel);
	}
	fish->io_channel = NULL;
}

static void handle_fortune_response(GtkWidget* widget, int id, FishApplet* fish)
{
	if (id == FISH_RESPONSE_SPEAK)
		display_fortune_dialog (fish);
	else {
		/* if there is still a pipe, close it: if we hide the widget,
		 * the * output can't be seen */
		if (fish->source_id)
			g_source_remove (fish->source_id);
		fish->source_id = 0;
		fish_close_channel (fish);
		gtk_widget_set_visible (fish->fortune_dialog, FALSE);
	}
}

static void update_fortune_dialog(FishApplet* fish)
{
	char *label_text;
	char *text;

	if (!fish->fortune_dialog || !fish->name)
		return;

	/* xgettext:no-c-format */
	text = g_strdup_printf (_("%s the Fish"), fish->name);
	gtk_window_set_title (GTK_WINDOW (fish->fortune_dialog), text);
	g_free (text);

	/* xgettext:no-c-format */
	label_text = g_strdup_printf (_("%s the Fish Says:"), fish->name);

	text = g_markup_printf_escaped ("<big><big>%s</big></big>", label_text);
	gtk_label_set_markup (GTK_LABEL (fish->fortune_label), text);
	g_free (text);

	g_free (label_text);

	set_ally_name_desc (fish->fortune_view, fish);
}

static void insert_fortune_text(FishApplet* fish, const char* text)
{
	GtkTextIter iter;

	gtk_text_buffer_get_iter_at_offset (fish->fortune_buffer, &iter, -1);

	gtk_text_buffer_insert_with_tags_by_name (fish->fortune_buffer, &iter,
						  text, -1, "monospace_tag",
						  NULL);
}

static void clear_fortune_text(FishApplet* fish)
{
	GtkTextIter begin, end;

	gtk_text_buffer_get_iter_at_offset (fish->fortune_buffer, &begin, 0);
	gtk_text_buffer_get_iter_at_offset (fish->fortune_buffer, &end, -1);

	gtk_text_buffer_delete (fish->fortune_buffer, &begin, &end);
	gtk_text_buffer_remove_tag_by_name (fish->fortune_buffer,
					    "monospace_tag", &begin, &end);

	/* insert an empty line */
	insert_fortune_text (fish, "\n");
}

static gboolean fish_read_output(GIOChannel* source, GIOCondition condition, gpointer data)
{
	char        output[4096];
	gsize       bytes_read;
	GError     *error = NULL;
	GIOStatus   status;
	FishApplet *fish;

	fish = (FishApplet *) data;

	if (!(condition & G_IO_IN)) {
		fish->source_id = 0;
		fish_close_channel (fish);
		return FALSE;
	}

	status = g_io_channel_read_chars (source, output, 4096, &bytes_read,
					  &error);

	if (error) {
		char *message;

		message = g_strdup_printf (_("Unable to read output from command\n\nDetails: %s"),
					   error->message);
		something_fishy_going_on (fish, message);
		g_free (message);
		g_error_free (error);
		fish->source_id = 0;
		fish_close_channel (fish);
		return FALSE;
	}

	if (status == G_IO_STATUS_AGAIN)
		return TRUE;

	if (bytes_read > 0) {
		char *utf8_output;

		/* The output is not guarantied to be in UTF-8 format, most
		 * likely it's just in ASCII-7 or in the user locale
		 */
		if (!g_utf8_validate (output, -1, NULL))
			utf8_output = g_locale_to_utf8 (output, bytes_read,
							NULL, NULL, NULL);
		else
			utf8_output = g_strndup (output, bytes_read);

		if (utf8_output)
			insert_fortune_text (fish, utf8_output);

		g_free (utf8_output);
	}

	if (status == G_IO_STATUS_EOF) {
		fish->source_id = 0;
		fish_close_channel (fish);
	}
	return (status != G_IO_STATUS_EOF);
}

/*
 * Set the DISPLAY variable, to be use by g_spawn_async.
 */
static void
set_environment (gpointer display)
{
	g_setenv ("DISPLAY", display, TRUE);
}

static void display_fortune_dialog(FishApplet* fish)
{
	GError      *error = NULL;
	gboolean     user_command;
	int          output;
	const char  *charset;
	int          argc;
	char       **argv;
	GdkDisplay  *display;
	char        *display_name;

	/* if there is still a pipe, close it */
	if (fish->source_id)
		g_source_remove (fish->source_id);
	fish->source_id = 0;
	fish_close_channel (fish);

	user_command = locate_fortune_command (fish, &argc, &argv);
	if (!argv)
		return;

	if (!fish->fortune_dialog) {
		GtkWidget *scrolled;
		GtkWidget *vbox;
		GdkMonitor *monitor;
		GdkRectangle monitor_geom;

		fish->fortune_dialog = nexaris_panel_dialog_new (NULL, "");

		nexaris_panel_dialog_add_button (Nexaris_PANEL_DIALOG (fish->fortune_dialog),
					      _("_Speak again"), NULL,
					      FISH_RESPONSE_SPEAK);

		nexaris_panel_dialog_add_button (Nexaris_PANEL_DIALOG (fish->fortune_dialog),
					      _("_Close"), "window-close",
					      GTK_RESPONSE_CLOSE);

		gtk_window_set_icon_name (GTK_WINDOW (fish->fortune_dialog),
					  FISH_ICON);

		nexaris_panel_dialog_set_default_response (
			Nexaris_PANEL_DIALOG (fish->fortune_dialog), GTK_RESPONSE_CLOSE);

		g_signal_connect (fish->fortune_dialog, "close-request",
				  G_CALLBACK (gtk_window_destroy), NULL);
		g_signal_connect (fish->fortune_dialog, "response",
				  G_CALLBACK (handle_fortune_response), fish);

		{
			GdkSurface *surface = NULL;
			GtkNative  *native;

			native = gtk_widget_get_native (GTK_WIDGET (fish));
			if (native != NULL)
				surface = gtk_native_get_surface (native);

			monitor = NULL;
			if (surface != NULL)
				monitor = gdk_display_get_monitor_at_surface (
					gtk_widget_get_display (GTK_WIDGET (fish)), surface);
			if (monitor == NULL) {
				GListModel *monitors;

				monitors = gdk_display_get_monitors (
					gtk_widget_get_display (GTK_WIDGET (fish)));
				if (g_list_model_get_n_items (monitors) > 0)
					monitor = g_list_model_get_item (monitors, 0);
			}
			if (monitor != NULL)
				gdk_monitor_get_geometry (monitor, &monitor_geom);
			else {
				monitor_geom.width = 1024;
				monitor_geom.height = 768;
			}
		}
		gtk_window_set_default_size (GTK_WINDOW (fish->fortune_dialog),
					     MIN (600, monitor_geom.width  * 0.9),
					     MIN (350, monitor_geom.height * 0.9));

		fish->fortune_view = gtk_text_view_new ();
		gtk_text_view_set_editable (GTK_TEXT_VIEW (fish->fortune_view), FALSE);
		gtk_text_view_set_cursor_visible (GTK_TEXT_VIEW (fish->fortune_view), FALSE);
		gtk_text_view_set_left_margin (GTK_TEXT_VIEW (fish->fortune_view), 10);
		gtk_text_view_set_right_margin (GTK_TEXT_VIEW (fish->fortune_view), 10);
		fish->fortune_buffer =
			gtk_text_view_get_buffer (GTK_TEXT_VIEW (fish->fortune_view));

		gtk_text_buffer_create_tag (GTK_TEXT_BUFFER (fish->fortune_buffer),
					    "monospace_tag", "family",
					    "Monospace", NULL);

		scrolled = gtk_scrolled_window_new ();
		gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
						GTK_POLICY_AUTOMATIC,
						GTK_POLICY_AUTOMATIC);

		gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled),
					       fish->fortune_view);

		fish->fortune_label = gtk_label_new ("");
		gtk_label_set_ellipsize (GTK_LABEL (fish->fortune_label),
					 PANGO_ELLIPSIZE_MIDDLE);
		fish->fortune_cmd_label = gtk_label_new ("");
		gtk_label_set_xalign (GTK_LABEL (fish->fortune_cmd_label), 0.0);
		gtk_label_set_yalign (GTK_LABEL (fish->fortune_cmd_label), 0.5);

		vbox = nexaris_panel_dialog_get_content (Nexaris_PANEL_DIALOG (fish->fortune_dialog));
		gtk_box_append (GTK_BOX (vbox),
				fish->fortune_label);

		gtk_box_append (GTK_BOX (vbox),
				scrolled);

		gtk_box_append (GTK_BOX (vbox),
				fish->fortune_cmd_label);

		update_fortune_dialog (fish);

		gtk_widget_set_visible (scrolled, TRUE);
		gtk_widget_set_visible (fish->fortune_view, TRUE);
		gtk_widget_set_visible (fish->fortune_label, TRUE);
	}

	if (!user_command) {
		char *command;
		char * text;

		command = g_markup_printf_escaped ("<tt>%s</tt>", argv[0]);
		text = g_strdup_printf (_("The configured command is not "
					  "working and has been replaced by: "
					  "%s"), command);
		gtk_label_set_markup (GTK_LABEL (fish->fortune_cmd_label),
				      text);
		g_free (command);
		g_free (text);
		gtk_widget_set_visible (fish->fortune_cmd_label, TRUE);
	} else {
		gtk_widget_set_visible (fish->fortune_cmd_label, FALSE);
	}

	clear_fortune_text (fish);

	display = gtk_widget_get_display (GTK_WIDGET (fish));
	display_name = g_strdup (gdk_display_get_name (display));
	g_spawn_async_with_pipes (NULL, /* working directory */
							  argv,
							  NULL, /* envp */
							  G_SPAWN_SEARCH_PATH|G_SPAWN_STDERR_TO_DEV_NULL,
							  set_environment,
							  &display_name,
							  NULL, /* child pid */
							  NULL, /* stdin */
							  &output,
							  NULL, /* stderr */
							  &error);
	g_free (display_name);

	if (error) {
		char *message;

		message = g_strdup_printf (_("Unable to execute '%s'\n\nDetails: %s"),
					   argv[0], error->message);
		something_fishy_going_on (fish, message);
		g_free (message);
		g_error_free (error);
		g_strfreev (argv);
		return;
	}

	fish->io_channel = g_io_channel_unix_new (output);
	/* set the correct encoding if the locale is not using UTF-8 */
	if (!g_get_charset (&charset))
		g_io_channel_set_encoding(fish->io_channel, charset, &error);
	if (error) {
		char *message;

		message = g_strdup_printf (_("Unable to read from '%s'\n\nDetails: %s"),
					   argv[0], error->message);
		something_fishy_going_on (fish, message);
		g_free (message);
		g_error_free (error);
		g_strfreev (argv);
		return;
	}

	g_strfreev (argv);

	fish->source_id = g_io_add_watch (fish->io_channel,
					  G_IO_IN|G_IO_ERR|G_IO_HUP|G_IO_NVAL,
					  fish_read_output, fish);

	gtk_window_set_display (GTK_WINDOW (fish->fortune_dialog),
				gtk_widget_get_display (GTK_WIDGET (fish)));
	gtk_window_present (GTK_WINDOW (fish->fortune_dialog));
}

static void name_changed_notify(GSettings* settings, gchar* key, FishApplet* fish)
{
	char *value;

	value = g_settings_get_string (settings, key);

	if (!value || *value == '\0' || (fish->name && !strcmp (fish->name, value))) {
		g_free (value);
		return;
	}

	g_free (fish->name);
	fish->name = g_strdup (value);

	update_fortune_dialog (fish);
	set_tooltip (fish);
	set_ally_name_desc (GTK_WIDGET (fish), fish);

	if (fish->name_entry &&
	    strcmp (gtk_editable_get_text (GTK_EDITABLE (fish->name_entry)), fish->name))
		gtk_editable_set_text (GTK_EDITABLE (fish->name_entry), fish->name);

	g_free (value);
}

static void image_changed_notify(GSettings* settings, gchar* key, FishApplet* fish)
{
	char *value;

	value = g_settings_get_string (settings, key);

	if (!value || *value == '\0' || (fish->image && !strcmp (fish->image, value))) {
		g_free (value);
		return;
	}

	g_free (fish->image);
	fish->image = g_strdup (value);

	load_fish_image (fish);
	update_pixmap (fish);

	if (fish->image_button != NULL) {
		char *path_gsettings;

		path_gsettings = get_image_path (fish);
		gtk_button_set_label (GTK_BUTTON (fish->image_button),
				      path_gsettings);
		g_free (path_gsettings);
	}

	g_free (value);
}

static void command_changed_notify(GSettings* settings, gchar* key, FishApplet* fish)
{
	char *value;

	value = g_settings_get_string (settings, key);

	if (!value || *value == '\0' || (fish->command && !strcmp (fish->command, value))) {
		g_free (value);
		return;
	}

	g_free (fish->command);
	fish->command = g_strdup (value);

	if (fish->command_entry &&
	    strcmp (gtk_editable_get_text (GTK_EDITABLE (fish->command_entry)), fish->command))
		gtk_editable_set_text (GTK_EDITABLE (fish->command_entry), fish->command);

	g_free (value);
}

static void n_frames_changed_notify(GSettings* settings, gchar* key, FishApplet* fish)
{
	int value;

	value = g_settings_get_int (settings, key);

	if (fish->n_frames == value)
		return;

	fish->n_frames = value;

	if (fish->n_frames <= 0)
		fish->n_frames = 1;

	update_pixmap (fish);

	if (fish->frames_spin &&
	    gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (fish->frames_spin)) != fish->n_frames)
		gtk_spin_button_set_value (GTK_SPIN_BUTTON (fish->frames_spin), fish->n_frames);
}

static char* get_location(void)
{
	static char  location [256];
	char        *buffer;
	FILE        *zone;
	int          i, len, count;

	/* Old method : works for glibc < 2.2 */
	zone = fopen("/etc/timezone", "r");
	if (zone) {
		count = fscanf (zone, "%255s", location);
		fclose (zone);
		/* if we could read it, we return what we got */
		if (count == 1)
			return location;
	}

	/* New method : works for glibc 2.2 */
	/* FIXME: this is broken for many distros, see the clock code */
	buffer = g_file_read_link ("/etc/localtime", NULL);
	if (!buffer)
		return NULL;

	len = strlen (buffer);
	for (i = len, count = 0; (i > 0) && (count != 2); i--)
		if (buffer [i] == '/')
			count++;

	if (count != 2) {
		g_free (buffer);
		return NULL;
	}

	memcpy (location, &buffer [i + 2], len - i - 2);
	g_free (buffer);

	return location;
}

static void init_fools_day(void)
{
	const char *spanish_timezones [] = {
		"Europe/Madrid",
		"Africa/Ceuta",
		"Atlantic/Canary",
		"America/Mexico_City",
		"Mexico/BajaSur",
		"Mexico/BajaNorte",
		"Mexico/General",
		NULL
	};
	char *location;
	int  i;

	if (!(location = get_location ()))
		return;

	fools_day        = 1;  /* 1st */
	fools_month      = 3;  /* April */
	fools_hour_start = 0;  /* Midnight */
	fools_hour_end   = 12; /* Apparently jokes should stop at midday */

	for (i = 0; spanish_timezones [i]; i++)
		if (!g_ascii_strcasecmp (spanish_timezones [i], location)) {
			/* Hah!, We are in Spain or Mexico
			 * Spanish fool's day is 28th December
			 */
			fools_day = 28;
			fools_month = 11;
			return;
		}
}

static void check_april_fools(FishApplet* fish)
{
	struct tm *tm;
	time_t     now;

	time (&now);
	tm = localtime (&now);

	if (fish->april_fools &&
	    (tm->tm_mon  != fools_month ||
	     tm->tm_mday != fools_day   ||
	     tm->tm_hour >= fools_hour_end)) {
		fish->april_fools = FALSE;
		update_pixmap (fish);
	} else if (tm->tm_mon  == fools_month    &&
		 tm->tm_mday == fools_day        &&
		 tm->tm_hour >= fools_hour_start &&
		 tm->tm_hour < fools_hour_end) {
		fish->april_fools = TRUE;
		update_pixmap (fish);
	}
}

static gboolean timeout_handler(gpointer data)
{
	FishApplet *fish = (FishApplet *) data;

	check_april_fools (fish);

	if (fish->april_fools)
		return TRUE;

	fish->current_frame++;
	if (fish->current_frame >= fish->n_frames)
		fish->current_frame = 0;

	gtk_widget_queue_draw (fish->drawing_area);

	return TRUE;
}

static void setup_timeout(FishApplet *fish)
{
	if (fish->timeout)
		g_source_remove (fish->timeout);

	fish->timeout = g_timeout_add (fish->speed * 1000,
				       timeout_handler,
				       fish);
}

static void speed_changed_notify(GSettings* settings, gchar* key, FishApplet* fish)
{
	gdouble value;

	value = g_settings_get_double (settings, key);

	if (fish->speed == value)
		return;
	fish->speed = value;

	setup_timeout (fish);

	if (fish->speed_spin &&
	    gtk_spin_button_get_value (GTK_SPIN_BUTTON (fish->frames_spin)) != fish->speed)
		gtk_spin_button_set_value (GTK_SPIN_BUTTON (fish->speed_spin), fish->speed);
}

static void rotate_changed_notify(GSettings* settings, gchar* key, FishApplet* fish)
{
	gboolean value;

	value = g_settings_get_boolean (settings, key);

	if (fish->rotate == value)
		return;
	fish->rotate = value;

	if (fish->orientation == Nexaris_PANEL_APPLET_ORIENT_LEFT ||
	    fish->orientation == Nexaris_PANEL_APPLET_ORIENT_RIGHT)
		update_pixmap (fish);

	if (fish->rotate_toggle &&
	    gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (fish->rotate_toggle)) != fish->rotate)
		gtk_toggle_button_set_active (
			GTK_TOGGLE_BUTTON (fish->rotate_toggle), fish->rotate);
}

static void fish_disable_commande_line_notify(GSettings* settings, gchar* key, FishApplet* fish)
{
	gboolean locked_down;

	locked_down = !g_settings_get_boolean (settings, key);

	if (fish->command_label != NULL)
		gtk_widget_set_sensitive (fish->command_label, locked_down);
	if (fish->command_entry != NULL)
		gtk_widget_set_sensitive (fish->command_entry, locked_down);
}

static void setup_gsettings(FishApplet* fish)
{
	NexarisPanelApplet *applet = (NexarisPanelApplet *) fish;

	fish->settings = nexaris_panel_applet_settings_new (applet, FISH_SCHEMA);
	fish->lockdown_settings = g_settings_new (LOCKDOWN_SCHEMA);

	g_signal_connect (fish->settings,
					  "changed::" FISH_NAME_KEY,
					  G_CALLBACK (name_changed_notify),
					  fish);
	g_signal_connect (fish->settings,
					  "changed::" FISH_IMAGE_KEY,
					  G_CALLBACK (image_changed_notify),
					  fish);
	g_signal_connect (fish->settings,
					  "changed::" FISH_COMMAND_KEY,
					  G_CALLBACK (command_changed_notify),
					  fish);
	g_signal_connect (fish->settings,
					  "changed::" FISH_FRAMES_KEY,
					  G_CALLBACK (n_frames_changed_notify),
					  fish);
	g_signal_connect (fish->settings,
					  "changed::" FISH_SPEED_KEY,
					  G_CALLBACK (speed_changed_notify),
					  fish);
	g_signal_connect (fish->settings,
					  "changed::" FISH_ROTATE_KEY,
					  G_CALLBACK (rotate_changed_notify),
					  fish);
	g_signal_connect (fish->lockdown_settings,
					  "changed::" LOCKDOWN_DISABLE_COMMAND_LINE_KEY,
					  G_CALLBACK (fish_disable_commande_line_notify),
					  fish);
}

static gboolean load_fish_image(FishApplet* fish)
{
	GdkPixbuf *pixbuf;
	GError    *error = NULL;
	char      *path = NULL;

	if (!fish->image)
		return FALSE;

	path = get_image_path (fish);

	pixbuf = gdk_pixbuf_new_from_file (path, &error);
	if (error) {
		g_warning ("Cannot load '%s': %s", path, error->message);
		g_error_free (error);
		g_free (path);
		return FALSE;
	}

	if (fish->pixbuf)
		g_object_unref (fish->pixbuf);
	fish->pixbuf = pixbuf;

	if (fish->preview_image)
		panel_image_set_from_pixbuf (GTK_IMAGE (fish->preview_image),
					     fish->pixbuf);

	g_free (path);

	return TRUE;
}

static gboolean
update_pixmap_in_idle (gpointer data)
{
	FishApplet *fish = FISH_APPLET (data);

	if (fish->disposed)
	{
		g_object_unref (fish);
		return FALSE;
	}

	update_pixmap (fish);
	g_object_unref (fish);
	return FALSE;
}

static void update_pixmap(FishApplet* fish)
{
	GtkWidget     *widget;
	GtkRequisition prev_requisition;
	int            widget_width;
	int            widget_height;
	int            width  = -1;
	int            height = -1;
	int            pixbuf_width = -1;
	int            pixbuf_height = -1;
	gboolean       rotate = FALSE;
	cairo_t       *cr;
	cairo_matrix_t matrix;
	cairo_pattern_t *pattern;

	if (fish->disposed || fish->drawing_area == NULL)
		return;

	widget = fish->drawing_area;
	widget_width = gtk_widget_get_width (widget);
	widget_height = gtk_widget_get_height (widget);

	if (!gtk_widget_get_realized (widget) ||
	    widget_width <= 0 ||
	    widget_height <= 0)
		return;

	if (!fish->pixbuf && !load_fish_image (fish))
		return;

	if (fish->rotate &&
	    (fish->orientation == Nexaris_PANEL_APPLET_ORIENT_LEFT ||
	     fish->orientation == Nexaris_PANEL_APPLET_ORIENT_RIGHT))
		rotate = TRUE;

	pixbuf_width  = gdk_pixbuf_get_width  (fish->pixbuf);
	pixbuf_height = gdk_pixbuf_get_height (fish->pixbuf);

	prev_requisition = fish->requisition;

	if (fish->orientation == Nexaris_PANEL_APPLET_ORIENT_UP ||
	    fish->orientation == Nexaris_PANEL_APPLET_ORIENT_DOWN) {
		height = widget_height;
		width  = pixbuf_width * ((gdouble) height / pixbuf_height);
		fish->requisition.width = width / fish->n_frames;
		fish->requisition.height = height;
	} else {
		if (!rotate) {
			width = widget_width * fish->n_frames;
			height = pixbuf_height * ((gdouble) width / pixbuf_width);
			fish->requisition.width = widget_width;
			fish->requisition.height = height;
		} else {
			width = widget_width;
			height = pixbuf_width * ((gdouble) width / pixbuf_height);
			fish->requisition.width = width;
			fish->requisition.height = height / fish->n_frames;
		}
	}

	if (prev_requisition.width  != fish->requisition.width ||
	    prev_requisition.height != fish->requisition.height) {
		gtk_widget_set_size_request (widget,
					     fish->requisition.width,
					     fish->requisition.height);
		}

	g_assert (width != -1 && height != -1);

	if (width == 0 || height == 0)
		return;

	if (fish->surface)
		cairo_surface_destroy (fish->surface);
	fish->surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
						     width, height);
	fish->surface_width = width;
	fish->surface_height = height;

	gtk_widget_queue_resize (widget);

	g_assert (pixbuf_width != -1 && pixbuf_height != -1);

	cr = cairo_create (fish->surface);

	cairo_set_source_rgb (cr, 1, 1, 1);
	cairo_paint (cr);

	panel_gdk_cairo_set_source_pixbuf (cr, fish->pixbuf, 0, 0);
	pattern = cairo_get_source (cr);
	cairo_pattern_set_filter (pattern, CAIRO_FILTER_BEST);

	cairo_matrix_init_identity (&matrix);

	if (fish->april_fools) {
		cairo_matrix_translate (&matrix,
					pixbuf_width - 1, pixbuf_height - 1);
		cairo_matrix_rotate (&matrix, G_PI);
	}

	if (rotate) {
		if (fish->orientation == Nexaris_PANEL_APPLET_ORIENT_RIGHT) {
			cairo_matrix_translate (&matrix, pixbuf_width - 1, 0);
			cairo_matrix_rotate (&matrix, G_PI_2);
		} else {
			cairo_matrix_translate (&matrix, 0, pixbuf_height - 1);
			cairo_matrix_rotate (&matrix, G_PI * 1.5);
		}
		cairo_matrix_scale (&matrix,
				    (double) (pixbuf_height - 1) / width,
				    (double) (pixbuf_width - 1) / height);
	} else {
		cairo_matrix_scale (&matrix,
				    (double) (pixbuf_width - 1) / width,
				    (double) (pixbuf_height - 1) / height);
	}

	cairo_pattern_set_matrix (pattern, &matrix);

	cairo_rectangle (cr, 0, 0, width, height);
	cairo_fill (cr);

	if (fish->april_fools) {
		cairo_set_source_rgb (cr, 1, 0.5, 0);
		cairo_paint_with_alpha (cr, 0.25);
	}

	cairo_destroy (cr);
}

static void fish_applet_snapshot(GtkWidget* widget, GtkSnapshot* snapshot, FishApplet* fish)
{
	graphene_rect_t bounds;
	cairo_t        *cr;
	int             width, height;
	int             src_x, src_y;

	if (fish->surface == NULL)
		return;

	g_assert (fish->n_frames > 0);

	width = fish->surface_width;
	height = fish->surface_height;
	src_x = 0;
	src_y = 0;

	if (fish->rotate) {
		if (fish->orientation == Nexaris_PANEL_APPLET_ORIENT_RIGHT)
			src_y += ((height * (fish->n_frames - 1 - fish->current_frame)) / fish->n_frames);
		else if (fish->orientation == Nexaris_PANEL_APPLET_ORIENT_LEFT)
			src_y += ((height * fish->current_frame) / fish->n_frames);
		else
			src_x += ((width * fish->current_frame) / fish->n_frames);
	} else
		src_x += ((width * fish->current_frame) / fish->n_frames);

	bounds = GRAPHENE_RECT_INIT (0, 0,
				     gtk_widget_get_width (widget),
				     gtk_widget_get_height (widget));
	cr = gtk_snapshot_append_cairo (snapshot, &bounds);

	cairo_save (cr);
	cairo_set_source_surface (cr, fish->surface, -src_x, -src_y);
	cairo_paint (cr);
	cairo_restore (cr);

	cairo_destroy (cr);
}

static void fish_applet_resize(GtkDrawingArea* area, int width, int height, FishApplet* fish)
{
	if (width == fish->prev_width && height == fish->prev_height)
		return;

	fish->prev_width = width;
	fish->prev_height = height;
	g_object_ref (fish);
	g_idle_add (update_pixmap_in_idle, fish);
}

static void fish_applet_change_orient(NexarisPanelApplet* applet, NexarisPanelAppletOrient orientation)
{
	FishApplet *fish = (FishApplet *) applet;

	if (fish->orientation == orientation)
		return;

	fish->orientation = orientation;

	if (fish->surface)
		update_pixmap (fish);
}

static void change_water(FishApplet* fish)
{
	GtkWidget *dialog;

	dialog = nexaris_panel_message_dialog_new (
			NULL, GTK_MESSAGE_INFO,
			_("The water needs changing"));
	nexaris_panel_message_dialog_set_secondary_text (dialog,
						      _("Look at today's date!"));
	nexaris_panel_dialog_add_button (Nexaris_PANEL_DIALOG (dialog),
				      _("_OK"), NULL, GTK_RESPONSE_OK);
	g_signal_connect (dialog, "response",
			  G_CALLBACK (gtk_window_destroy),
			  NULL);
	gtk_window_set_icon_name (GTK_WINDOW (dialog), FISH_ICON);
	gtk_window_set_display (GTK_WINDOW (dialog),
				gtk_widget_get_display (GTK_WIDGET (fish)));

	gtk_window_present (GTK_WINDOW (dialog));

	g_signal_connect (dialog, "response",
			  G_CALLBACK (gtk_window_destroy), NULL);
}

static gboolean handle_keypress(GtkEventControllerKey* controller, guint keyval, guint keycode, GdkModifierType state, FishApplet* fish)
{
	switch (keyval) {
	case GDK_KEY_space:
	case GDK_KEY_KP_Space:
	case GDK_KEY_Return:
	case GDK_KEY_KP_Enter:
	case GDK_KEY_ISO_Enter:
	case GDK_KEY_3270_Enter:
		if (fish->april_fools) {
			change_water (fish);
			return TRUE;
		}

		display_fortune_dialog (fish);
		break;
	default:
		return FALSE;
		break;
	}

	return TRUE;
}

static void fish_enter_notify(GtkEventControllerMotion* controller, gdouble x, gdouble y, FishApplet* fish)
{
	fish->in_applet = TRUE;
}

static void fish_leave_notify(GtkEventControllerMotion* controller, gdouble x, gdouble y, FishApplet* fish)
{
	fish->in_applet = FALSE;
}

static gboolean handle_button_release(GtkGestureClick* gesture, guint n_press, gdouble x, gdouble y, FishApplet* fish)
{
	if (!fish->in_applet)
		return FALSE;

	if (fish->april_fools) {
		change_water (fish);
		return TRUE;
	}

	display_fortune_dialog (fish);

	return TRUE;
}

static void set_tooltip(FishApplet* fish)
{
	const char *desc_format = _("%s the Fish, the fortune teller");
	char       *desc;

	desc = g_markup_printf_escaped (desc_format, fish->name);
	gtk_widget_set_tooltip_markup (GTK_WIDGET (fish), desc);
	g_free (desc);
}

static void setup_fish_widget(FishApplet* fish)
{
	GtkWidget                *widget = (GtkWidget *) fish;
	GtkEventControllerMotion *motion;
	GtkEventControllerKey    *keys;
	GtkGestureClick          *click;
	GtkCssProvider           *provider;
	static gboolean           css_added = FALSE;

	/* GtkFrame/GtkShadowType are gone in GTK4; approximate the sunken
	 * frame with a CSS border + inset shadow on a plain box.
	 */
	if (!css_added) {
		provider = gtk_css_provider_new ();
		gtk_css_provider_load_from_string (provider,
			".fish-applet-frame {"
			"  border: 1px solid alpha(currentColor, 0.35);"
			"  box-shadow: inset 1px 1px 2px alpha(#000000, 0.4);"
			"}");
		gtk_style_context_add_provider_for_display (
			gdk_display_get_default (),
			GTK_STYLE_PROVIDER (provider),
			GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
		g_object_unref (provider);
		css_added = TRUE;
	}

	fish->frame_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class (fish->frame_box, "fish-applet-frame");
	gtk_widget_set_hexpand (fish->frame_box, TRUE);
	gtk_widget_set_vexpand (fish->frame_box, TRUE);
	gtk_widget_set_parent (fish->frame_box, widget);

	fish->drawing_area = gtk_drawing_area_new ();
	gtk_widget_set_hexpand (fish->drawing_area, TRUE);
	gtk_widget_set_vexpand (fish->drawing_area, TRUE);
	gtk_box_append (GTK_BOX (fish->frame_box), fish->drawing_area);

	g_signal_connect (fish->drawing_area, "resize",
			  G_CALLBACK (fish_applet_resize), fish);
	g_signal_connect (fish->drawing_area, "snapshot",
			  G_CALLBACK (fish_applet_snapshot), fish);

	motion = GTK_EVENT_CONTROLLER_MOTION (gtk_event_controller_motion_new ());
	g_signal_connect (motion, "enter",
			  G_CALLBACK (fish_enter_notify), fish);
	g_signal_connect (motion, "leave",
			  G_CALLBACK (fish_leave_notify), fish);
	gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (motion));

	click = GTK_GESTURE_CLICK (gtk_gesture_click_new ());
	gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (click),
					GDK_BUTTON_PRIMARY);
	g_signal_connect (click, "released",
			  G_CALLBACK (handle_button_release), fish);
	gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (click));

	keys = GTK_EVENT_CONTROLLER_KEY (gtk_event_controller_key_new ());
	g_signal_connect (keys, "key-pressed",
			  G_CALLBACK (handle_keypress), fish);
	gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (keys));

	load_fish_image (fish);

	update_pixmap (fish);

	setup_timeout (fish);

	set_tooltip (fish);
	set_ally_name_desc (GTK_WIDGET (fish), fish);

	gtk_widget_set_visible (fish->frame_box, TRUE);
	gtk_widget_set_visible (fish->drawing_area, TRUE);
}

static void fish_setup_menu(FishApplet* fish)
{
	NexarisPanelApplet *applet = (NexarisPanelApplet *) fish;
	GSimpleActionGroup *actions;
	GSimpleAction     *action;
	GMenu             *menu;
	gboolean           locked_down;

	actions = g_simple_action_group_new ();

	locked_down = nexaris_panel_applet_get_locked_down (applet);
	if (!locked_down) {
		action = g_simple_action_new ("preferences", NULL);
		g_signal_connect (action, "activate",
				  G_CALLBACK (display_preferences_dialog), fish);
		g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
		g_object_unref (action);
	}

	action = g_simple_action_new ("help", NULL);
	g_signal_connect (action, "activate",
			  G_CALLBACK (display_help_dialog), fish);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	action = g_simple_action_new ("about", NULL);
	g_signal_connect (action, "activate",
			  G_CALLBACK (display_about_dialog), fish);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	gtk_widget_insert_action_group (GTK_WIDGET (applet), "fish",
					G_ACTION_GROUP (actions));

	menu = g_menu_new ();
	if (!locked_down)
		g_menu_append (menu, _("_Preferences"), "fish.preferences");
	g_menu_append (menu, _("_Help"), "fish.help");
	g_menu_append (menu, _("_About"), "fish.about");
	nexaris_panel_applet_setup_menu (applet, G_MENU_MODEL (menu));

	g_object_unref (menu);
	g_object_unref (actions);
}

static gboolean fish_applet_fill(FishApplet* fish)
{
	NexarisPanelApplet* applet = (NexarisPanelApplet*) fish;

	fish->orientation = nexaris_panel_applet_get_orient (applet);

	setup_gsettings (fish);

	fish->name = g_settings_get_string (fish->settings, FISH_NAME_KEY);

	if (!fish->name)
	{
		fish->name = g_strdup ("Wanda"); /* Fallback */
	}

	fish->image = g_settings_get_string (fish->settings, FISH_IMAGE_KEY);

	if (!fish->image)
		fish->image = g_strdup ("fishanim.png"); /* Fallback */

	fish->command = g_settings_get_string (fish->settings, FISH_COMMAND_KEY);

	fish->n_frames = g_settings_get_int (fish->settings, FISH_FRAMES_KEY);

	if (fish->n_frames <= 0)
		fish->n_frames = 1;

	fish->speed = g_settings_get_double (fish->settings, FISH_SPEED_KEY);

	fish->rotate = g_settings_get_boolean (fish->settings, FISH_ROTATE_KEY);

	fish_setup_menu (fish);

	#ifndef FISH_INPROCESS
		gtk_window_set_default_icon_name(FISH_ICON);
	#endif

	setup_fish_widget(fish);

	return TRUE;
}

static gboolean fishy_factory(NexarisPanelApplet* applet, const char* iid, gpointer data)
{
	gboolean retval = FALSE;

	if (!strcmp(iid, "FishApplet"))
	{
		retval = fish_applet_fill(FISH_APPLET(applet));
	}

	return retval;
}

static void fish_applet_dispose (GObject *object)
{
	FishApplet* fish = (FishApplet*) object;

	fish->disposed = TRUE;
	fish->drawing_area = NULL;

	if (fish->settings != NULL)
		g_signal_handlers_disconnect_by_data (fish->settings,
					  fish);

	if (fish->timeout)
		g_source_remove (fish->timeout);
	fish->timeout = 0;

	g_clear_object (&fish->settings);
	g_clear_object (&fish->lockdown_settings);
	g_clear_pointer (&fish->name, g_free);
	g_clear_pointer (&fish->image, g_free);
	g_clear_pointer (&fish->command, g_free);

	if (fish->surface)
		cairo_surface_destroy (fish->surface);
	fish->surface = NULL;
	fish->surface_width = 0;
	fish->surface_height = 0;

	g_clear_object (&fish->pixbuf);

	if (fish->preferences_dialog)
		gtk_window_destroy (GTK_WINDOW (fish->preferences_dialog));
	fish->preferences_dialog = NULL;

	if (fish->fortune_dialog)
		gtk_window_destroy (GTK_WINDOW (fish->fortune_dialog));
	fish->fortune_dialog = NULL;

	if (fish->source_id)
		g_source_remove (fish->source_id);
	fish->source_id = 0;

	fish_close_channel (fish);

	G_OBJECT_CLASS (parent_class)->dispose (object);
}

static void fish_applet_instance_init(FishApplet* fish, FishAppletClass* klass)
{
	fish->name     = NULL;
	fish->image    = NULL;
	fish->command  = NULL;
	fish->n_frames = 1;
	fish->speed    = 0.0;
	fish->rotate   = FALSE;

	fish->orientation = Nexaris_PANEL_APPLET_ORIENT_UP;

	fish->frame_box     = NULL;
	fish->drawing_area  = NULL;
	fish->surface       = NULL;
	fish->timeout       = 0;
	fish->current_frame = 0;
	fish->in_applet     = FALSE;

	fish->requisition.width  = -1;
	fish->requisition.height = -1;

	fish->prev_width  = -1;
	fish->prev_height = -1;

	fish->pixbuf = NULL;

	fish->preferences_dialog = NULL;
	fish->name_entry         = NULL;
	fish->command_label      = NULL;
	fish->command_entry      = NULL;
	fish->preview_image      = NULL;
	fish->image_button       = NULL;
	fish->frames_spin        = NULL;
	fish->speed_spin         = NULL;
	fish->rotate_toggle      = NULL;

	fish->fortune_dialog = NULL;
	fish->fortune_view   = NULL;
	fish->fortune_label  = NULL;
	fish->fortune_cmd_label = NULL;
	fish->fortune_buffer = NULL;

	fish->source_id  = 0;
	fish->io_channel = NULL;

	fish->april_fools = FALSE;
	fish->disposed   = FALSE;

	nexaris_panel_applet_set_flags (Nexaris_PANEL_APPLET (fish), Nexaris_PANEL_APPLET_EXPAND_MINOR);
}

static void fish_applet_class_init(FishAppletClass* klass)
{
	NexarisPanelAppletClass* applet_class = (NexarisPanelAppletClass*) klass;
	GObjectClass *gobject_class        = (GObjectClass *) klass;

	parent_class = g_type_class_peek_parent(klass);

	applet_class->change_orient = fish_applet_change_orient;

	gobject_class->dispose = fish_applet_dispose;

	init_fools_day();
}

static GType fish_applet_get_type(void)
{
	static GType type = 0;

	if (!type)
	{
		static const GTypeInfo info = {
			sizeof(NexarisPanelAppletClass),
			NULL, NULL,
			(GClassInitFunc) fish_applet_class_init,
			NULL, NULL,
			sizeof(FishApplet),
			0,
			(GInstanceInitFunc) fish_applet_instance_init,
			NULL
		};

		type = g_type_register_static(PANEL_TYPE_APPLET, "FishApplet", &info, 0);
	}

	return type;
}

#ifdef FISH_INPROCESS
	Nexaris_PANEL_APPLET_IN_PROCESS_FACTORY("FishAppletFactory", fish_applet_get_type(), "That-stupid-fish", fishy_factory, NULL)
#else
	Nexaris_PANEL_APPLET_OUT_PROCESS_FACTORY("FishAppletFactory", fish_applet_get_type(), "That-stupid-fish", fishy_factory, NULL)
#endif
