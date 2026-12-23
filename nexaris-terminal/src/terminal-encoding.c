/*
 * Copyright © 2002 Red Hat, Inc.
 * Copyright © 2008 Christian Persch
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * Nexaris-terminal is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * Nexaris-terminal is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <config.h>

#include <string.h>

#include <gtk/gtk.h>

#include "terminal-app.h"
#include "terminal-debug.h"
#include "terminal-encoding.h"
#include "terminal-intl.h"
#include "terminal-profile.h"
#include "terminal-util.h"

/* Overview
 *
 * There's a list of character sets stored in GSettings, indicating
 * which encodings to display in the encoding menu.
 *
 * We have a pre-canned list of available encodings
 * (hardcoded in the table below) that can be added to
 * the encoding menu, and to give a human-readable name
 * to certain encodings.
 *
 * If the GSettings list contains an encoding not in the
 * predetermined table, then that encoding is
 * labeled "user defined" but still appears in the menu.
 */

static const struct
{
	const char *charset;
	const char *name;
} encodings[] =
{
	{ "ISO-8859-1",	N_("Western") },
	{ "ISO-8859-2",	N_("Central European") },
	{ "ISO-8859-3",	N_("South European") },
	{ "ISO-8859-4",	N_("Baltic") },
	{ "ISO-8859-5",	N_("Cyrillic") },
	{ "ISO-8859-6",	N_("Arabic") },
	{ "ISO-8859-7",	N_("Greek") },
	{ "ISO-8859-8",	N_("Hebrew Visual") },
	{ "ISO-8859-8-I",	N_("Hebrew") },
	{ "ISO-8859-9",	N_("Turkish") },
	{ "ISO-8859-10",	N_("Nordic") },
	{ "ISO-8859-13",	N_("Baltic") },
	{ "ISO-8859-14",	N_("Celtic") },
	{ "ISO-8859-15",	N_("Western") },
	{ "ISO-8859-16",	N_("Romanian") },
	{ "UTF-8",	N_("Unicode") },
	{ "ARMSCII-8",	N_("Armenian") },
	{ "BIG5",	N_("Chinese Traditional") },
	{ "BIG5-HKSCS",	N_("Chinese Traditional") },
	{ "CP866",	N_("Cyrillic/Russian") },
	{ "EUC-JP",	N_("Japanese") },
	{ "EUC-KR",	N_("Korean") },
	{ "EUC-TW",	N_("Chinese Traditional") },
	{ "GB18030",	N_("Chinese Simplified") },
	{ "GB2312",	N_("Chinese Simplified") },
	{ "GBK",	N_("Chinese Simplified") },
	{ "GEORGIAN-PS",	N_("Georgian") },
	{ "IBM850",	N_("Western") },
	{ "IBM852",	N_("Central European") },
	{ "IBM855",	N_("Cyrillic") },
	{ "IBM857",	N_("Turkish") },
	{ "IBM862",	N_("Hebrew") },
	{ "IBM864",	N_("Arabic") },
	{ "ISO-2022-JP",	N_("Japanese") },
	{ "ISO-2022-KR",	N_("Korean") },
	{ "ISO-IR-111",	N_("Cyrillic") },
	{ "KOI8-R",	N_("Cyrillic") },
	{ "KOI8-U",	N_("Cyrillic/Ukrainian") },
	{ "MAC_ARABIC",	N_("Arabic") },
	{ "MAC_CE",	N_("Central European") },
	{ "MAC_CROATIAN",	N_("Croatian") },
	{ "MAC-CYRILLIC",	N_("Cyrillic") },
	{ "MAC_DEVANAGARI",	N_("Hindi") },
	{ "MAC_FARSI",	N_("Persian") },
	{ "MAC_GREEK",	N_("Greek") },
	{ "MAC_GUJARATI",	N_("Gujarati") },
	{ "MAC_GURMUKHI",	N_("Gurmukhi") },
	{ "MAC_HEBREW",	N_("Hebrew") },
	{ "MAC_ICELANDIC",	N_("Icelandic") },
	{ "MAC_ROMAN",	N_("Western") },
	{ "MAC_ROMANIAN",	N_("Romanian") },
	{ "MAC_TURKISH",	N_("Turkish") },
	{ "MAC_UKRAINIAN",	N_("Cyrillic/Ukrainian") },
	{ "SHIFT_JIS",	N_("Japanese") },
	{ "TCVN",	N_("Vietnamese") },
	{ "TIS-620",	N_("Thai") },
	{ "UHC",	N_("Korean") },
	{ "VISCII",	N_("Vietnamese") },
	{ "WINDOWS-1250",	N_("Central European") },
	{ "WINDOWS-1251",	N_("Cyrillic") },
	{ "WINDOWS-1252",	N_("Western") },
	{ "WINDOWS-1253",	N_("Greek") },
	{ "WINDOWS-1254",	N_("Turkish") },
	{ "WINDOWS-1255",	N_("Hebrew") },
	{ "WINDOWS-1256",	N_("Arabic") },
	{ "WINDOWS-1257",	N_("Baltic") },
	{ "WINDOWS-1258",	N_("Vietnamese") },
#if 0
	/* These encodings do NOT pass-through ASCII, so are always rejected.
	 * FIXME: why are they in this table; or rather why do we need
	 * the ASCII pass-through requirement?
	 */
	{ "UTF-7",  N_("Unicode") },
	{ "UTF-16", N_("Unicode") },
	{ "UCS-2",  N_("Unicode") },
	{ "UCS-4",  N_("Unicode") },
	{ "JOHAB",  N_("Korean") },
#endif
};

/* Item type stored in the dialog's GListStore: carries everything the
 * two list columns need to display and sort by. */

typedef struct
{
	GObject parent_instance;

	char *name;
	char *charset;
	TerminalEncoding *encoding;
} EncodingItem;

typedef struct
{
	GObjectClass parent_class;
} EncodingItemClass;

GType encoding_item_get_type (void);
#define ENCODING_TYPE_ITEM (encoding_item_get_type ())
#define ENCODING_ITEM(o)   (G_TYPE_CHECK_INSTANCE_CAST ((o), ENCODING_TYPE_ITEM, EncodingItem))

G_DEFINE_TYPE (EncodingItem, encoding_item, G_TYPE_OBJECT)

enum
{
	ENCODING_ITEM_PROP_0,
	ENCODING_ITEM_PROP_NAME,
	ENCODING_ITEM_PROP_CHARSET,
	ENCODING_ITEM_PROP_LAST
};

static void
encoding_item_set_property (GObject      *object,
                            guint         prop_id,
                            const GValue *value,
                            GParamSpec   *pspec)
{
	EncodingItem *item = ENCODING_ITEM (object);

	switch (prop_id)
	{
	case ENCODING_ITEM_PROP_NAME:
		g_free (item->name);
		item->name = g_value_dup_string (value);
		break;
	case ENCODING_ITEM_PROP_CHARSET:
		g_free (item->charset);
		item->charset = g_value_dup_string (value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
encoding_item_get_property (GObject    *object,
                            guint       prop_id,
                            GValue     *value,
                            GParamSpec *pspec)
{
	EncodingItem *item = ENCODING_ITEM (object);

	switch (prop_id)
	{
	case ENCODING_ITEM_PROP_NAME:
		g_value_set_string (value, item->name);
		break;
	case ENCODING_ITEM_PROP_CHARSET:
		g_value_set_string (value, item->charset);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
encoding_item_finalize (GObject *object)
{
	EncodingItem *item = ENCODING_ITEM (object);

	terminal_encoding_unref (item->encoding);
	g_free (item->name);
	g_free (item->charset);

	G_OBJECT_CLASS (encoding_item_parent_class)->finalize (object);
}

static void
encoding_item_class_init (EncodingItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->set_property = encoding_item_set_property;
	object_class->get_property = encoding_item_get_property;
	object_class->finalize = encoding_item_finalize;

	g_object_class_install_property (object_class,
	                                 ENCODING_ITEM_PROP_NAME,
	                                 g_param_spec_string ("name", NULL, NULL,
	                                                      NULL,
	                                                      G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property (object_class,
	                                 ENCODING_ITEM_PROP_CHARSET,
	                                 g_param_spec_string ("charset", NULL, NULL,
	                                                      NULL,
	                                                      G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void
encoding_item_init (EncodingItem *item)
{
}

static EncodingItem *
encoding_item_new (TerminalEncoding *encoding)
{
	EncodingItem *item;

	item = g_object_new (ENCODING_TYPE_ITEM,
	                     "name", encoding->name,
	                     "charset", terminal_encoding_get_charset (encoding),
	                     NULL);
	item->encoding = terminal_encoding_ref (encoding);

	return item;
}

static TerminalEncoding *
encoding_item_get_encoding (EncodingItem *item)
{
	return item->encoding;
}

typedef struct
{
	GtkWidget *dialog;
	GListStore *available_store;
	GListStore *active_store;
	GtkSelectionModel *available_selection;
	GtkSelectionModel *active_selection;
	GtkWidget *available_view;
	GtkWidget *active_view;
	GtkWidget *add_button;
	GtkWidget *remove_button;
	GtkWidget *help_button;
	GtkWidget *close_button;
} EncodingDialogData;

static GtkWidget *encoding_dialog = NULL;

static void
encoding_dialog_disposed (GtkWidget *widget,
                          GtkWidget **dialog)
{
	*dialog = NULL;
}

TerminalEncoding *
terminal_encoding_new (const char *charset,
                       const char *display_name,
                       gboolean is_custom,
                       gboolean force_valid)
{
	TerminalEncoding *encoding;

	encoding = g_slice_new (TerminalEncoding);
	encoding->refcount = 1;
	encoding->id = g_strdup (charset);
	encoding->name = g_strdup (display_name);
	encoding->valid = encoding->validity_checked = (force_valid != FALSE);
	encoding->is_custom = (is_custom != FALSE);
	encoding->is_active = FALSE;

	return encoding;
}

TerminalEncoding*
terminal_encoding_ref (TerminalEncoding *encoding)
{
	g_return_val_if_fail (encoding != NULL, NULL);

	encoding->refcount++;
	return encoding;
}

void
terminal_encoding_unref (TerminalEncoding *encoding)
{
	if (--encoding->refcount > 0)
		return;

	g_free (encoding->name);
	g_free (encoding->id);
	g_slice_free (TerminalEncoding, encoding);
}

const char *
terminal_encoding_get_id (TerminalEncoding *encoding)
{
	g_return_val_if_fail (encoding != NULL, NULL);

	return encoding->id;
}

const char *
terminal_encoding_get_charset (TerminalEncoding *encoding)
{
	g_return_val_if_fail (encoding != NULL, NULL);

	if (strcmp (encoding->id, "current") == 0)
	{
		const char *charset;

		g_get_charset (&charset);
		return charset;
	}

	return encoding->id;
}

gboolean
terminal_encoding_is_valid (TerminalEncoding *encoding)
{
	/* All of the printing ASCII characters from space (32) to the tilde (126) */
	static const char ascii_sample[] =
	    " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~";
	char *converted;
	gsize bytes_read = 0, bytes_written = 0;
	GError *error = NULL;

	if (encoding->validity_checked)
		return encoding->valid;

	/* Test that the encoding is a proper superset of ASCII (which naive
	 * apps are going to use anyway) by attempting to validate the text
	 * using the current encoding.  This also flushes out any encodings
	 * which the underlying GIConv implementation can't support.
	 */
	converted = g_convert (ascii_sample, sizeof (ascii_sample) - 1,
	                       terminal_encoding_get_charset (encoding), "UTF-8",
	                       &bytes_read, &bytes_written, &error);

	/* The encoding is only valid if ASCII passes through cleanly. */
	encoding->valid = (bytes_read == (sizeof (ascii_sample) - 1)) &&
	                  (converted != NULL) &&
	                  (strcmp (converted, ascii_sample) == 0);

#ifdef Nexaris_ENABLE_DEBUG
	_TERMINAL_DEBUG_IF (TERMINAL_DEBUG_ENCODINGS)
	{
		if (!encoding->valid)
		{
			_terminal_debug_print (TERMINAL_DEBUG_ENCODINGS,
			                       "Rejecting encoding %s as invalid:\n",
			                       terminal_encoding_get_charset (encoding));
			_terminal_debug_print (TERMINAL_DEBUG_ENCODINGS,
			                       " input  \"%s\"\n",
			                       ascii_sample);
			_terminal_debug_print (TERMINAL_DEBUG_ENCODINGS,
			                       " output \"%s\" bytes read %" G_GSIZE_FORMAT " written %" G_GSIZE_FORMAT "\n",
			                       converted ? converted : "(null)", bytes_read, bytes_written);
			if (error)
				_terminal_debug_print (TERMINAL_DEBUG_ENCODINGS,
				                       " Error: %s\n",
				                       error->message);
		}
		else
			_terminal_debug_print (TERMINAL_DEBUG_ENCODINGS,
			                       "Encoding %s is valid\n\n",
			                       terminal_encoding_get_charset (encoding));
	}
#endif

	g_clear_error (&error);
	g_free (converted);

	encoding->validity_checked = TRUE;
	return encoding->valid;
}

GType
terminal_encoding_get_type (void)
{
	static GType type = 0;

	if (G_UNLIKELY (type == 0))
	{
		type = g_boxed_type_register_static (I_("TerminalEncoding"),
		                                     (GBoxedCopyFunc) terminal_encoding_ref,
		                                     (GBoxedFreeFunc) terminal_encoding_unref);
	}

	return type;
}

static void
update_active_encodings_gsettings (void)
{
	GSList *list, *l;
	GArray *strings;
	const gchar *id_string;

	list = terminal_app_get_active_encodings (terminal_app_get ());
	strings = g_array_new (TRUE, TRUE, sizeof (gchar *));
	for (l = list; l != NULL; l = l->next)
	{
		TerminalEncoding *encoding = (TerminalEncoding *) l->data;
		id_string = terminal_encoding_get_id (encoding);

		strings = g_array_append_val (strings, id_string);
	}

	g_settings_set_strv (settings_global, "active-encodings", (const gchar **) strings->data);

	g_array_free (strings, TRUE);
	g_slist_foreach (list, (GFunc) terminal_encoding_unref, NULL);
	g_slist_free (list);
}

static void
close_button_clicked_cb (GtkWidget *button,
                         GtkWindow  *window)
{
	gtk_window_destroy (window);
}

static void
help_button_clicked_cb (GtkWidget *button,
                        GtkWindow  *window)
{
	terminal_util_show_help ("nexaris-terminal-encoding-add", window);
}

static GtkSelectionModel *
encoding_dialog_get_selection (EncodingDialogData *data,
                               GtkWidget          *view)
{
	return gtk_column_view_get_model (GTK_COLUMN_VIEW (view));
}

static void
selection_changed_cb (GtkSelectionModel *selection,
                      EncodingDialogData *data)
{
	GtkWidget *button;
	gboolean have_selection;

	if (selection == encoding_dialog_get_selection (data, data->available_view))
		button = data->add_button;
	else if (selection == encoding_dialog_get_selection (data, data->active_view))
		button = data->remove_button;
	else
		g_assert_not_reached ();

	have_selection = gtk_single_selection_get_selected (GTK_SINGLE_SELECTION (selection)) !=
	                 GTK_INVALID_LIST_POSITION;
	gtk_widget_set_sensitive (button, have_selection);
}

static void
button_clicked_cb (GtkWidget *button,
                   EncodingDialogData *data)
{
	GtkSelectionModel *selection;
	EncodingItem *item;
	TerminalEncoding *encoding;

	if (button == data->add_button)
		selection = encoding_dialog_get_selection (data, data->available_view);
	else if (button == data->remove_button)
		selection = encoding_dialog_get_selection (data, data->active_view);
	else
		g_assert_not_reached ();

	item = gtk_single_selection_get_selected_item (GTK_SINGLE_SELECTION (selection));
	if (item == NULL)
		return;

	encoding = encoding_item_get_encoding (item);
	g_assert (encoding != NULL);

	if (button == data->add_button)
		encoding->is_active = TRUE;
	else if (button == data->remove_button)
		encoding->is_active = FALSE;
	else
		g_assert_not_reached ();

	/* We don't need to update the view here, since updating the GSettings pref
	 * will update the models.
	 */
	update_active_encodings_gsettings ();
}

typedef struct
{
	GListStore *store;
	gboolean active;
} EncodingStoreFill;

static void
liststore_insert_encoding (gpointer key,
                           TerminalEncoding *encoding,
                           EncodingStoreFill *fill)
{
	EncodingItem *item;

	if (!terminal_encoding_is_valid (encoding) ||
	    encoding->is_active != fill->active)
		return;

	item = encoding_item_new (encoding);
	g_list_store_append (fill->store, item);
	g_object_unref (item);
}

static GtkSelectionModel *
encodings_create_selection (GListStore *store,
                            GtkWidget  *view)
{
	GtkSingleSelection *selection;

	selection = gtk_single_selection_new (G_LIST_MODEL (store));
	gtk_single_selection_set_autoselect (selection, TRUE);

	/* GtkColumnView does not own its selection model; the caller
	 * must keep a reference for the lifetime of the dialog. */
	gtk_column_view_set_model (GTK_COLUMN_VIEW (view),
	                           GTK_SELECTION_MODEL (selection));

	return GTK_SELECTION_MODEL (selection);
}

static void
encodings_list_changed_cb (TerminalApp *app,
                           EncodingDialogData *data)
{
	EncodingStoreFill fill;

	g_list_store_remove_all (data->available_store);
	g_list_store_remove_all (data->active_store);

	fill.store = data->available_store;
	fill.active = FALSE;
	g_hash_table_foreach (terminal_app_get_encodings (app), (GHFunc) liststore_insert_encoding, &fill);

	fill.store = data->active_store;
	fill.active = TRUE;
	g_hash_table_foreach (terminal_app_get_encodings (app), (GHFunc) liststore_insert_encoding, &fill);
}

static void
encoding_dialog_data_free (EncodingDialogData *data)
{
	g_signal_handlers_disconnect_by_func (terminal_app_get (),
	                                      G_CALLBACK (encodings_list_changed_cb),
	                                      data);

	g_clear_object (&data->available_store);
	g_clear_object (&data->active_store);
	g_clear_object (&data->available_selection);
	g_clear_object (&data->active_selection);
	g_free (data);
}

static void
encoding_label_setup (GtkSignalListItemFactory *factory,
                      GtkListItem *list_item,
                      gpointer user_data)
{
	GtkWidget *label;

	label = gtk_label_new ("");
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_hexpand (label, TRUE);

	gtk_list_item_set_child (list_item, label);
}

static void
encoding_label_bind (GtkSignalListItemFactory *factory,
                     GtkListItem *list_item,
                     gpointer user_data)
{
	GtkWidget *label = gtk_list_item_get_child (list_item);
	GObject *item = gtk_list_item_get_item (list_item);
	const char *property = user_data;
	char *text = NULL;

	g_object_get (item, property, &text, NULL);
	gtk_label_set_text (GTK_LABEL (label), text);
	g_free (text);
}

static GtkColumnViewColumn *
encodings_create_column (const char *title,
                         const char *property)
{
	GtkListItemFactory *factory;
	GtkColumnViewColumn *column;
	GtkExpression *expression;
	GtkSorter *sorter;

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
	                  G_CALLBACK (encoding_label_setup), NULL);
	g_signal_connect (factory, "bind",
	                  G_CALLBACK (encoding_label_bind), (gpointer) property);

	column = gtk_column_view_column_new (title, factory);

	gtk_column_view_column_set_resizable (column, TRUE);
	gtk_column_view_column_set_expand (column, TRUE);

	expression = gtk_property_expression_new (ENCODING_TYPE_ITEM, NULL, property);
	sorter = (GtkSorter *) gtk_string_sorter_new (expression);
	gtk_column_view_column_set_sorter (column, sorter);
	gtk_expression_unref (expression);
	g_object_unref (sorter);

	return column;
}

void
terminal_encoding_dialog_show (GtkWindow *transient_parent)
{
	TerminalApp *app;
	EncodingDialogData *data;
	GtkWidget *available_label, *displayed_label;
	GtkWidget *available_scroll, *buttons_box, *displayed_scroll;
	GtkWidget *grid;
	GtkColumnViewColumn *name_column, *charset_column, *active_name_column;

	if (encoding_dialog)
	{
		gtk_window_set_transient_for (GTK_WINDOW (encoding_dialog), transient_parent);
		gtk_window_present (GTK_WINDOW (encoding_dialog));
		return;
	}

	data = g_new (EncodingDialogData, 1);

	if (!terminal_util_load_builder_resource (TERMINAL_RESOURCES_PATH_PREFIX G_DIR_SEPARATOR_S "ui/encodings-dialog.ui",
	                                      "encodings-dialog", &data->dialog,
	                                      "add-button", &data->add_button,
	                                      "remove-button", &data->remove_button,
	                                      "available-treeview", &data->available_view,
	                                      "displayed-treeview", &data->active_view,
	                                      "helpbutton1", &data->help_button,
	                                      "closebutton1", &data->close_button,
	                                      "available-label", &available_label,
	                                      "displayed-label", &displayed_label,
	                                      "scrolledwindow2", &available_scroll,
	                                      "hbox27", &buttons_box,
	                                      "scrolledwindow3", &displayed_scroll,
	                                      "table33", &grid,
	                                      NULL))
	{
		g_free (data);
		return;
	}

	g_object_set_data_full (G_OBJECT (data->dialog), "GT::Data", data, (GDestroyNotify) encoding_dialog_data_free);

	gtk_window_set_transient_for (GTK_WINDOW (data->dialog), transient_parent);

	/* GtkBuilder parents <child> widgets of a GtkGrid but cannot
	 * position them (GTK4 has no <packing>), so attach each
	 * child to its cell here. */
	terminal_util_grid_attach_child (grid, available_label, 0, 0, 1, 1);
	terminal_util_grid_attach_child (grid, displayed_label, 2, 0, 1, 1);
	terminal_util_grid_attach_child (grid, available_scroll, 0, 1, 1, 1);
	terminal_util_grid_attach_child (grid, buttons_box, 1, 1, 1, 1);
	terminal_util_grid_attach_child (grid, displayed_scroll, 2, 1, 1, 1);

	/* buttons */
	g_signal_connect (data->add_button, "clicked",
	                  G_CALLBACK (button_clicked_cb), data);

	g_signal_connect (data->remove_button, "clicked",
	                  G_CALLBACK (button_clicked_cb), data);

	data->available_store = g_list_store_new (ENCODING_TYPE_ITEM);
	data->active_store = g_list_store_new (ENCODING_TYPE_ITEM);

	/* List view of available encodings */
	name_column = encodings_create_column (_("_Description"), "name");
	gtk_column_view_append_column (GTK_COLUMN_VIEW (data->available_view), name_column);

	charset_column = encodings_create_column (_("_Encoding"), "charset");
	gtk_column_view_append_column (GTK_COLUMN_VIEW (data->available_view), charset_column);
	g_object_unref (charset_column);

	data->available_selection = encodings_create_selection (data->available_store, data->available_view);
	g_signal_connect (data->available_selection, "selection-changed",
	                  G_CALLBACK (selection_changed_cb), data);

	/* List view of selected encodings */
	active_name_column = encodings_create_column (_("_Description"), "name");
	gtk_column_view_append_column (GTK_COLUMN_VIEW (data->active_view), active_name_column);

	charset_column = encodings_create_column (_("_Encoding"), "charset");
	gtk_column_view_append_column (GTK_COLUMN_VIEW (data->active_view), charset_column);
	g_object_unref (charset_column);

	/* Add the data */

	data->active_selection = encodings_create_selection (data->active_store, data->active_view);
	g_signal_connect (data->active_selection, "selection-changed",
	                  G_CALLBACK (selection_changed_cb), data);

	app = terminal_app_get ();
	encodings_list_changed_cb (app, data);
	g_signal_connect (app, "encoding-list-changed",
	                  G_CALLBACK (encodings_list_changed_cb), data);

	/* Sort by description, like the old tree view did */
	gtk_column_view_sort_by_column (GTK_COLUMN_VIEW (data->available_view), name_column, GTK_SORT_ASCENDING);
	gtk_column_view_sort_by_column (GTK_COLUMN_VIEW (data->active_view), active_name_column, GTK_SORT_ASCENDING);
	g_object_unref (name_column);
	g_object_unref (active_name_column);

	g_signal_connect (data->help_button, "clicked",
	                  G_CALLBACK (help_button_clicked_cb), data->dialog);
	g_signal_connect (data->close_button, "clicked",
	                  G_CALLBACK (close_button_clicked_cb), data->dialog);

	gtk_window_present (GTK_WINDOW (data->dialog));

	encoding_dialog = data->dialog;
	/* GTK4's gtk_window_destroy() emits no "destroy" signal; "unrealize"
	 * is emitted when the window is hidden and unrealized for destruction. */
	g_signal_connect (data->dialog, "unrealize",
	                  G_CALLBACK (encoding_dialog_disposed), &encoding_dialog);
}

GHashTable *
terminal_encodings_get_builtins (void)
{
	GHashTable *encodings_hashtable;
	guint i;
	TerminalEncoding *encoding;

	encodings_hashtable = g_hash_table_new_full (g_str_hash, g_str_equal,
	                      NULL,
	                      (GDestroyNotify) terminal_encoding_unref);

	/* Placeholder entry for the current locale's charset */
	encoding = terminal_encoding_new ("current",
	                                  _("Current Locale"),
	                                  FALSE,
	                                  TRUE);
	g_hash_table_insert (encodings_hashtable,
	                     (gpointer) terminal_encoding_get_id (encoding),
	                     encoding);

	for (i = 0; i < G_N_ELEMENTS (encodings); ++i)
	{
		encoding = terminal_encoding_new (encodings[i].charset,
		                                  _(encodings[i].name),
		                                  FALSE,
		                                  FALSE);
		g_hash_table_insert (encodings_hashtable,
		                     (gpointer) terminal_encoding_get_id (encoding),
		                     encoding);
	}

	return encodings_hashtable;
}
