/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*- */

/*
 * Copyright (C) 2004 Roberto Majadas
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more av.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301  USA.
 *
 * Author:  Roberto Majadas <roberto.majadas@openshine.com>
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <string.h>
#include <stdlib.h>
#include <glib.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>
#include "caja-sendto-plugin.h"

#define CAJA_SENDTO_LAST_MEDIUM	"last-medium"
#define CAJA_SENDTO_LAST_COMPRESS	"last-compress"
#define CAJA_SENDTO_STATUS_LABEL_TIMEOUT_SECONDS 10

#define UNINSTALLED_PLUGINDIR "plugins/removable-devices"

#define SOEXT           ("." G_MODULE_SUFFIX)

/* Item type used as the model for the plugin-selection GtkDropDown.
 * Each item carries the plugin description and icon name used to
 * render the dropdown rows.
 */
typedef struct _NstSendToItem NstSendToItem;

struct _NstSendToItem {
	GObject parent_instance;
	gchar *text;
	gchar *icon_name;
};

typedef struct _NstSendToItemClass NstSendToItemClass;
struct _NstSendToItemClass {
	GObjectClass parent_class;
};

#define NST_TYPE_SENDTO_ITEM (nst_sendto_item_get_type ())
#define NST_SENDTO_ITEM(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), NST_TYPE_SENDTO_ITEM, NstSendToItem))

G_DEFINE_TYPE (NstSendToItem, nst_sendto_item, G_TYPE_OBJECT)

static void
nst_sendto_item_init (NstSendToItem *item)
{
}

static void
nst_sendto_item_finalize (GObject *object)
{
	NstSendToItem *item = NST_SENDTO_ITEM (object);

	g_free (item->text);
	g_free (item->icon_name);

	G_OBJECT_CLASS (nst_sendto_item_parent_class)->finalize (object);
}

static void
nst_sendto_item_class_init (NstSendToItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = nst_sendto_item_finalize;
}

static NstSendToItem *
nst_sendto_item_new (const gchar *text,
		     const gchar *icon_name)
{
	NstSendToItem *item;

	item = g_object_new (NST_TYPE_SENDTO_ITEM, NULL);
	item->text = g_strdup (text);
	item->icon_name = g_strdup (icon_name);

	return item;
}

/* Options */
static char **filenames = NULL;

GList *file_list = NULL;
gboolean has_dirs = FALSE;
GList *plugin_list = NULL;
GHashTable *hash ;
guint option = 0;

static GSettings *settings = NULL;

typedef struct _NS_ui NS_ui;

struct _NS_ui {
	GtkWidget *dialog;
	GtkWidget *options_combobox;
	GtkWidget *send_to_label;
	GtkWidget *hbox_contacts_ws;
	GtkWidget *cancel_button;
	GtkWidget *send_button;
	GtkWidget *pack_combobox;
	GtkWidget *pack_checkbutton;
	GtkWidget *pack_entry;
	GList *contact_widgets;

	GtkWidget *status_box;
	GtkWidget *status_image;
	GtkWidget *status_label;
	guint status_timeoutid;
};

static const GOptionEntry entries[] = {
	{ G_OPTION_REMAINING, '\0', 0, G_OPTION_ARG_FILENAME_ARRAY, &filenames, "Files to send", "[FILES...]" },
	{ NULL, 0, 0, G_OPTION_ARG_NONE, NULL, NULL, NULL }
};

static GMainLoop *main_loop = NULL;

static void
quit_main_loop (void)
{
	if (main_loop != NULL)
		g_main_loop_quit (main_loop);
}

static void
destroy_dialog (GtkWidget *widget, gpointer data )
{
        quit_main_loop ();
}

static gboolean
close_request_cb (GtkWindow *window, gpointer data)
{
	quit_main_loop ();
	return FALSE;
}

static char *
get_filename_from_list (void)
{
	GList *l;
	GString *common_part = NULL;
	gboolean matches = TRUE;
	guint offset = 0;
	const char *encoding;
	gboolean use_utf8 = TRUE;

	encoding = g_getenv ("G_FILENAME_ENCODING");

	if (encoding != NULL && strcasecmp(encoding, "UTF-8") != 0)
		use_utf8 = FALSE;

	if (file_list == NULL)
		return NULL;

	common_part = g_string_new("");

	while (TRUE) {
		gunichar cur_char = '\0';
		for (l = file_list; l ; l = l->next) {
			char *path = NULL, *name = NULL;
			char *offset_name = NULL;

			path = g_filename_from_uri ((char *) l->data,
					NULL, NULL);
			if (!path)
				break;

			name = g_path_get_basename (path);

			if (!use_utf8) {
				char *tmp;

				tmp = g_filename_to_utf8 (name, -1,
						NULL, NULL, NULL);
				g_free (name);
				name = tmp;
			}

			if (!name) {
				g_free (path);
				break;
			}

			if (offset >= g_utf8_strlen (name, -1)) {
				g_free(name);
				g_free(path);
				matches = FALSE;
				break;
			}

			offset_name = g_utf8_offset_to_pointer (name, offset);

			if (offset_name == g_utf8_strrchr (name, -1, '.')) {
				g_free (name);
				g_free (path);
				matches = FALSE;
				break;
			}
			if (cur_char == '\0') {
				cur_char = g_utf8_get_char (offset_name);
			} else if (cur_char != g_utf8_get_char (offset_name)) {
				g_free (name);
				g_free (path);
				matches = FALSE;
				break;
			}
			g_free (name);
			g_free (path);
		}
		if (matches == TRUE && cur_char != '\0') {
			offset++;
			common_part = g_string_append_unichar (common_part,
					cur_char);
		} else {
			break;
		}
	}

	if (g_utf8_strlen (common_part->str, -1) < 4) {
		g_string_free (common_part, TRUE);
		return NULL;
	}

	return g_string_free (common_part, FALSE);
}

static char *
pack_files (NS_ui *ui)
{
	char *engrampa_cmd;
	const char *filename;
	GList *l;
	GString *cmd;
	char *pack_type, *tmp_dir, *tmp_work_dir;
	char *packed_file, *packed_file_esc, *packed_file_uri;
	GFile *fp;

	engrampa_cmd = g_find_program_in_path ("engrampa");
	filename = gtk_editable_get_text (GTK_EDITABLE (ui->pack_entry));

	g_assert (filename != NULL && *filename != '\0');

	tmp_dir = g_strdup_printf ("%s/caja-sendto-%s",
				   g_get_tmp_dir(), g_get_user_name());
	g_mkdir (tmp_dir, 0700);
	tmp_work_dir = g_strdup_printf ("%s/caja-sendto-%s/%li",
					g_get_tmp_dir(), g_get_user_name(),
					time(NULL));
	g_mkdir (tmp_work_dir, 0700);
	g_free (tmp_dir);

	if (gtk_drop_down_get_selected (GTK_DROP_DOWN (ui->pack_combobox)) != GTK_INVALID_LIST_POSITION) {
		GListModel *pack_model;

		pack_model = gtk_drop_down_get_model (GTK_DROP_DOWN (ui->pack_combobox));
		pack_type = g_strdup (gtk_string_list_get_string (GTK_STRING_LIST (pack_model),
								  gtk_drop_down_get_selected (GTK_DROP_DOWN (ui->pack_combobox))));
	} else {
		pack_type = NULL;
		g_assert_not_reached ();
	}

	g_settings_set_int (settings,
			    CAJA_SENDTO_LAST_COMPRESS,
			    gtk_drop_down_get_selected (GTK_DROP_DOWN (ui->pack_combobox)));

	packed_file = g_strconcat (tmp_work_dir, "/", filename, pack_type, NULL);
	g_free (pack_type);
	g_free (tmp_work_dir);

	cmd = g_string_new ("");
	packed_file_esc = g_shell_quote (packed_file);
	g_string_printf (cmd, "%s --add-to=%s", engrampa_cmd, packed_file_esc);
	g_free (packed_file_esc);
	g_free (engrampa_cmd);

	/* engrampa doesn't understand URIs */
	for (l = file_list ; l; l=l->next){
		char *file;
		char *file_esc;

		file = g_filename_from_uri (l->data, NULL, NULL);
		file_esc = g_shell_quote (file);
		g_string_append_printf (cmd," %s", file_esc);

		g_free (file_esc);
		g_free (file);
	}

	g_spawn_command_line_sync (cmd->str, NULL, NULL, NULL, NULL);
	g_string_free (cmd, TRUE);

	packed_file_uri = g_filename_to_uri (packed_file, NULL, NULL);
	g_free (packed_file);

	if (packed_file_uri != NULL) {
		fp = g_file_new_for_uri (packed_file_uri);
		if (!g_file_query_exists (fp, NULL)) {
			g_free (packed_file_uri);
			packed_file_uri = NULL;
		}
		g_object_unref (fp);
	}

	return packed_file_uri;
}

static gboolean
status_label_clear (gpointer data)
{
	NS_ui *ui = (NS_ui *) data;
	gtk_label_set_label (GTK_LABEL (ui->status_label), "");
	gtk_widget_set_visible (ui->status_image, FALSE);

	ui->status_timeoutid = 0;

	return FALSE;
}

static void
send_button_cb (GtkWidget *widget, NS_ui *ui)
{
	char *error;
	NstPlugin *p;
	GtkWidget *w;

	gtk_widget_set_sensitive (ui->dialog, FALSE);

	p = (NstPlugin *) g_list_nth_data (plugin_list, option);
	w = (GtkWidget *) g_list_nth_data (ui->contact_widgets, option);

	if (ui->status_timeoutid != 0) {
		g_source_remove (ui->status_timeoutid);
		status_label_clear (ui);
	}

	if (p == NULL)
		return;

	if (p->info->validate_destination != NULL) {
		error = NULL;
		if (p->info->validate_destination (p, w, &error) == FALSE) {
			char *message;

			message = g_strdup_printf ("<b>%s</b>", error);
			g_free (error);
			gtk_label_set_markup (GTK_LABEL (ui->status_label), message);
			g_free (message);
			ui->status_timeoutid = g_timeout_add_seconds (CAJA_SENDTO_STATUS_LABEL_TIMEOUT_SECONDS,
								      status_label_clear,
								      ui);
			gtk_widget_set_visible (ui->status_image, TRUE);
			gtk_widget_set_visible (ui->status_box, TRUE);
			gtk_widget_set_sensitive (ui->dialog, TRUE);
			return;
		}
	}

	g_settings_set_string (settings,
			       CAJA_SENDTO_LAST_MEDIUM,
			       p->info->id);

	if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ui->pack_checkbutton))){
		char *f;

		f = pack_files (ui);
		if (f != NULL) {
			GList *packed_file = NULL;
			packed_file = g_list_append (packed_file, f);
			if (!p->info->send_files (p, w, packed_file)) {
				g_free (f);
				g_list_free (packed_file);
				return;
			}
			g_list_free (packed_file);
		} else {
			gtk_widget_set_sensitive (ui->dialog, TRUE);
			return;
		}
		g_free (f);
	} else {
		if (!p->info->send_files (p, w, file_list)) {
			g_list_free_full (file_list, g_free);
			file_list = NULL;
			return;
		}
		g_list_free (file_list);
		file_list = NULL;
	}
	destroy_dialog (NULL,NULL);
}

static void
send_if_no_pack_cb (GtkWidget *widget, NS_ui *ui)
{
	if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (ui->pack_checkbutton))) {
		if (gtk_widget_is_sensitive (ui->pack_entry)) {
			gtk_widget_grab_focus (ui->pack_entry);
		} else {
			gtk_widget_grab_focus (ui->pack_checkbutton);
		}
	} else {
		send_button_cb (widget, ui);
	}
}

static void
toggle_pack_check (GtkWidget *widget, NS_ui *ui)
{
	GtkToggleButton *t = GTK_TOGGLE_BUTTON (widget);
	gboolean enabled, send_enabled;

	enabled = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (t));
	gtk_widget_set_sensitive (ui->pack_combobox, enabled);
	gtk_widget_set_sensitive (ui->pack_entry, enabled);

	send_enabled = TRUE;

	if (enabled) {
		const char *filename;

		filename = gtk_editable_get_text (GTK_EDITABLE (ui->pack_entry));
		if (filename == NULL || *filename == '\0')
			send_enabled = FALSE;
	}

	gtk_widget_set_sensitive (ui->send_button, send_enabled);
}

static void
option_changed (GtkDropDown *dd, GParamSpec *pspec, NS_ui *ui)
{
	GtkWidget *w;
	NstPlugin *p;
	gboolean supports_dirs = FALSE;
	guint new_option;

	new_option = gtk_drop_down_get_selected (dd);
	if (new_option == GTK_INVALID_LIST_POSITION)
		return;

	w = g_list_nth_data (ui->contact_widgets, option);
	option = new_option;
	gtk_widget_set_visible (w, FALSE);
	w = g_list_nth_data (ui->contact_widgets, option);
	gtk_widget_set_visible (w, TRUE);

	gtk_label_set_mnemonic_widget (GTK_LABEL (ui->send_to_label), w);

	p = (NstPlugin *) g_list_nth_data (plugin_list, option);
	supports_dirs = (p->info->capabilities & CAJA_CAPS_SEND_DIRECTORIES);

	if (has_dirs == FALSE || supports_dirs != FALSE) {
		gboolean toggle;

		toggle = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (ui->pack_checkbutton));
		gtk_widget_set_sensitive (ui->pack_combobox, toggle);
		gtk_widget_set_sensitive (ui->pack_entry, toggle);
		gtk_widget_set_sensitive (ui->pack_checkbutton, TRUE);
	} else {
		gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (ui->pack_checkbutton), TRUE);
		gtk_widget_set_sensitive (ui->pack_checkbutton, FALSE);
	}
}

static void
set_contact_widgets (NS_ui *ui)
{
	GList *aux ;
	GtkWidget *w;
	NstPlugin *p;

	ui->contact_widgets = NULL;

	for (aux = plugin_list; aux; aux = aux->next){
		p = (NstPlugin *) aux->data;
		w = p->info->get_contacts_widget(p);
		gtk_widget_set_hexpand (w, TRUE);
		gtk_widget_set_vexpand (w, TRUE);
		gtk_box_append (GTK_BOX(ui->hbox_contacts_ws),w);
		gtk_widget_set_visible (w, FALSE);
		ui->contact_widgets = g_list_append (ui->contact_widgets, w);
		if (GTK_IS_ENTRY (w)) {
			g_signal_connect_after (G_OBJECT (w), "activate",
						G_CALLBACK (send_if_no_pack_cb), ui);
		}
	}
}

static void
sendto_item_setup (GtkSignalListItemFactory *factory,
		   GtkListItem *list_item,
		   gpointer user_data)
{
	GtkWidget *box, *image, *label;

	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_hexpand (box, TRUE);

	image = gtk_image_new ();
	gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
	gtk_box_append (GTK_BOX (box), image);

	label = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_hexpand (label, TRUE);
	gtk_box_append (GTK_BOX (box), label);

	gtk_list_item_set_child (list_item, box);

	g_object_set_data (G_OBJECT (list_item), "icon", image);
	g_object_set_data (G_OBJECT (list_item), "label", label);
}

static void
sendto_item_bind (GtkSignalListItemFactory *factory,
		  GtkListItem *list_item,
		  gpointer user_data)
{
	NstSendToItem *item;
	GtkWidget *image, *label;

	item = gtk_list_item_get_item (list_item) != NULL ?
	       NST_SENDTO_ITEM (gtk_list_item_get_item (list_item)) : NULL;

	image = g_object_get_data (G_OBJECT (list_item), "icon");
	label = g_object_get_data (G_OBJECT (list_item), "label");

	if (item != NULL) {
		gtk_image_set_from_icon_name (GTK_IMAGE (image), item->icon_name);
		gtk_label_set_text (GTK_LABEL (label), item->text);
	} else {
		gtk_image_set_from_icon_name (GTK_IMAGE (image), NULL);
		gtk_label_set_text (GTK_LABEL (label), "");
	}
}

static gboolean
set_model_for_options_combobox (NS_ui *ui)
{
	GListStore *model;
	GtkListItemFactory *factory;
	GtkDropDown *dropdown;
	GList *aux;
	NstPlugin *p;
	char *last_used = NULL;
	int i = 0;
	gboolean last_used_support_dirs = FALSE;

	model = g_list_store_new (NST_TYPE_SENDTO_ITEM);

	last_used = g_settings_get_string (settings,
					   CAJA_SENDTO_LAST_MEDIUM);

	for (aux = plugin_list; aux; aux = aux->next) {
		p = (NstPlugin *) aux->data;
		g_list_store_append (model,
				     nst_sendto_item_new (
#ifdef ENABLE_NLS
					     g_dgettext (p->info->gettext_package, p->info->description),
#else
					     p->info->description,
#endif /* ENABLE_NLS */
					     p->info->icon));
		if (last_used != NULL && !strcmp(last_used, p->info->id)) {
			option = i;
			last_used_support_dirs = (p->info->capabilities & CAJA_CAPS_SEND_DIRECTORIES);
		}
		i++;
	}
	g_free(last_used);

	dropdown = GTK_DROP_DOWN (ui->options_combobox);
	gtk_drop_down_set_model (dropdown, G_LIST_MODEL (model));
	g_object_unref (model);

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (sendto_item_setup), NULL);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (sendto_item_bind), NULL);
	gtk_drop_down_set_factory (dropdown, factory);
	gtk_drop_down_set_list_factory (dropdown, factory);
	g_object_unref (factory);

	g_signal_connect (G_OBJECT (dropdown), "notify::selected",
			  G_CALLBACK (option_changed), ui);

	gtk_drop_down_set_selected (dropdown, option);

	/* Grab the focus for the most recently used widget */
	{
		GtkWidget *widget;

		widget = g_list_nth_data (ui->contact_widgets, option);
		gtk_widget_grab_focus (widget);
	}

	return last_used_support_dirs;
}

static void
pack_entry_changed_cb (GObject *object, GParamSpec *spec, NS_ui *ui)
{
	gboolean send_enabled;

	send_enabled = TRUE;

	if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (ui->pack_checkbutton))) {
		const char *filename;

		filename = gtk_editable_get_text (GTK_EDITABLE (ui->pack_entry));
		if (filename == NULL || *filename == '\0')
			send_enabled = FALSE;
	}

	gtk_widget_set_sensitive (ui->send_button, send_enabled);
}

static void
caja_sendto_create_ui (void)
{
	GtkBuilder *builder;
	GError* error = NULL;
	NS_ui *ui;
	gboolean one_file = FALSE;
	gboolean supports_dirs;
	gint pack_type;

	builder = gtk_builder_new ();
	if (gtk_builder_add_from_resource (builder, "/org/nexaris/caja/extensions/sendto/caja-sendto.ui", &error) == 0) {
		g_warning ("Could not parse UI definition: %s", error->message);
		g_error_free (error);
	}

	ui = g_new0 (NS_ui, 1);

	ui->hbox_contacts_ws = GTK_WIDGET (gtk_builder_get_object (builder, "hbox_contacts_widgets"));
	ui->send_to_label = GTK_WIDGET (gtk_builder_get_object (builder, "send_to_label"));
	ui->options_combobox = GTK_WIDGET (gtk_builder_get_object (builder, "options_combobox"));
	ui->dialog = GTK_WIDGET (gtk_builder_get_object (builder, "caja_sendto_dialog"));
	ui->cancel_button = GTK_WIDGET (gtk_builder_get_object (builder, "cancel_button"));
	ui->send_button = GTK_WIDGET (gtk_builder_get_object (builder, "send_button"));
	ui->pack_combobox = GTK_WIDGET (gtk_builder_get_object (builder, "pack_combobox"));
	ui->pack_entry = GTK_WIDGET (gtk_builder_get_object (builder, "pack_entry"));
	ui->pack_checkbutton = GTK_WIDGET (gtk_builder_get_object (builder, "pack_checkbutton"));
	ui->status_box = GTK_WIDGET (gtk_builder_get_object (builder, "status_box"));
	ui->status_label = GTK_WIDGET (gtk_builder_get_object (builder, "status_label"));
	ui->status_image = GTK_WIDGET (gtk_builder_get_object (builder, "status_image"));

	/* The pack options dropdown holds GtkStringObject items; bind the
	 * "string" property so the dropdown renders them without a custom
	 * item factory. */
	gtk_drop_down_set_expression (
		GTK_DROP_DOWN (ui->pack_combobox),
		gtk_property_expression_new (GTK_TYPE_STRING_OBJECT, NULL, "string"));

	pack_type = g_settings_get_int (settings, CAJA_SENDTO_LAST_COMPRESS);
	if (pack_type >= 0 && pack_type < 5)
		gtk_drop_down_set_selected (GTK_DROP_DOWN (ui->pack_combobox), pack_type);

	if (file_list != NULL && file_list->next != NULL)
		one_file = FALSE;
	else if (file_list != NULL)
		one_file = TRUE;

	gtk_editable_set_text (GTK_EDITABLE (ui->pack_entry), _("Files"));

	if (one_file) {
		char *filepath = NULL, *filename = NULL;

		filepath = g_filename_from_uri ((char *)file_list->data,
				NULL, NULL);

		if (filepath != NULL)
			filename = g_path_get_basename (filepath);
		if (filename != NULL && filename[0] != '\0')
			gtk_editable_set_text (GTK_EDITABLE (ui->pack_entry), filename);

		g_free (filename);
		g_free (filepath);
	} else {
		char *filename = get_filename_from_list ();
		if (filename != NULL && filename[0] != '\0') {
			gtk_editable_set_text (GTK_EDITABLE (ui->pack_entry),
					filename);
		}
		g_free (filename);
	}

	set_contact_widgets (ui);
	supports_dirs = set_model_for_options_combobox (ui);
	g_signal_connect (G_OBJECT (ui->dialog), "close-request",
                          G_CALLBACK (close_request_cb), NULL);
	g_signal_connect (G_OBJECT (ui->cancel_button), "clicked",
			  G_CALLBACK (destroy_dialog), NULL);
	g_signal_connect (G_OBJECT (ui->send_button), "clicked",
			  G_CALLBACK (send_button_cb), ui);
	g_signal_connect (G_OBJECT (ui->pack_entry), "activate",
			  G_CALLBACK (send_button_cb), ui);
	g_signal_connect (G_OBJECT (ui->pack_entry), "notify::text",
			  G_CALLBACK (pack_entry_changed_cb), ui);
	g_signal_connect (G_OBJECT (ui->pack_checkbutton), "toggled",
			  G_CALLBACK (toggle_pack_check), ui);

	g_object_unref (builder);

	if (has_dirs == FALSE || supports_dirs != FALSE) {
		gboolean toggle;

		toggle = gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (ui->pack_checkbutton));
		gtk_widget_set_sensitive (ui->pack_combobox, toggle);
		gtk_widget_set_sensitive (ui->pack_entry, toggle);
	} else {
		gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (ui->pack_checkbutton), TRUE);
		gtk_widget_set_sensitive (ui->pack_checkbutton, FALSE);
	}

	gtk_window_present (GTK_WINDOW (ui->dialog));

}

static void
caja_sendto_plugin_dir_process (const char *plugindir)
{
	GDir *dir;
	const char *item;
	NstPlugin *p = NULL;
	gboolean (*nst_init_plugin)(NstPlugin *p);
	GError *err = NULL;

	dir = g_dir_open (plugindir, 0, &err);

	if (dir == NULL) {
		g_warning ("Can't open the plugins dir: %s", err ? err->message : "No reason");
		if (err)
			g_error_free (err);
	} else {
		while ((item = g_dir_read_name(dir))) {
			if (g_str_has_suffix (item, SOEXT)) {
				g_autofree gchar *module_path = NULL;

				p = g_new0(NstPlugin, 1);

				/* item already carries the module suffix (SOEXT),
				 * so a plain path join is equivalent to the old
				 * g_module_build_path(). */
				module_path = g_build_filename (plugindir, item, NULL);
				if (!module_path) {
					g_free (p);
					continue;
				}

				p->module = g_module_open (module_path, 0);
			        if (!p->module) {
                			g_warning ("error opening %s: %s", module_path, g_module_error ());
					g_free (p);
					continue;
				}

				if (!g_module_symbol (p->module, "nst_init_plugin", (gpointer *) &nst_init_plugin)) {
			                g_warning ("error: %s", g_module_error ());
					g_module_close (p->module);
					g_free (p);
					continue;
				}

				nst_init_plugin (p);
				if (p->info->init(p)) {
					plugin_list = g_list_append (plugin_list, p);
				} else {
					g_free (p);
				}
			}
		}
		g_dir_close (dir);
	}
}

static gboolean
caja_sendto_plugin_init (void)
{
	if (g_file_test (UNINSTALLED_PLUGINDIR, G_FILE_TEST_IS_DIR) != FALSE) {
		/* Try to load the local plugins */
		GError *err = NULL;
		GDir *dir;
		const char *item;

		dir = g_dir_open ("plugins/", 0, &err);
		if (dir == NULL) {
			g_warning ("Can't open the plugins dir: %s", err ? err->message : "No reason");
			if (err)
				g_error_free (err);
			return FALSE;
		}
		while ((item = g_dir_read_name(dir))) {
			char *plugindir;

			plugindir = g_strdup_printf ("plugins/%s/.libs/", item);
			if (g_file_test (plugindir, G_FILE_TEST_IS_DIR) != FALSE)
				caja_sendto_plugin_dir_process (plugindir);
			g_free (plugindir);
		}
		g_dir_close (dir);
	}

	if (g_list_length (plugin_list) == 0)
		caja_sendto_plugin_dir_process (PLUGINDIR);

	return g_list_length (plugin_list) != 0;
}

static char *
escape_ampersands_and_commas (const char *url)
{
	int i;
	char *str, *ptr;

	/* Count the number of ampersands & commas */
	i = 0;
	ptr = (char *) url;
	while ((ptr = strchr (ptr, '&')) != NULL) {
		i++;
		ptr++;
	}
	ptr = (char *) url;
	while ((ptr = strchr (ptr, ',')) != NULL) {
		i++;
		ptr++;
	}

	/* No ampersands or commas ? */
	if (i == 0)
		return NULL;

	/* Replace the '&' */
	str = g_malloc0 (strlen (url) - i + 3 * i + 1);
	ptr = str;
	for (i = 0; url[i] != '\0'; i++) {
		if (url[i] == '&') {
			*ptr++ = '%';
			*ptr++ = '2';
			*ptr++ = '6';
		} else if (url[i] == ',') {
			*ptr++ = '%';
			*ptr++ = '2';
			*ptr++ = 'C';
		} else {
			*ptr++ = url[i];
		}
	}

	return str;
}

static char *
get_target_filename (GFile *file)
{
	GFileInfo *info;
	const char *target;
	GFile *new_file;
	char *ret;

	info = g_file_query_info (file, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI, G_FILE_QUERY_INFO_NONE, NULL, NULL);
	if (info == NULL) {
		return NULL;
	}

	target = g_file_info_get_attribute_string (info, G_FILE_ATTRIBUTE_STANDARD_TARGET_URI);
	if (target == NULL) {
		g_object_unref (info);
		return NULL;
	}

	new_file = g_file_new_for_uri (target);
	g_object_unref (info);

	ret = g_file_get_path (new_file);
	g_object_unref (new_file);

	return ret;
}

static void
caja_sendto_init (void)
{
	int i;

	if (g_module_supported() == FALSE)
		g_error ("Could not initialize gmodule support");

	for (i = 0; filenames != NULL && filenames[i] != NULL; i++) {
		GFile *file;
		char *filename, *escaped, *uri;

		file = g_file_new_for_commandline_arg (filenames[i]);
		filename = g_file_get_path (file);
		if (filename == NULL) {
			filename = get_target_filename (file);  // to handle recent:// and trash://
			if (filename == NULL) {
				g_object_unref (file);
				continue;
			}
		}
		g_object_unref (file);

		if (g_file_test (filename, G_FILE_TEST_IS_DIR) != FALSE)
			has_dirs = TRUE;

		uri = g_filename_to_uri (filename, NULL, NULL);
		g_free (filename);
		escaped = escape_ampersands_and_commas (uri);

		if (escaped == NULL) {
			file_list = g_list_prepend (file_list, uri);
		} else {
			file_list = g_list_prepend (file_list, escaped);
			g_free (uri);
		}
	}

	if (file_list == NULL) {
		g_print (_("Expects URIs or filenames to be passed as options\n"));
		exit (1);
	}

	file_list = g_list_reverse (file_list);
}

int main (int argc, char **argv)
{
	GOptionContext *context;
	GError *error = NULL;

#ifdef ENABLE_NLS
	bindtextdomain (GETTEXT_PACKAGE, NEXARISLOCALEDIR);
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
	textdomain (GETTEXT_PACKAGE);
#endif /* ENABLE_NLS */

	context = g_option_context_new ("");
	g_option_context_add_main_entries (context, entries, GETTEXT_PACKAGE);
	if (g_option_context_parse (context, &argc, &argv, &error) == FALSE) {
		g_print (_("Could not parse command-line options: %s\n"), error->message);
		g_error_free (error);
		return 1;
	}

	g_option_context_free (context);
	gtk_init ();

	settings = g_settings_new ("org.nexaris.Caja.Sendto");
	caja_sendto_init ();
	if (caja_sendto_plugin_init () == FALSE) {
		GtkWidget *error_dialog, *box, *label, *button;

		error_dialog = gtk_window_new ();
		gtk_window_set_title (GTK_WINDOW (error_dialog), ""); /* as per HIG */
		gtk_window_set_modal (GTK_WINDOW (error_dialog), TRUE);

		box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
		gtk_widget_set_margin_start (box, 12);
		gtk_widget_set_margin_end (box, 12);
		gtk_widget_set_margin_top (box, 12);
		gtk_widget_set_margin_bottom (box, 12);
		gtk_window_set_child (GTK_WINDOW (error_dialog), box);

		label = gtk_label_new (_("Could not load any plugins."));
		gtk_label_set_xalign (GTK_LABEL (label), 0.0);
		gtk_box_append (GTK_BOX (box), label);

		label = gtk_label_new (_("Please verify your installation"));
		gtk_label_set_xalign (GTK_LABEL (label), 0.0);
		gtk_box_append (GTK_BOX (box), label);

		button = gtk_button_new_with_label (_("OK"));
		gtk_widget_set_halign (button, GTK_ALIGN_END);
		gtk_box_append (GTK_BOX (box), button);

		g_signal_connect (button, "clicked",
				  G_CALLBACK (destroy_dialog), NULL);
		g_signal_connect (error_dialog, "close-request",
				  G_CALLBACK (close_request_cb), NULL);

		gtk_window_present (GTK_WINDOW (error_dialog));

		main_loop = g_main_loop_new (NULL, FALSE);
		g_main_loop_run (main_loop);
		g_main_loop_unref (main_loop);
		main_loop = NULL;

		return 1;
	}
	caja_sendto_create_ui ();

	main_loop = g_main_loop_new (NULL, FALSE);
	g_main_loop_run (main_loop);
	g_main_loop_unref (main_loop);
	main_loop = NULL;

	g_object_unref(settings);

	return 0;
}

