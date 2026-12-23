/*
 * panel-a11y.c: panel accessibility support module
 *
 * Copyright (C) 2002, 2003 Sun Microsystems Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include "panel-a11y.h"

gboolean
panel_a11y_get_is_a11y_enabled (GtkWidget *widget)
{
	return gtk_accessible_get_at_context (GTK_ACCESSIBLE (widget)) != NULL;
}

void
panel_a11y_set_atk_name_desc (GtkWidget  *widget,
			      const char *name,
			      const char *desc)
{
	GtkAccessible *accessible;

	g_return_if_fail (GTK_IS_WIDGET (widget));

	if (!panel_a11y_get_is_a11y_enabled (widget))
		return;

	accessible = GTK_ACCESSIBLE (widget);

	if (name)
		gtk_accessible_update_property (accessible,
						GTK_ACCESSIBLE_PROPERTY_LABEL, name, -1);

	if (desc)
		gtk_accessible_update_property (accessible,
						GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, desc, -1);
}

/**
 * panel_a11y_set_atk_relation
 * @widget : The Gtk widget which is labelled by @label
 * @label : The label for the @widget.
 *
 * Description : This function establishes atk relation
 * between a gtk widget and a label.
 */
void
panel_a11y_set_atk_relation (GtkWidget *widget,
			     GtkLabel  *label)
{
	GtkAccessible *aobject;

	g_return_if_fail (GTK_IS_WIDGET(widget));
	g_return_if_fail (GTK_IS_LABEL(label));

	if (!panel_a11y_get_is_a11y_enabled (widget))
		return;

	aobject = GTK_ACCESSIBLE (widget);

	gtk_label_set_mnemonic_widget (label, widget);

	gtk_accessible_update_relation (aobject,
					GTK_ACCESSIBLE_RELATION_LABELLED_BY,
					GTK_ACCESSIBLE (label),
					NULL);
}

/**
 * panel_a11y_query_accessible_parent_type
 * @type: widget type
 * @type_info: accessible object type info to complete
 *
 * Standard hack which figures out the #GType of the accessible
 * object for @type's parent type. Also, fills out the class_size
 * and instance_size of @type_info to match the size of the parent
 * type.
 *
 * Basically, this is the hack to use if you want to derive from
 * an accessible object implementation in gail.
 *
 * Returns: the #GType of @type's parent's accessible peer
 */
GType
panel_a11y_query_accessible_parent_type (GType      type,
					 GTypeInfo *type_info)
{
	g_return_val_if_fail (G_TYPE_IS_OBJECT (type), G_TYPE_INVALID);
	return G_TYPE_INVALID;
}
