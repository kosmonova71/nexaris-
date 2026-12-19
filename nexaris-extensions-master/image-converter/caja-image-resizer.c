/*
 *  caja-image-resizer.c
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

#include "caja-image-resizer.h"

#include <string.h>

#include <gio/gio.h>
#include <gtk/gtk.h>

#include <libcaja-extension/caja-file-info.h>

struct _CajaImageResizer {
	GObject parent_instance;

	GList *files;

	gchar *suffix;

	int images_resized;
	int images_total;
	gboolean cancelled;

	gchar *size;

	GtkWindow *resize_dialog;
	GtkCheckButton *default_size_radiobutton;
	GtkDropDown *size_dropdown;
	GtkCheckButton *custom_pct_radiobutton;
	GtkSpinButton *pct_spinbutton;
	GtkCheckButton *custom_size_radiobutton;
	GtkSpinButton *width_spinbutton;
	GtkSpinButton *height_spinbutton;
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

G_DEFINE_TYPE (CajaImageResizer, caja_image_resizer, G_TYPE_OBJECT)

enum {
	PROP_FILES = 1,
};

typedef enum {
	/* Place Signal Types Here */
	SIGNAL_TYPE_EXAMPLE,
	LAST_SIGNAL
} CajaImageResizerSignalType;

static void
caja_image_resizer_finalize (GObject *object)
{
	CajaImageResizer *resizer = CAJA_IMAGE_RESIZER (object);

	g_free (resizer->suffix);

	if (resizer->size)
		g_free (resizer->size);

	G_OBJECT_CLASS(caja_image_resizer_parent_class)->finalize(object);
}

static void
caja_image_resizer_set_property (GObject      *object,
                                 guint         property_id,
                                 const GValue *value,
                                 GParamSpec   *pspec)
{
	CajaImageResizer *resizer = CAJA_IMAGE_RESIZER (object);

	switch (property_id) {
		case PROP_FILES:
			resizer->files = g_value_get_pointer (value);
			resizer->images_total = g_list_length (resizer->files);
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
	}
}

static void
caja_image_resizer_get_property (GObject      *object,
                                 guint         property_id,
                                 GValue       *value,
                                 GParamSpec   *pspec)
{
	CajaImageResizer *resizer = CAJA_IMAGE_RESIZER (object);

	switch (property_id) {
		case PROP_FILES:
			g_value_set_pointer (value, resizer->files);
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
	}
}

static void
caja_image_resizer_class_init (CajaImageResizerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GParamSpec *files_param_spec;

	object_class->finalize = caja_image_resizer_finalize;
	object_class->set_property = caja_image_resizer_set_property;
	object_class->get_property = caja_image_resizer_get_property;

	files_param_spec = g_param_spec_pointer ("files",
	"Files",
	"Set selected files",
	G_PARAM_CONSTRUCT_ONLY | G_PARAM_READWRITE);

	g_object_class_install_property (object_class,
	PROP_FILES,
	files_param_spec);
}

static void run_op (CajaImageResizer *resizer);
static gboolean on_progress_close_request (GtkWindow         *window,
                                           CajaImageResizer *resizer);

static GFile *
caja_image_resizer_transform_filename (CajaImageResizer *resizer,
                                       GFile            *orig_file)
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
	                                resizer->suffix == NULL ? ".tmp" : resizer->suffix,
	                                extension == NULL ? "" : extension);
	g_free (basename);
	g_free (extension);

	new_file = g_file_get_child (parent_file, new_basename);

	g_object_unref (parent_file);
	g_free (new_basename);

	return new_file;
}

static void
finish_current_operation (CajaImageResizer *resizer,
                          gboolean          succeeded,
                          gint              response_id)
{
	CajaFileInfo *file = CAJA_FILE_INFO (resizer->files->data);
	gboolean advance = succeeded || response_id == 1;

	if (!succeeded && response_id == GTK_RESPONSE_CANCEL)
		resizer->cancelled = TRUE;

	if (succeeded && resizer->suffix == NULL) {
		GFile *orig_location = caja_file_info_get_location (file);
		GFile *new_location = caja_image_resizer_transform_filename (resizer, orig_location);
		g_file_move (new_location, orig_location, G_FILE_COPY_OVERWRITE, NULL, NULL, NULL, NULL);
		g_object_unref (orig_location);
		g_object_unref (new_location);
	}

	if (advance) {
		resizer->images_resized++;
		resizer->files = resizer->files->next;
	}

	if (!resizer->cancelled && resizer->files != NULL) {
		run_op (resizer);
	} else {
		if (resizer->progress_window != NULL)
			gtk_window_destroy (resizer->progress_window);
		resizer->progress_window = NULL;
	}
}

static void
on_error_response_clicked (GtkButton         *button,
                           CajaImageResizer *resizer)
{
	gint response_id = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "response-id"));

	gtk_window_destroy (resizer->error_dialog);
	resizer->error_dialog = NULL;
	finish_current_operation (resizer, FALSE, response_id);
}

static gboolean
on_error_close_request (GtkWindow         *window,
                        CajaImageResizer *resizer)
{
	gtk_window_destroy (resizer->error_dialog);
	resizer->error_dialog = NULL;
	finish_current_operation (resizer, FALSE, GTK_RESPONSE_CANCEL);
	return TRUE;
}

static void
show_error_dialog_message (CajaImageResizer *resizer,
                           const char       *message)
{
	GtkBuilder *builder;
	GtkLabel *error_text;
	GtkButton *button;
	const char *button_ids[] = { "retry_button", "cancel_button", "skip_button" };
	const gint response_ids[] = { 0, GTK_RESPONSE_CANCEL, 1 };
	guint i;

	builder = gtk_builder_new ();
#ifdef ENABLE_NLS
	gtk_builder_set_translation_domain (builder, GETTEXT_PACKAGE);
#endif /* ENABLE_NLS */
	gtk_builder_add_from_resource (builder, "/org/nexaris/caja/extensions/imageconverter/error-dialog.ui", NULL);
	resizer->error_dialog = GTK_WINDOW (gtk_builder_get_object (builder, "error_dialog"));
	error_text = GTK_LABEL (gtk_builder_get_object (builder, "error_text"));
	gtk_label_set_text (error_text, message);

	for (i = 0; i < G_N_ELEMENTS (button_ids); i++) {
		button = GTK_BUTTON (gtk_builder_get_object (builder, button_ids[i]));
		g_object_set_data (G_OBJECT (button), "response-id", GINT_TO_POINTER (response_ids[i]));
		g_signal_connect (button, "clicked", G_CALLBACK (on_error_response_clicked), resizer);
	}

	g_signal_connect (resizer->error_dialog, "close-request",
	                  G_CALLBACK (on_error_close_request), resizer);
	gtk_window_set_transient_for (resizer->error_dialog, resizer->progress_window);
	gtk_window_present (resizer->error_dialog);
	g_object_unref (builder);
}

static void
show_error_dialog (CajaImageResizer *resizer,
                   CajaFileInfo     *file)
{
	char *name = caja_file_info_get_name (file);
	char *message = g_strdup_printf ("'%s' cannot be resized. Check whether you have permission to write to this folder.", name);

	show_error_dialog_message (resizer, message);
	g_free (message);
	g_free (name);
}

static void
ensure_progress_window (CajaImageResizer *resizer)
{
	GtkWidget *box;
	GtkWidget *label;

	if (resizer->progress_window != NULL)
		return;

	resizer->progress_window = GTK_WINDOW (gtk_window_new ());
	gtk_window_set_title (resizer->progress_window, _("Resizing Images"));
	gtk_window_set_modal (resizer->progress_window, TRUE);
	gtk_window_set_default_size (resizer->progress_window, 360, -1);

	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_margin_start (box, 12);
	gtk_widget_set_margin_end (box, 12);
	gtk_widget_set_margin_top (box, 12);
	gtk_widget_set_margin_bottom (box, 12);
	gtk_window_set_child (resizer->progress_window, box);
	g_signal_connect (resizer->progress_window, "close-request",
	                  G_CALLBACK (on_progress_close_request), resizer);

	resizer->progress_label = GTK_LABEL (gtk_label_new (NULL));
	gtk_box_append (GTK_BOX (box), GTK_WIDGET (resizer->progress_label));
	resizer->progress_bar = GTK_PROGRESS_BAR (gtk_progress_bar_new ());
	gtk_box_append (GTK_BOX (box), GTK_WIDGET (resizer->progress_bar));
	label = gtk_label_new (NULL);
	resizer->progress_detail = GTK_LABEL (label);
	gtk_box_append (GTK_BOX (box), label);

	gtk_window_present (resizer->progress_window);
}

static gboolean
on_progress_close_request (GtkWindow         *window,
                           CajaImageResizer *resizer)
{
	resizer->cancelled = TRUE;
	resizer->progress_window = NULL;
	resizer->progress_bar = NULL;
	resizer->progress_label = NULL;
	resizer->progress_detail = NULL;
	return FALSE;
}

static void
op_finished (GPid     pid,
             gint     status,
             gpointer data)
{
	CajaImageResizer *resizer = CAJA_IMAGE_RESIZER (data);

	g_spawn_close_pid (pid);
	if (status != 0) {
		if (resizer->cancelled)
			finish_current_operation (resizer, FALSE, GTK_RESPONSE_CANCEL);
		else
			show_error_dialog (resizer, CAJA_FILE_INFO (resizer->files->data));
		return;
	}

	finish_current_operation (resizer, TRUE, 0);
}

static void
run_op (CajaImageResizer *resizer)
{
	CajaFileInfo *file;
	GFile *orig_location;
	GFile *new_location;
	char *filename;
	char *new_filename;
	char *name;
	char *message;
	char *progress_text;
	gchar *argv[6];
	GPid pid;
	GError *error = NULL;

	g_return_if_fail (resizer->files != NULL);
	ensure_progress_window (resizer);

	file = CAJA_FILE_INFO (resizer->files->data);
	orig_location = caja_file_info_get_location (file);
	filename = g_file_get_path (orig_location);
	new_location = caja_image_resizer_transform_filename (resizer, orig_location);
	new_filename = g_file_get_path (new_location);
	g_object_unref (orig_location);
	g_object_unref (new_location);

	/* FIXME: check whether new_uri already exists and provide "Replace _All", "_Skip", and "_Replace" options */
	argv[0] = "convert";
	argv[1] = filename;
	argv[2] = "-resize";
	argv[3] = resizer->size;
	argv[4] = new_filename;
	argv[5] = NULL;

	if (filename == NULL || new_filename == NULL ||
	    !g_spawn_async (NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD,
	                    NULL, NULL, &pid, &error)) {
		name = caja_file_info_get_name (file);
		message = g_strdup_printf ("'%s' cannot be resized. %s", name,
		                           error != NULL ? error->message : _("The image path is not a local file."));
		if (error != NULL)
			g_warning ("Could not start image converter: %s", error->message);
		g_free (name);
		g_free (filename);
		g_free (new_filename);
		g_clear_error (&error);
		show_error_dialog_message (resizer, message);
		g_free (message);
		return;
	}

	g_free (filename);
	g_free (new_filename);
	g_child_watch_add (pid, op_finished, resizer);

	gtk_progress_bar_set_fraction (resizer->progress_bar,
	                               (double) (resizer->images_resized + 1) / resizer->images_total);
	progress_text = g_strdup_printf (_("Resizing image: %d of %d"),
	                                 resizer->images_resized + 1,
	                                 resizer->images_total);
	gtk_label_set_text (resizer->progress_label, progress_text);
	g_free (progress_text);

	name = caja_file_info_get_name (file);
	gtk_label_set_text (resizer->progress_detail, name);
	g_free (name);
}

static void
on_resize_start_clicked (GtkButton         *button,
                         CajaImageResizer *resizer)
{
	GtkStringList *options;
	guint selected;

	if (gtk_check_button_get_active (resizer->append_radiobutton) &&
	    gtk_editable_get_text (GTK_EDITABLE (resizer->name_entry))[0] == '\0') {
		gtk_label_set_text (resizer->error_label, _("Please enter a valid filename suffix!"));
		gtk_widget_set_visible (GTK_WIDGET (resizer->error_label), TRUE);
		return;
	}

	if (gtk_check_button_get_active (resizer->append_radiobutton))
		resizer->suffix = g_strdup (gtk_editable_get_text (GTK_EDITABLE (resizer->name_entry)));

	if (gtk_check_button_get_active (resizer->default_size_radiobutton)) {
		selected = gtk_drop_down_get_selected (resizer->size_dropdown);
		options = GTK_STRING_LIST (gtk_drop_down_get_model (resizer->size_dropdown));
		resizer->size = g_strdup (gtk_string_list_get_string (options, selected));
	} else if (gtk_check_button_get_active (resizer->custom_pct_radiobutton)) {
		resizer->size = g_strdup_printf ("%d%%",
		                                 gtk_spin_button_get_value_as_int (resizer->pct_spinbutton));
	} else {
		resizer->size = g_strdup_printf ("%dx%d",
		                                 gtk_spin_button_get_value_as_int (resizer->width_spinbutton),
		                                 gtk_spin_button_get_value_as_int (resizer->height_spinbutton));
	}

	gtk_window_destroy (resizer->resize_dialog);
	resizer->resize_dialog = NULL;
	run_op (resizer);
}

static void
on_resize_cancel_clicked (GtkButton         *button,
                          CajaImageResizer *resizer)
{
	gtk_window_destroy (resizer->resize_dialog);
	resizer->resize_dialog = NULL;
}

static void
caja_image_resizer_init (CajaImageResizer *resizer)
{
	GtkBuilder *builder;

	builder = gtk_builder_new ();
#ifdef ENABLE_NLS
	gtk_builder_set_translation_domain (builder, GETTEXT_PACKAGE);
#endif /* ENABLE_NLS */
	gtk_builder_add_from_resource (builder, "/org/nexaris/caja/extensions/imageconverter/caja-image-resize.ui", NULL);

	/* Grab some widgets */
	resizer->resize_dialog = GTK_WINDOW (gtk_builder_get_object (builder, "resize_dialog"));
	resizer->default_size_radiobutton =
		GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "default_size_radiobutton"));
	resizer->size_dropdown = GTK_DROP_DOWN (gtk_builder_get_object (builder, "size_dropdown"));
	resizer->custom_pct_radiobutton =
		GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "custom_pct_radiobutton"));
	resizer->pct_spinbutton = GTK_SPIN_BUTTON (gtk_builder_get_object (builder, "pct_spinbutton"));
	resizer->custom_size_radiobutton =
		GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "custom_size_radiobutton"));
	resizer->width_spinbutton = GTK_SPIN_BUTTON (gtk_builder_get_object (builder, "width_spinbutton"));
	resizer->height_spinbutton = GTK_SPIN_BUTTON (gtk_builder_get_object (builder, "height_spinbutton"));
	resizer->append_radiobutton = GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "append_radiobutton"));
	resizer->name_entry = GTK_ENTRY (gtk_builder_get_object (builder, "name_entry"));
	resizer->inplace_radiobutton =
		GTK_CHECK_BUTTON (gtk_builder_get_object (builder, "inplace_radiobutton"));
	resizer->error_label = GTK_LABEL (gtk_builder_get_object (builder, "error_label"));

	gtk_check_button_set_group (resizer->custom_pct_radiobutton, resizer->default_size_radiobutton);
	gtk_check_button_set_group (resizer->custom_size_radiobutton, resizer->default_size_radiobutton);
	gtk_check_button_set_group (resizer->inplace_radiobutton, resizer->append_radiobutton);
	gtk_check_button_set_active (resizer->default_size_radiobutton, TRUE);
	gtk_check_button_set_active (resizer->append_radiobutton, TRUE);

	g_signal_connect (gtk_builder_get_object (builder, "start_button"), "clicked",
	                  G_CALLBACK (on_resize_start_clicked), resizer);
	g_signal_connect (gtk_builder_get_object (builder, "cancel_button"), "clicked",
	                  G_CALLBACK (on_resize_cancel_clicked), resizer);

	g_object_unref (builder);
}

CajaImageResizer *
caja_image_resizer_new (GList *files)
{
	return g_object_new (CAJA_TYPE_IMAGE_RESIZER, "files", files, NULL);
}

void
caja_image_resizer_show_dialog (CajaImageResizer *resizer)
{
	gtk_window_present (resizer->resize_dialog);
}
