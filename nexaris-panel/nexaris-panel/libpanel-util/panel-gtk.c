/*
 * panel-gtk.c: various small extensions to gtk+
 *
 * Copyright (C) 2010 Novell, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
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

#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include "panel-gtk.h"
#include "panel-cleanup.h"

/* GtkDialog, GtkFileChooser and GtkMenuItem were removed in GTK4;
 * the helpers in this file only exist for GTK3 builds. */

/* --- GTK4 PanelDialog: minimal GtkDialog replacement --- */

struct _PanelDialog {
	GtkWindow  parent;
	GtkWidget *content_box;
	GtkWidget *button_box;
	GtkWidget *default_button;
};

typedef struct {
	GtkWindowClass parent_class;
} PanelDialogClass;

enum {
	SIGNAL_RESPONSE,
	LAST_SIGNAL
};

static guint panel_dialog_signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE (PanelDialog, panel_dialog, GTK_TYPE_WINDOW)

static void
panel_dialog_class_init (PanelDialogClass *klass)
{
	panel_dialog_signals[SIGNAL_RESPONSE] =
		g_signal_new ("response",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      0,
			      NULL, NULL,
			      g_cclosure_marshal_VOID__INT,
			      G_TYPE_NONE, 1, G_TYPE_INT);
}

static void
panel_dialog_init (PanelDialog *self)
{
	GtkWidget *vbox;

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_set_margin_top (vbox, 12);
	gtk_widget_set_margin_bottom (vbox, 12);
	gtk_widget_set_margin_start (vbox, 12);
	gtk_widget_set_margin_end (vbox, 12);
	gtk_window_set_child (GTK_WINDOW (self), vbox);

	self->content_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_box_append (GTK_BOX (vbox), self->content_box);

	self->button_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign (self->button_box, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (vbox), self->button_box);
}

static void
panel_dialog_button_clicked (GtkButton *button,
			     PanelDialog *dialog)
{
	gint response_id;

	response_id = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
							"panel-response-id"));
	g_signal_emit (dialog, panel_dialog_signals[SIGNAL_RESPONSE], 0,
		       response_id);
}

GtkWidget *
panel_dialog_new (GtkWindow   *parent,
		  const gchar *title)
{
	PanelDialog *dialog;

	dialog = g_object_new (PANEL_TYPE_DIALOG, NULL);

	if (title)
		gtk_window_set_title (GTK_WINDOW (dialog), title);

	gtk_window_set_modal (GTK_WINDOW (dialog), parent != NULL);
	if (parent)
		gtk_window_set_transient_for (GTK_WINDOW (dialog), parent);

	return GTK_WIDGET (dialog);
}

GtkWidget *
panel_dialog_get_content (PanelDialog *dialog)
{
	return dialog->content_box;
}

GtkWidget *
panel_dialog_add_button (PanelDialog *dialog,
			 const gchar *button_text,
			 const gchar *icon_name,
			 gint         response_id)
{
	GtkWidget *button;

	button = gtk_button_new_with_mnemonic (button_text);
	if (icon_name)
		gtk_button_set_icon_name (GTK_BUTTON (button), icon_name);

	g_object_set_data (G_OBJECT (button), "panel-response-id",
			   GINT_TO_POINTER (response_id));
	g_signal_connect (button, "clicked",
			  G_CALLBACK (panel_dialog_button_clicked), dialog);

	gtk_box_append (GTK_BOX (dialog->button_box), button);

	return button;
}

void
panel_dialog_set_default_response (PanelDialog *dialog,
				   gint         response_id)
{
	GtkWidget *child;

	dialog->default_button = NULL;
	for (child = gtk_widget_get_first_child (dialog->button_box);
	     child != NULL;
	     child = gtk_widget_get_next_sibling (child)) {
		gint id = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (child),
								    "panel-response-id"));
		if (id == response_id) {
			dialog->default_button = child;
			gtk_widget_grab_focus (child);
			break;
		}
	}
}

GtkWidget *
panel_message_dialog_new (GtkWindow     *parent,
			  GtkMessageType type,
			  const gchar   *message)
{
	GtkWidget *dialog;
	GtkWidget *label;
	GtkWidget *content;

	dialog = panel_dialog_new (parent, NULL);
	content = panel_dialog_get_content (PANEL_DIALOG (dialog));

	label = gtk_label_new (message);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_selectable (GTK_LABEL (label), TRUE);
	gtk_box_append (GTK_BOX (content), label);

	g_object_set_data (G_OBJECT (dialog), "panel-message-type",
			   GINT_TO_POINTER (type));

	return dialog;
}

void
panel_message_dialog_set_secondary_text (GtkWidget   *dialog,
					 const gchar *secondary_text)
{
	GtkWidget *label;
	GtkWidget *content;

	content = panel_dialog_get_content (PANEL_DIALOG (dialog));

	label = gtk_label_new (secondary_text);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_selectable (GTK_LABEL (label), TRUE);
	gtk_box_append (GTK_BOX (content), label);
}

/* --- GTK4 menu item helpers ---
 *
 * GtkMenuItem was removed in GTK4.  These helpers return a GtkButton
 * subclass that keeps the classic "activate" signal so existing call
 * sites work unchanged.
 */

typedef struct {
	GtkButton parent;
} PanelUtilMenuItem;

typedef struct {
	GtkButtonClass parent_class;
} PanelUtilMenuItemClass;

static guint panel_util_menu_item_signals[1];

GType panel_util_menu_item_get_type (void);
G_DEFINE_TYPE (PanelUtilMenuItem, panel_util_menu_item, GTK_TYPE_BUTTON)

static void
panel_util_menu_item_activate (GtkButton *button,
			       gpointer   user_data)
{
	g_signal_emit (button, panel_util_menu_item_signals[0], 0);
}

static void
panel_util_menu_item_class_init (PanelUtilMenuItemClass *klass)
{
	panel_util_menu_item_signals[0] =
		g_signal_new ("activate",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
			      0, NULL, NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE, 0);
}

static void
panel_util_menu_item_init (PanelUtilMenuItem *item)
{
	g_signal_connect (item, "clicked",
			  G_CALLBACK (panel_util_menu_item_activate), NULL);
}

static GtkWidget *
panel_util_menu_item_new (const gchar *icon_name,
			  GIcon      *gicon,
			  const gchar *label_name)
{
	GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget *image;
	GtkWidget *label;

	image = gtk_image_new ();
	if (gicon)
		gtk_image_set_from_gicon (GTK_IMAGE (image), gicon);
	else if (icon_name)
		gtk_image_set_from_icon_name (GTK_IMAGE (image), icon_name);
	gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
	gtk_box_append (GTK_BOX (box), image);

	label = gtk_label_new (label_name);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_box_append (GTK_BOX (box), label);

	gtk_button_set_child (GTK_BUTTON (gtk_button_new ()), NULL);
	{
		GtkWidget *item = g_object_new
			(panel_util_menu_item_get_type (), NULL);
		gtk_button_set_child (GTK_BUTTON (item), box);
		gtk_widget_set_visible (item, TRUE);
		return item;
	}
}

GtkWidget *
panel_image_menu_item_new_from_icon (const gchar *icon_name,
				     const gchar *label_name)
{
	return panel_util_menu_item_new (icon_name, NULL, label_name);
}

GtkWidget *
panel_image_menu_item_new_from_gicon (GIcon       *gicon,
				      const gchar *label_name)
{
	return panel_util_menu_item_new (NULL, gicon, label_name);
}

GtkWidget *
panel_check_menu_item_new (GtkWidget *widget_check)
{
	return widget_check;
}

