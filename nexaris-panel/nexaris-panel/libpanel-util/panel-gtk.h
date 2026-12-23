/*
 * panel-gtk.h: various small extensions to gtk+
 *
 * Copyright (C) 2009-2010 Novell, Inc.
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

#ifndef PANEL_GTK_H
#define PANEL_GTK_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_GTK_BUILDER_GET(builder, name) GTK_WIDGET (gtk_builder_get_object (builder, name))

/* Minimal GtkDialog replacement: a GtkWindow with a content area and
 * a button box; buttons emit the "response" signal. */
typedef struct _PanelDialog PanelDialog;

#define PANEL_TYPE_DIALOG (panel_dialog_get_type ())
GType panel_dialog_get_type (void);
#define PANEL_DIALOG(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), panel_dialog_get_type (), PanelDialog))
#define PANEL_IS_DIALOG(obj) (G_TYPE_CHECK_INSTANCE_TYPE ((obj), panel_dialog_get_type ()))

GtkWidget *panel_dialog_new                     (GtkWindow   *parent,
                                                  const gchar *title);
GtkWidget *panel_dialog_get_content              (PanelDialog *dialog);
GtkWidget *panel_dialog_add_button               (PanelDialog *dialog,
                                                  const gchar *button_text,
                                                  const gchar *icon_name,
                                                  gint         response_id);
void       panel_dialog_set_default_response     (PanelDialog *dialog,
                                                  gint         response_id);

GtkWidget *panel_message_dialog_new              (GtkWindow     *parent,
                                                  GtkMessageType type,
                                                  const gchar   *message);
void       panel_message_dialog_set_secondary_text (GtkWidget    *dialog,
                                                  const gchar   *secondary_text);

GtkWidget* panel_image_menu_item_new_from_icon (const gchar *icon_name,
						const gchar *label_name);
GtkWidget* panel_image_menu_item_new_from_gicon (GIcon       *gicon,
						 const gchar *label_name);
GtkWidget* panel_check_menu_item_new (GtkWidget *widget_check);

#ifdef __cplusplus
}
#endif

#endif /* PANEL_GTK_H */
