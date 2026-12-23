/*
 * Copyright (C) 2017 Colomban Wendling <cwendling@hypra.fr>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * A GtkButton that doesn't draw anything specific but the focus, and pass
 * all drawing and sizing requests to its child.
 */

#define SN_FLAT_BUTTON_C

#include <gtk/gtk.h>

#include "sn-flat-button.h"

G_DEFINE_TYPE (SnFlatButton,
               sn_flat_button,
               GTK_TYPE_BUTTON)

static void
sn_flat_button_init (SnFlatButton *self)
{
  gtk_widget_add_css_class (GTK_WIDGET (self), "flat");
}

static void
sn_flat_button_class_init (SnFlatButtonClass *klass)
{
}
