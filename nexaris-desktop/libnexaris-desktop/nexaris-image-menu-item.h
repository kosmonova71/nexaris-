/*
 * Copyright (C) 2023 zhuyaliang.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.	 See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef __Nexaris_IMAGE_MENU_ITEM_H__
#define __Nexaris_IMAGE_MENU_ITEM_H__

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define Nexaris_TYPE_IMAGE_MENU_ITEM            (nexaris_image_menu_item_get_type ())
#define Nexaris_IMAGE_MENU_ITEM(obj)            (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_TYPE_IMAGE_MENU_ITEM, NexarisImageMenuItem))
#define Nexaris_IMAGE_MENU_ITEM_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_TYPE_IMAGE_MENU_ITEM, NexarisImageMenuItemClass))
#define Nexaris_IS_IMAGE_MENU_ITEM(obj)         (G_TYPE_CHECK_INSTANCE_TYPE ((obj), Nexaris_TYPE_IMAGE_MENU_ITEM))
#define Nexaris_IS_IMAGE_MENU_ITEM_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), Nexaris_TYPE_IMAGE_MENU_ITEM))
#define Nexaris_IMAGE_MENU_ITEM_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), Nexaris_TYPE_IMAGE_MENU_ITEM, NexarisImageMenuItemClass))

typedef struct _NexarisImageMenuItem              NexarisImageMenuItem;
typedef struct _NexarisImageMenuItemPrivate       NexarisImageMenuItemPrivate;
typedef struct _NexarisImageMenuItemClass         NexarisImageMenuItemClass;

struct _NexarisImageMenuItem
{
    /* GtkMenuItem was removed in GTK4; GtkButton provides the "activate"
     * signal and click/key handling that menu items had. */
    GtkButton button;

  /*< private >*/
    NexarisImageMenuItemPrivate *priv;
};

/**
 * NexarisImageMenuItemClass:
 * @parent_class: The parent class.
 */
struct _NexarisImageMenuItemClass
{
    GtkButtonClass parent_class;
};

GType      nexaris_image_menu_item_get_type          (void) G_GNUC_CONST;

GtkWidget* nexaris_image_menu_item_new               (void);

GtkWidget* nexaris_image_menu_item_new_with_label    (const gchar       *label);

GtkWidget* nexaris_image_menu_item_new_with_mnemonic (const gchar       *label);

void       nexaris_image_menu_item_set_image         (NexarisImageMenuItem *image_menu_item,
                                                   GtkWidget         *image);

GtkWidget* nexaris_image_menu_item_get_image         (NexarisImageMenuItem *image_menu_item);

G_END_DECLS

#endif /* __GTK_IMAGE_MENU_ITEM_H__ */
