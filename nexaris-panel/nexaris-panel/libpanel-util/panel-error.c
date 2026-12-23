/*
 * panel-error.c: an easy-to-use error dialog
 *
 * Copyright (C) 2008 Novell, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * Originally based on code from panel-util.c (there was no relevant copyright
 * header at the time).
 *
 * Originally based on code from panel-util.c (there was no relevant copyright
 * header at the time), but the code was:
 * Copyright (C) Novell, Inc. (for the panel_g_utf8_strstrcase() code)
 * Copyright (C) Dennis Cranston (for the panel_g_lookup_in_data_dirs() code)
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
 * Authors:
 *	Vincent Untz <vuntz@gnome.org>
 */

#include <glib/gi18n.h>

#include <gtk/gtk.h>

#include "panel-error.h"

static GtkWidget *
panel_error_dialog_gtk4 (GtkWindow  *parent,
			 PANEL_UTIL_SCREEN  *screen,
			 const char *dialog_class,
			 gboolean    auto_destroy,
			 const char *primary_text,
			 const char *secondary_text)
{
	GtkWidget *dialog;
	GtkWidget *content;
	GtkWidget *label;
	GtkWidget *button;
	char      *freeme;

	freeme = NULL;

	if (primary_text == NULL) {
		g_warning ("NULL dialog");
		 /* No need to translate this, this should NEVER happen */
		freeme = g_strdup_printf ("Error with displaying error "
					  "for dialog of class %s",
					  dialog_class);
		primary_text = freeme;
	}

	dialog = gtk_window_new ();
	gtk_window_set_title (GTK_WINDOW (dialog), _("Error"));
	gtk_window_set_modal (GTK_WINDOW (dialog), FALSE);
	gtk_window_set_default_size (GTK_WINDOW (dialog), 360, -1);

	if (parent)
		gtk_window_set_transient_for (GTK_WINDOW (dialog), parent);

	content = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_set_margin_top (content, 12);
	gtk_widget_set_margin_bottom (content, 12);
	gtk_widget_set_margin_start (content, 12);
	gtk_widget_set_margin_end (content, 12);
	gtk_window_set_child (GTK_WINDOW (dialog), content);

	label = gtk_label_new (primary_text);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_selectable (GTK_LABEL (label), TRUE);
	gtk_box_append (GTK_BOX (content), label);

	if (secondary_text != NULL) {
		label = gtk_label_new (secondary_text);
		gtk_label_set_xalign (GTK_LABEL (label), 0.0);
		gtk_label_set_wrap (GTK_LABEL (label), TRUE);
		gtk_label_set_selectable (GTK_LABEL (label), TRUE);
		gtk_widget_add_css_class (label, "dim-label");
		gtk_box_append (GTK_BOX (content), label);
	}

	button = gtk_button_new_with_label (_("Close"));
	gtk_widget_set_halign (button, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (content), button);

	g_signal_connect_swapped (button, "clicked",
				  G_CALLBACK (gtk_window_destroy),
				  dialog);

	gtk_window_present (GTK_WINDOW (dialog));

	if (freeme)
		g_free (freeme);

	return dialog;
}

GtkWidget *
panel_error_dialog (GtkWindow  *parent,
		    PANEL_UTIL_SCREEN  *screen,
		    const char *dialog_class,
		    gboolean    auto_destroy,
		    const char *primary_text,
		    const char *secondary_text)
{
	return panel_error_dialog_gtk4 (parent, screen, dialog_class,
					auto_destroy, primary_text, secondary_text);
}
