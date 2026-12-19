/* GTK - The GIMP Toolkit
 * Copyright (C) 1995-1997 Peter Mattis, Spencer Kimball and Josh MacDonald
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 */

/*
 * Modified by the GTK+ Team and others 1997-2000.  See the AUTHORS
 * file for a list of people on the GTK+ Team.  See the ChangeLog
 * files for a list of changes.  These files are distributed with
 * GTK+ at ftp://ftp.gtk.org/pub/gtk/.
 */

#ifndef __nexaris_COLOR_SELECTION_DIALOG_H__
#define __nexaris_COLOR_SELECTION_DIALOG_H__

#include <glib.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define Nexaris_TYPE_COLOR_SELECTION_DIALOG            (nexaris_color_selection_dialog_get_type ())
#define Nexaris_COLOR_SELECTION_DIALOG(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_COLOR_SELECTION_DIALOG, NexarisColorSelectionDialog))
#define Nexaris_COLOR_SELECTION_DIALOG_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_TYPE_COLOR_SELECTION_DIALOG, NexarisColorSelectionDialogClass))
#define Nexaris_IS_COLOR_SELECTION_DIALOG(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_COLOR_SELECTION_DIALOG))
#define Nexaris_IS_COLOR_SELECTION_DIALOG_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), Nexaris_TYPE_COLOR_SELECTION_DIALOG))
#define Nexaris_COLOR_SELECTION_DIALOG_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), Nexaris_TYPE_COLOR_SELECTION_DIALOG, NexarisColorSelectionDialogClass))

typedef struct _NexarisColorSelectionDialog       NexarisColorSelectionDialog;
typedef struct _NexarisColorSelectionDialogClass  NexarisColorSelectionDialogClass;

struct _NexarisColorSelectionDialog
{
  /* GtkDialog was removed in GTK4; use GtkWindow instead */
  GtkWindow parent_instance;

  GtkWidget *colorsel;
  GtkWidget *ok_button;
  GtkWidget *cancel_button;
  GtkWidget *help_button;
};

struct _NexarisColorSelectionDialogClass
{
  GtkWindowClass parent_class;

  /* Padding for future expansion */
  void (*_gtk_reserved1) (void);
  void (*_gtk_reserved2) (void);
  void (*_gtk_reserved3) (void);
  void (*_gtk_reserved4) (void);
};

/* ColorSelectionDialog */
GType      nexaris_color_selection_dialog_get_type            (void) G_GNUC_CONST;
GtkWidget* nexaris_color_selection_dialog_new                 (const gchar *title);
GtkWidget* nexaris_color_selection_dialog_get_color_selection (NexarisColorSelectionDialog *colorsel);

G_END_DECLS

#endif /* __nexaris_COLOR_SELECTION_DIALOG_H__ */
