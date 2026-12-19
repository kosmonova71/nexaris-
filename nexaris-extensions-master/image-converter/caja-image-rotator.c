/*
 *  caja-image-rotator.c
 *
 *  Copyright (C) 2004-2008 Jürg Billeter
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU General Public
 *  License as published by the Free Software Foundation; either
 *  version 2 of the License, or (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Library General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public
 *  License along with this library; if not, write to the Free
 *  Software Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 *  Author: Jürg Billeter <j@bitron.ch>
 *
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n-lib.h>

#include "caja-image-rotator.h"

#include <string.h>

#include <gio/gio.h>
#include <gtk/gtk.h>

#include <libcaja-extension/caja-file-info.h>

struct _CajaImageRotator {
	GObject parent_instance;

	GList *files;

	gchar *suffix;

	int images_rotated;
	int images_total;
	gboolean cancelled;

	gchar *angle;

	GtkWindow *rotate_dialog;
	GtkCheckButton *default_angle_radiobutton;
	GtkDropDown *angle_dropdown;
	GtkCheckButton *custom_angle_radiobutton;
	GtkSpinButton *angle_spinbutton;
	GtkCheckButton *append_radiobutton;
	GtkEntry *name_entry;
	GtkCheckButton *inplace_radiobutton;
	GtkLabel *error_label;

	GtkWindow *error_dialog;
	GtkWindow *progress_window;
	GtkProgressBar *progress_bar;
	GtkLabel *progress_label;
	GtkLabel *progress_detail;
};

G_DEFINE_TYPE (CajaImageRotator, caja_image_rotator, G_TYPE_OBJECT)

enum {
	PROP_FILES = 1,
};

typedef enum {
	/* Place Signal Types Here */
	SIGNAL_TYPE_EXAMPLE,
	LAST_SIGNAL
} CajaImageRotatorSignalType;

static void
caja_image_rotator_finalize (GObject *object)
{
	CajaImageRotator *rotator = CAJA_IMAGE_ROTATOR (object);

	g_free (rotator->suffix);

	if (rotator->angle)
		g_free (rotator->angle);

	G_OBJECT_CLASS(caja_image_rotator_parent_class)->finalize(object);
}

static void
caja_image_rotator_set_property (GObject      *object,
                                 guint         property_id,
                                 const GValue *value,
                                 GParamSpec   *pspec)
{
	CajaImageRotator *rotator = CAJA_IMAGE_ROTATOR (object);

	switch (property_id) {
		case PROP_FILES:
			rotator->files = g_value_get_pointer (value);
			rotator->images_total = g_list_length (rotator->files);
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID(object,property_id,pspec);
	}
}

static void
caja_image_rotator_get_property (GObject      *object,
                                 guint         property_id,
                                 GValue       *value,
                                 GParamSpec   *pspec)
{
	CajaImageRotator *rotator = CAJA_IMAGE_ROTATOR (object);

	switch (property_id) {
		case PROP_FILES:
			g_value_set_pointer (value, rotator->files);
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
	}
}

static void
caja_image_rotator_class_init(CajaImageRotatorClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GParamSpec *files_param_spec;

	object_class->finalize = caja_image_rotator_finalize;
	object_class->set_property = caja_image_rotator_set_property;
	object_class->get_property = caja_image_rotator_get_property;

	files_param_spec = g_param_spec_pointer ("files",
	"Files",
	"Set selected files",
	G_PARAM_CONSTRUCT_ONLY | G_PARAM_READWRITE);

	g_object_class_install_property (object_class,
	PROP_FILES,
	files_param_spec);
}

static void run_op (CajaImageRotator *rotator);
static gboolean on_progress_close_request (GtkWindow         *window,
                                           CajaImageRotator *rotator);

static GFile *
caja_image_rotator_transform_filename (CajaImageRotator *rotator, GFile *orig_file)
{
	GFile *parent_file, *new_file;
	char *basename, *extension, *new_basename;

	g_return_val_if_fail (G_IS_FILE (orig_file), NULL);

	parent_file = g_file_get_parent (orig_file);

	basename = g_strdup (g_file_get_basename (orig_file));

	extension = g_strdup (strrchr (basename, '.'));
	if (extension != NULL)
		basename[strlen (basename) - strlen (extension)] = '\0';

	new_basename = g_strdup_printf ("%s%s%s", basename,
	                                rotator->suffix == NULL ? ".tmp" : rotator->suffix,
	                                extension == NULL ? "" : extension);
	g_free (basename);
	g_free (extension);

	new_file = g_file_get_child (parent_file, new_basename);

	g_object_unref (parent_file);
	g_free (new_basename);

	return new_file;
}

static void
finish_current_operation (CajaImageRotator *rotator,
                          gboolean          succeeded,
                          gint              response_id)
{
	CajaFileInfo *file = CAJA_FILE_INFO (rotator->files->data);
	gboolean advance = succeeded || response_id == 1;

	if (!succeeded && response_id == GTK_RESPONSE_CANCEL)
		rotator->cancelled = TRUE;

	if (succeeded && rotator->suffix == NULL) {
		GFile *orig_location = caja_file_info_get_location (file);
		GFile *new_location = caja_image_rotator_transform_filename (rotator, orig_location);
		g_file_move (new_location, orig_location, G_FILE_COPY_OVERWRITE, NULL, NULL, NULL, NULL);
		g_object_unref (orig_location);
		g_object_unref (new_location);
	}

	if (advance) {
		rotator->images_rotated++;
		rotator->files = rotator->files->next;
	}

	if (!rotator->cancelled && rotator->files != NULL) {
		run_op (rotator);
	} else {
		if (rotator->progress_window != NULL)
			gtk_window_destroy (rotator->progress_window);
		rotator->progress_window = NULL;
	}
}

static void
on_error_response_clicked (GtkButton         *button,
                           CajaImageRotator *rotator)
{
	gint response_id = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "response-id"));

	gtk_window_destroy (rotator->error_dialog);
	rotator->error_dialog = NULL;
	finish_current_operation (rotator, FALSE, response_id);
}

static gboolean
on_error_close_request (GtkWindow         *window,
                        CajaImageRotator *rotator)
{
	gtk_window_destroy (rotator->error_dialog);
	rotator->error_dialog = NULL;
	finish_current_operation (rotator, FALSE, GTK_RESPONSE_CANCEL);
	return TRUE;
}

static void
show_error_dialog_message (CajaImageRotator *rotator,
                           const char        *message)
{
	GtkBuilder *builder;
	GtkLabel *error_text;
	const char *button_ids[] = { "retry_button", "cancel_button", "skip_button" };
	const gint response_ids[] = { 0, GTK_RESPONSE_CANCEL, 1 };
	guint i;

	builder = gtk_builder_new ();
#ifdef ENABLE_NLS
	gtk_builder_set_translation_domain (builder, GETTEXT_PACKAGE);
#endif /* ENABLE_NLS */
	gtk_builder_add_from_resource (builder, "/org/nexaris/caja/extensions/imageconverter/error-dialog.ui", NULL);
	rotator->error_dialog = GTK_WINDOW (gtk_builder_get_object (builder, "error_dialog"));
	error_text = GTK_LABEL (gtk_builder_get_object (builder, "error_text"));
	gtk_label_set_text (error_text, message);

	for (i = 0; i < G_N_ELEMENTS (button_ids); i++) {
		GtkButton *button = GTK_BUTTON (gtk_builder_get_object (builder, button_ids[i]));
		g_object_set_data (G_OBJECT (button), "response-id", GINT_TO_POINTER (response_ids[i]));
		g_signal_connect (button, "clicked", G_CALLBACK (on_error_response_clicked), rotator);
	}

	g_signal_connect (rotator->error_dialog, "close-request",
	                  G_CALLBACK (on_error_close_request), rotator);
	gtk_window_set_transient_for (rotator->error_dialog, rotator->progress_window);
	gtk_window_present (rotator->error_dialog);
	g_object_unref (builder);
}

static void
show_error_dialog (CajaImageRotator *rotator,
                   CajaFileInfo     *file)
{
	char *name = caja_file_info_get_name (file);
	char *message = g_strdup_printf ("'%s' cannot be rotated. Check whether you have permission to write to this folder.", name);

	show_error_dialog_message (rotator, message);
	g_free (message);
	g_free (name);
}

static void
ensure_progress_window (CajaImageRotator *rotator)
{
	GtkWidget *box;
	GtkWidget *label;

	if (rotator->progress_window != NULL)
		return;

	rotator->progress_window = GTK_WINDOW (gtk_window_new ());
	gtk_window_set_title (rotator->progress_window, _("Rotating Images"));
	gtk_window_set_modal (rotator->progress_window, TRUE);
	gtk_window_set_default_size (rotator->progress_window, 360, -1);

	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_margin_start (box, 12);
	gtk_widget_set_margin_end (box, 12);
	gtk_widget_set_margin_top (box, 12);
	gtk_widget_set_margin_bottom (box, 12);
	gtk_window_set_child (rotator->progress_window, box);
	g_signal_connect (rotator->progress_window, "close-request",
	                  G_CALLBACK (on_progress_close_request), rotator);

	rotator->progress_label = GTK_LABEL (gtk_label_new (NULL));
	gtk_box_append (GTK_BOX (box), GTK_WIDGET (rotator->progress_label));
	rotator->progress_bar = GTK_PROGRESS_BAR (gtk_progress_bar_new ());
	gtk_box_append (GTK_BOX (box), GTK_WIDGET (rotator->progress_bar));
	label = gtk_label_new (NULL);
	rotator->progress_detail = GTK_LABEL (label);
	gtk_box_append (GTK_BOX (box), label);

	gtk_window_present (rotator->progress_window);
}

static gboolean
on_progress_close_request (GtkWindow         *window,
                           CajaImageRotator *rotator)
{
	rotator->cancelled = TRUE;
	rotator->progress_window = NULL;
	rotator->progress_bar = NULL;
	rotator->progress_label = NULL;
	rotator->progress_detail = NULL;
	return FALSE;
}

static void
op_finished (GPid     pid,
             gint     status,
             gpointer data)
{
	CajaImageRotator *rotator = CAJA_IMAGE_ROTATOR (data);

	g_spawn_close_pid (pid);
	if (status != 0) {
		if (rotator->cancelled)
			finish_current_operation (rotator, FALSE, GTK_RESPONSE_CANCEL);
		else
			show_error_dialog (rotator, CAJA_FILE_INFO (rotator->files->data));
		return;
	}

	finish_current_operation (rotator, TRUE, 0);
}

static void
run_op (CajaImageRotator *rotator)
{
	CajaFileInfo *file;
	GFile *orig_location;
	GFile *new_location;
	char *filename;
	char *new_filename;
	char *name;
	char *message;
	char *progress_text;
	gchar *argv[8];
	GPid pid;
	GError *error = NULL;

	g_return_if_fail (rotator->files != NULL);
	ensure_progress_window (rotator);

	file = CAJA_FILE_INFO (rotator->files->data);
	orig_location = caja_file_info_get_location (file);
	filename = g_file_get_path (orig_location);
	new_location = caja_image_rotator_transform_filename (rotator, orig_location);
	new_filename = g_file_get_path (new_location);
	g_object_unref (orig_location);
	g_object_unref (new_location);

	/* FIXME: check whether new_uri already exists and provide "Replace _All", "_Skip", and "_Replace" options */
	argv[0] = "convert";
	argv[1] = filename;
	argv[2] = "-rotate";
	argv[3] = rotator->angle;
	argv[4] = "-orient";
	argv[5] = "TopLeft";
	argv[6] = new_filename;
	argv[7] = NULL;

	if (filename == NULL || new_filename == NULL ||
	    !g_spawn_async (NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_SEARCH_PATH,
	                    NULL, NULL, &pid, &error)) {
		name = caja_file_info_get_name (file);
		message = g_strdup_printf ("'%s' cannot be rotated. %s", name,
		                           error != NULL ? error->message : _("The image path is not a local file."));
		if (error != NULL)
			g_warning ("Could not start image converter: %s", error->message);
		g_free (name);
		g_free (filename);
		g_free (new_filename);
		g_clear_error (&error);
		show_error_dialog_message (rotator, message);
		g_free (message);
		return;
	}

	g_free (filename);
	g_free (new_filename);
	g_child_watch_add (pid, op_finished, rotator);

	gtk_progress_bar_set_fraction (rotator->progress_bar,
	                               (double) (rotator->images_rotated + 1) / rotator->images_total);
	progress_text = g_strdup_printf (_("Rotating image: %d of %d"),
	                                 rotator->images_rotated + 1,
	                                 rotator->images_total);
	gtk_label_set_text (rotator->progress_label, progress_text);
	g_free (progress_text);

	name = caja_file_info_get_name (file);
	gtk_label_set_text (rotator->progress_detail, name);
	g_free (name);
}

static void
on_rotate_start_clicked (GtkButton         *button,
                         CajaImageRotator *rotator)
{
	guint selected;

	if (gtk_check_button_get_active (rotator->append_radiobutton) &&
	    gtk_editable_get_text (GTK_EDITABLE (rotator->name_entry))[0] == '\0') {
		gtk_label_set_text (rotator->error_label, _("Please enter a valid filename suffix!"));
		gtk_widget_set_visible (GTK_WIDGET (rotator->error_label), TRUE);
		return;
	}

	if (gtk_check_button_get_active (rotator->append_radiobutton))
		rotator->suffix = g_strdup (gtk_editable_get_text (GTK_EDITABLE (rotator->name_entry)));

	if (gtk_check_button_get_active (rotator->default_angle_radiobutton)) {
		selected = gtk_drop_down_get_selected (rotator->angle_dropdown);
		switch (selected) {
		case 0:
			rotator->angle = g_strdup ("90");
			break;
		case 1:
			rotator->angle = g_strdup ("-90");
			break;
		case 2:
			rotator->angle = g_strdup ("180");
			break;
		default:
			gtk_label_set_text (rotator->error_label, _("Please select a rotation angle."));
			gtk_widget_set_visible (GTK_WIDGET (rotator->error_label), TRUE);
			return;
		}
	} else {
		rotator->angle = g_strdup_printf ("%d",
		                                  gtk_spin_button_get_value_as_int (rotator->angle_spinbutton));
	}

	gtk_window_destroy (rotator->rotate_dialog);
	rotator->rotate_dialog = NULL;
	run_op (rotator);
}

static void
on_rotate_cancel_clicked (GtkButton         *button,
                          CajaImageRotator *rotator)
{
	gtk_window_destroy (rotator->rotate_dialog);
	rotator->rotate_dialog = NULL;
}

static void
caja_image_rotator_init (CajaImageRotator *rotator)
{
	GtkBuilder *builder;

	builder = gtk_builder_new ();
#ifdef ENABLE_NLS
	gtk_builder_set_translation_domain (builder, GETTEXT_PACKAGE);
#endif /* ENABLE_NLS */
	gtk_builder_add_from_resource (builder, "/org/nexaris/caja/extensions/imageconverter/caja-image-rotate.ui", NULL);

	/* Grab some widgets */
	rotator->rotate_dialog = GTK_WINDOW (gtk_builder_get_object (builder, "rotate_dialog"));
	rotator->default_angle_radiobutton =
		GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "default_angle_radiobutton"));
	rotator->angle_dropdown = GTK_DROP_DOWN (gtk_builder_get_object (builder, "angle_dropdown"));
	rotator->custom_angle_radiobutton =
		GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "custom_angle_radiobutton"));
	rotator->angle_spinbutton =
		GTK_SPIN_BUTTON (gtk_builder_get_object (builder, "angle_spinbutton"));
	rotator->append_radiobutton =
		GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "append_radiobutton"));
	rotator->name_entry = GTK_ENTRY (gtk_builder_get_object (builder, "name_entry"));
	rotator->inplace_radiobutton =
		GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "inplace_radiobutton"));
	rotator->error_label = GTK_LABEL (gtk_builder_get_object (builder, "error_label"));

	gtk_check_button_set_group (rotator->custom_angle_radiobutton, rotator->default_angle_radiobutton);
	gtk_check_button_set_group (rotator->inplace_radiobutton, rotator->append_radiobutton);
	gtk_check_button_set_active (rotator->default_angle_radiobutton, TRUE);
	gtk_check_button_set_active (rotator->append_radiobutton, TRUE);

	g_signal_connect (gtk_builder_get_object (builder, "start_button"), "clicked",
	                  G_CALLBACK (on_rotate_start_clicked), rotator);
	g_signal_connect (gtk_builder_get_object (builder, "cancel_button"), "clicked",
	                  G_CALLBACK (on_rotate_cancel_clicked), rotator);

	g_object_unref (builder);
}

CajaImageRotator *
caja_image_rotator_new (GList *files)
{
	return g_object_new (CAJA_TYPE_IMAGE_ROTATOR, "files", files, NULL);
}

void
caja_image_rotator_show_dialog (CajaImageRotator *rotator)
{
	gtk_window_present (rotator->rotate_dialog);
}
