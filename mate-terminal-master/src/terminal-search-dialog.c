/*
 * Copyright © 2005 Paolo Maggi
 * Copyright © 2010 Red Hat (Red Hat author: Behdad Esfahbod)
 * Copyright (C) 2012-2021 MATE Developers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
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
 */

#include "config.h"

#include <string.h>

#include "terminal-search-dialog.h"
#include "terminal-intl.h"
#include "terminal-util.h"

#define PCRE2_CODE_UNIT_WIDTH 0
#include <pcre2.h>

static GQuark
get_quark (void)
{
	static GQuark quark = 0;

	if (G_UNLIKELY (!quark))
		quark = g_quark_from_static_string ("GT:data");

	return quark;
}

#define TERMINAL_SEARCH_DIALOG_GET_PRIVATE(object) \
  ((TerminalSearchDialogPrivate *) g_object_get_qdata (G_OBJECT (object), get_quark ()))

#define GET_FLAG(widget) gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (priv->widget))

typedef struct _TerminalSearchDialogPrivate
{
	GtkWidget *dialog;
	GtkWidget *search_text_entry;
	GtkWidget *match_case_checkbutton;
	GtkWidget *entire_word_checkbutton;
	GtkWidget *regex_checkbutton;
	GtkWidget *backwards_checkbutton;
	GtkWidget *wrap_around_checkbutton;
	GtkWidget *find_button;

	/* Cached regex */
	VteRegex *regex;
	guint32 regex_compile_flags;
} TerminalSearchDialogPrivate;

typedef struct
{
	void     (*callback) (GtkWidget *dialog, int response, gpointer user_data);
	gpointer  user_data;
} SearchDialogResponse;

static void update_sensitivity (TerminalSearchDialogPrivate *priv);
static void cancel_button_clicked_cb (GtkButton *button,
                                      TerminalSearchDialogPrivate *priv);
static gboolean close_request_cb (GtkWindow *window,
                                  gpointer   user_data);
static void find_button_clicked_cb (GtkButton *button,
                                    TerminalSearchDialogPrivate *priv);
static void terminal_search_dialog_private_destroy (TerminalSearchDialogPrivate *priv);

static void
search_entry_changed_cb (GtkEditable *editable G_GNUC_UNUSED,
                         TerminalSearchDialogPrivate *priv)
{
	update_sensitivity (priv);
}

static void
checkbutton_toggled_cb (GtkToggleButton *toggle G_GNUC_UNUSED,
                        TerminalSearchDialogPrivate *priv)
{
	update_sensitivity (priv);
}

GtkWidget *
terminal_search_dialog_new (GtkWindow   *parent)
{
	TerminalSearchDialogPrivate *priv;
	GtkWidget *dialog, *content_box, *grid, *label, *entry, *button_box, *button;

	priv = g_new0 (TerminalSearchDialogPrivate, 1);

	dialog = gtk_window_new ();
	gtk_window_set_title (GTK_WINDOW (dialog), _("Find"));
	gtk_window_set_transient_for (GTK_WINDOW (dialog), parent);
	gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_destroy_with_parent (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_resizable (GTK_WINDOW (dialog), FALSE);

	content_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_set_margin_top (content_box, 12);
	gtk_widget_set_margin_bottom (content_box, 12);
	gtk_widget_set_margin_start (content_box, 12);
	gtk_widget_set_margin_end (content_box, 12);
	gtk_window_set_child (GTK_WINDOW (dialog), content_box);

	grid = gtk_grid_new ();
	gtk_grid_set_row_spacing (GTK_GRID (grid), 6);
	gtk_grid_set_column_spacing (GTK_GRID (grid), 6);
	gtk_box_append (GTK_BOX (content_box), grid);

	label = gtk_label_new (_("Search for:"));
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_grid_attach (GTK_GRID (grid), label, 0, 0, 1, 1);

	entry = gtk_entry_new ();
	gtk_widget_set_hexpand (entry, TRUE);
	gtk_widget_set_size_request (entry, 300, -1);
	gtk_grid_attach (GTK_GRID (grid), entry, 1, 0, 1, 1);
	priv->search_text_entry = entry;

	priv->match_case_checkbutton = gtk_check_button_new_with_label (_("Match case"));
	gtk_grid_attach (GTK_GRID (grid), priv->match_case_checkbutton, 0, 1, 2, 1);

	priv->entire_word_checkbutton = gtk_check_button_new_with_label (_("Entire word"));
	gtk_grid_attach (GTK_GRID (grid), priv->entire_word_checkbutton, 0, 2, 2, 1);

	priv->regex_checkbutton = gtk_check_button_new_with_label (_("Regular expression"));
	gtk_grid_attach (GTK_GRID (grid), priv->regex_checkbutton, 0, 3, 2, 1);

	priv->backwards_checkbutton = gtk_check_button_new_with_label (_("Search backwards"));
	gtk_grid_attach (GTK_GRID (grid), priv->backwards_checkbutton, 0, 4, 1, 1);

	priv->wrap_around_checkbutton = gtk_check_button_new_with_label (_("Wrap around"));
	gtk_grid_attach (GTK_GRID (grid), priv->wrap_around_checkbutton, 1, 4, 1, 1);

	button_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign (button_box, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (content_box), button_box);

	button = gtk_button_new_with_label (_("Cancel"));
	g_signal_connect (button, "clicked",
	                  G_CALLBACK (cancel_button_clicked_cb), priv);
	gtk_box_append (GTK_BOX (button_box), button);

	priv->find_button = gtk_button_new_with_label (_("Find"));
	gtk_widget_add_css_class (priv->find_button, "suggested-action");
	g_signal_connect (priv->find_button, "clicked",
	                  G_CALLBACK (find_button_clicked_cb), priv);
	gtk_box_append (GTK_BOX (button_box), priv->find_button);

	priv->dialog = dialog;

	g_signal_connect (entry, "changed",
	                  G_CALLBACK (search_entry_changed_cb), priv);
	g_signal_connect (priv->regex_checkbutton, "toggled",
	                  G_CALLBACK (checkbutton_toggled_cb), priv);
	g_signal_connect (priv->entire_word_checkbutton, "toggled",
	                  G_CALLBACK (checkbutton_toggled_cb), priv);
	g_signal_connect (priv->match_case_checkbutton, "toggled",
	                  G_CALLBACK (checkbutton_toggled_cb), priv);
	g_signal_connect (priv->backwards_checkbutton, "toggled",
	                  G_CALLBACK (checkbutton_toggled_cb), priv);
	g_signal_connect (priv->wrap_around_checkbutton, "toggled",
	                  G_CALLBACK (checkbutton_toggled_cb), priv);

	gtk_window_set_default_widget (GTK_WINDOW (dialog), priv->find_button);

	g_signal_connect (dialog, "close-request",
	                  G_CALLBACK (close_request_cb), dialog);

	update_sensitivity (priv);

	g_object_set_qdata_full (G_OBJECT (dialog), get_quark (), priv,
	                         (GDestroyNotify) terminal_search_dialog_private_destroy);

	return GTK_WIDGET (dialog);
}

void
terminal_search_dialog_set_response_callback (GtkWidget   *dialog,
                                              GCallback    callback,
                                              gpointer     user_data)
{
	SearchDialogResponse *response;

	g_return_if_fail (GTK_IS_WINDOW (dialog));

	response = g_new0 (SearchDialogResponse, 1);
	response->callback = (void (*) (GtkWidget *, int, gpointer)) callback;
	response->user_data = user_data;

	g_object_set_qdata_full (G_OBJECT (dialog),
	                         g_quark_from_static_string ("GT:response"),
	                         response, g_free);
}

void
terminal_search_dialog_present (GtkWidget *dialog)
{
	TerminalSearchDialogPrivate *priv;

	g_return_if_fail (GTK_IS_WINDOW (dialog));

	priv = TERMINAL_SEARCH_DIALOG_GET_PRIVATE (dialog);
	g_return_if_fail (priv);

	gtk_window_present (GTK_WINDOW (dialog));
	gtk_widget_grab_focus (priv->search_text_entry);
}

static void
terminal_search_dialog_private_destroy (TerminalSearchDialogPrivate *priv)
{
	if (priv->regex)
		vte_regex_unref (priv->regex);

	g_free (priv);
}

static void
update_sensitivity (TerminalSearchDialogPrivate *priv)
{
	const gchar *search_string;
	gboolean valid;

	if (priv->regex)
	{
		vte_regex_unref (priv->regex);
		priv->regex = NULL;
	}

	search_string = gtk_editable_get_text (GTK_EDITABLE (priv->search_text_entry));
	g_return_if_fail (search_string != NULL);

	valid = *search_string != '\0';

	if (valid && GET_FLAG (regex_checkbutton))
	{
		/* Check that the regex is valid */
		valid = NULL != terminal_search_dialog_get_regex (priv->dialog);
		/* TODO show the error message somewhere */
	}

	gtk_widget_set_sensitive (priv->find_button, valid);
	gtk_widget_set_sensitive (priv->dialog, TRUE);
}

static void
cancel_button_clicked_cb (GtkButton *button G_GNUC_UNUSED,
                          TerminalSearchDialogPrivate *priv)
{
	gtk_widget_set_visible (GTK_WIDGET (priv->dialog), FALSE);
}

static gboolean
close_request_cb (GtkWindow *window G_GNUC_UNUSED,
                  gpointer   user_data G_GNUC_UNUSED)
{
	/* The search dialog is reused; hide instead of destroying. */
	gtk_widget_set_visible (GTK_WIDGET (user_data), FALSE);
	return TRUE;
}

static void
find_button_clicked_cb (GtkButton *button G_GNUC_UNUSED,
                        TerminalSearchDialogPrivate *priv)
{
	SearchDialogResponse *response;
	const gchar *str;

	str = gtk_editable_get_text (GTK_EDITABLE (priv->search_text_entry));
	if (*str == '\0')
		return;

	response = g_object_get_qdata (G_OBJECT (priv->dialog),
	                               g_quark_from_static_string ("GT:response"));
	if (response && response->callback)
		response->callback (priv->dialog,
		                    GTK_RESPONSE_ACCEPT,
		                    response->user_data);

	gtk_widget_set_visible (GTK_WIDGET (priv->dialog), FALSE);
}

void
terminal_search_dialog_set_search_text (GtkWidget   *dialog,
                                        const gchar *text)
{
	TerminalSearchDialogPrivate *priv;

	g_return_if_fail (GTK_IS_WINDOW (dialog));
	g_return_if_fail (text != NULL);

	priv = TERMINAL_SEARCH_DIALOG_GET_PRIVATE (dialog);
	g_return_if_fail (priv);

	gtk_editable_set_text (GTK_EDITABLE (priv->search_text_entry), text);

	gtk_widget_set_sensitive (priv->find_button, (*text != '\0'));
}

const gchar *
terminal_search_dialog_get_search_text (GtkWidget *dialog)
{
	TerminalSearchDialogPrivate *priv;

	g_return_val_if_fail (GTK_IS_WINDOW (dialog), NULL);

	priv = TERMINAL_SEARCH_DIALOG_GET_PRIVATE (dialog);
	g_return_val_if_fail (priv, NULL);

	return gtk_editable_get_text (GTK_EDITABLE (priv->search_text_entry));
}

TerminalSearchFlags
terminal_search_dialog_get_search_flags (GtkWidget *dialog)
{
	TerminalSearchDialogPrivate *priv;
	TerminalSearchFlags flags = 0;

	g_return_val_if_fail (GTK_IS_WINDOW (dialog), flags);

	priv = TERMINAL_SEARCH_DIALOG_GET_PRIVATE (dialog);
	g_return_val_if_fail (priv, flags);

	if (GET_FLAG (backwards_checkbutton))
		flags |= TERMINAL_SEARCH_FLAG_BACKWARDS;

	if (GET_FLAG (wrap_around_checkbutton))
		flags |= TERMINAL_SEARCH_FLAG_WRAP_AROUND;

	return flags;
}

VteRegex *
terminal_search_dialog_get_regex (GtkWidget *dialog)
{
	TerminalSearchDialogPrivate *priv;
	guint32 compile_flags;
	const char *text, *pattern;

	g_return_val_if_fail (GTK_IS_WINDOW (dialog), NULL);

	priv = TERMINAL_SEARCH_DIALOG_GET_PRIVATE (dialog);
	g_return_val_if_fail (priv, NULL);

	pattern = text = terminal_search_dialog_get_search_text (dialog);

	compile_flags = PCRE2_MULTILINE | PCRE2_UTF | PCRE2_NO_UTF_CHECK;

	if (!GET_FLAG (match_case_checkbutton))
		compile_flags |= PCRE2_CASELESS;

	if (GET_FLAG (regex_checkbutton))
		compile_flags |= PCRE2_UCP;
	else
		pattern = g_regex_escape_string (text, -1);

	if (GET_FLAG (entire_word_checkbutton))
	{
		const char *old_pattern = pattern;
		pattern = g_strdup_printf ("\\b%s\\b", pattern);
		if (old_pattern != text)
			g_free ((char *) old_pattern);
	}

	if (!priv->regex || priv->regex_compile_flags != compile_flags)
	{
		priv->regex_compile_flags = compile_flags;
		if (priv->regex)
			vte_regex_unref (priv->regex);

		/* TODO Error handling */
		priv->regex = vte_regex_new_for_search(pattern, -1,
						       compile_flags, NULL);

	}

	if (pattern != text)
		g_free ((char *) pattern);

	return priv->regex;
}
