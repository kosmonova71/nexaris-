/* GTK - The GIMP Toolkit
 * Copyright (C) 2000 Red Hat, Inc.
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

#ifndef __nexaris_COLOR_SELECTION_H__
#define __nexaris_COLOR_SELECTION_H__

#include <glib.h>
#include <gtk/gtk.h>

/* GTK4 compatibility: GdkScreen was removed in GTK4. */
#ifdef GDK_TYPE_SURFACE
typedef GdkDisplay GdkScreen;
#endif

G_BEGIN_DECLS

#define Nexaris_TYPE_COLOR_SELECTION			(nexaris_color_selection_get_type ())
#define Nexaris_COLOR_SELECTION(obj)			(G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_COLOR_SELECTION, NexarisColorSelection))
#define Nexaris_COLOR_SELECTION_CLASS(klass)		(G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_TYPE_COLOR_SELECTION, NexarisColorSelectionClass))
#define Nexaris_IS_COLOR_SELECTION(obj)			(G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_COLOR_SELECTION))
#define Nexaris_IS_COLOR_SELECTION_CLASS(klass)		(G_TYPE_CHECK_CLASS_TYPE ((klass), Nexaris_TYPE_COLOR_SELECTION))
#define Nexaris_COLOR_SELECTION_GET_CLASS(obj)              (G_TYPE_INSTANCE_GET_CLASS ((obj), Nexaris_TYPE_COLOR_SELECTION, NexarisColorSelectionClass))

typedef struct _NexarisColorSelection       NexarisColorSelection;
typedef struct _NexarisColorSelectionClass  NexarisColorSelectionClass;
typedef struct _NexarisColorSelectionPrivate    NexarisColorSelectionPrivate;

typedef void (* NexarisColorSelectionChangePaletteFunc) (const GdkRGBA    *colors,
                                                     gint               n_colors);
typedef void (* NexarisColorSelectionChangePaletteWithScreenFunc) (GdkScreen         *screen,
							       const GdkRGBA    *colors,
							       gint               n_colors);

struct _NexarisColorSelection
{
  GtkBox parent_instance;

  /* < private_data > */
  NexarisColorSelectionPrivate *private_data;
};

struct _NexarisColorSelectionClass
{
  GtkBoxClass parent_class;

  void (*color_changed)	(NexarisColorSelection *color_selection);

  /* Padding for future expansion */
  void (*_gtk_reserved1) (void);
  void (*_gtk_reserved2) (void);
  void (*_gtk_reserved3) (void);
  void (*_gtk_reserved4) (void);
};

/* ColorSelection */

GType      nexaris_color_selection_get_type                (void) G_GNUC_CONST;
GtkWidget *nexaris_color_selection_new                     (void);
gboolean   nexaris_color_selection_get_has_opacity_control (NexarisColorSelection *colorsel);
void       nexaris_color_selection_set_has_opacity_control (NexarisColorSelection *colorsel,
							gboolean           has_opacity);
gboolean   nexaris_color_selection_get_has_palette         (NexarisColorSelection *colorsel);
void       nexaris_color_selection_set_has_palette         (NexarisColorSelection *colorsel,
							gboolean           has_palette);

void     nexaris_color_selection_set_current_rgba   (NexarisColorSelection *colorsel,
						  const GdkRGBA    *color);
void     nexaris_color_selection_set_current_alpha   (NexarisColorSelection *colorsel,
						  guint16            alpha);
void     nexaris_color_selection_get_current_rgba   (NexarisColorSelection *colorsel,
						  GdkRGBA          *color);
guint16  nexaris_color_selection_get_current_alpha   (NexarisColorSelection *colorsel);
void     nexaris_color_selection_set_previous_color  (NexarisColorSelection *colorsel,
						  const GdkRGBA    *color);
void     nexaris_color_selection_set_previous_alpha  (NexarisColorSelection *colorsel,
						  guint16            alpha);
void     nexaris_color_selection_get_previous_color  (NexarisColorSelection *colorsel,
						  GdkRGBA          *color);
guint16  nexaris_color_selection_get_previous_alpha  (NexarisColorSelection *colorsel);

gboolean nexaris_color_selection_is_adjusting        (NexarisColorSelection *colorsel);

gboolean nexaris_color_selection_palette_from_string (const gchar       *str,
                                                  GdkRGBA         **colors,
                                                  gint              *n_colors);
gchar*   nexaris_color_selection_palette_to_string   (const GdkRGBA    *colors,
                                                  gint               n_colors);

#ifndef GTK_DISABLE_DEPRECATED
#ifndef GDK_MULTIHEAD_SAFE
NexarisColorSelectionChangePaletteFunc           nexaris_color_selection_set_change_palette_hook             (NexarisColorSelectionChangePaletteFunc           func);
#endif
#endif

NexarisColorSelectionChangePaletteWithScreenFunc nexaris_color_selection_set_change_palette_with_screen_hook (NexarisColorSelectionChangePaletteWithScreenFunc func);

#ifndef GTK_DISABLE_DEPRECATED
/* Deprecated calls: */
void nexaris_color_selection_set_color         (NexarisColorSelection *colorsel,
					    gdouble           *color);
void nexaris_color_selection_get_color         (NexarisColorSelection *colorsel,
					    gdouble           *color);
#endif /* GTK_DISABLE_DEPRECATED */

G_END_DECLS

#endif /* __nexaris_COLOR_SELECTION_H__ */
