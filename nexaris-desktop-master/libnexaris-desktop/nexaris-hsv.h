/* HSV color selector for GTK+
 *
 * Copyright (C) 1999 The Free Software Foundation
 * Copyright (C) 2019-2021 Nexaris Developers
 *
 * Authors: Simon Budig <Simon.Budig@unix-ag.org> (original code)
 *          Federico Mena-Quintero <federico@gimp.org> (cleanup for GTK+)
 *          Jonathan Blandford <jrb@redhat.com> (cleanup for GTK+)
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
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * Modified by the GTK+ Team and others 1997-2000.  See the AUTHORS
 * file for a list of people on the GTK+ Team.  See the ChangeLog
 * files for a list of changes.  These files are distributed with
 * GTK+ at ftp://ftp.gtk.org/pub/gtk/.
 *
 * Modified to work internally in nexaris-desktop by Pablo Barciela 2019
 */

#ifndef __Nexaris_HSV_H__
#define __Nexaris_HSV_H__

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define Nexaris_TYPE_HSV            (nexaris_hsv_get_type ())
#define Nexaris_HSV(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_HSV, NexarisHSV))
#define Nexaris_HSV_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_TYPE_HSV, NexarisHSVClass))
#define Nexaris_IS_HSV(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_HSV))
#define Nexaris_IS_HSV_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), Nexaris_TYPE_HSV))
#define Nexaris_HSV_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), Nexaris_TYPE_HSV, NexarisHSVClass))

typedef struct _NexarisHSV              NexarisHSV;
typedef struct _NexarisHSVPrivate       NexarisHSVPrivate;
typedef struct _NexarisHSVClass         NexarisHSVClass;

struct _NexarisHSV
{
  GtkWidget parent_instance;

  /*< private >*/
  NexarisHSVPrivate *priv;
};

struct _NexarisHSVClass
{
  GtkWidgetClass parent_class;

  /* Notification signals */
  void (* changed) (NexarisHSV         *hsv);

  /* Keybindings */
  void (* move)    (NexarisHSV         *hsv,
                    GtkDirectionType type);

  /* Padding for future expansion */
  void (*_gtk_reserved1) (void);
  void (*_gtk_reserved2) (void);
  void (*_gtk_reserved3) (void);
  void (*_gtk_reserved4) (void);
};

GType      nexaris_hsv_get_type     (void) G_GNUC_CONST;
GtkWidget* nexaris_hsv_new          (void);
void       nexaris_hsv_set_color    (NexarisHSV    *hsv,
				  double      h,
				  double      s,
				  double      v);
void       nexaris_hsv_get_color    (NexarisHSV    *hsv,
				  gdouble    *h,
				  gdouble    *s,
				  gdouble    *v);
void       nexaris_hsv_set_metrics  (NexarisHSV    *hsv,
				  gint        size,
				  gint        ring_width);
void       nexaris_hsv_get_metrics  (NexarisHSV    *hsv,
				  gint       *size,
				  gint       *ring_width);
gboolean   nexaris_hsv_is_adjusting (NexarisHSV    *hsv);

G_END_DECLS

#endif /* __Nexaris_HSV_H__ */

