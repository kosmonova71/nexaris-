/* eggtreednd.c
 * Copyright (C) 2001  Red Hat, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * GTK4 port: the GTK3 GtkTargetList/GtkSelectionData/GdkDragContext
 * drag-and-drop API was removed in GTK4. Drag support is therefore
 * disabled for now; the iface is kept so the model stays compiled.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib.h>
#include <glib/gi18n.h>

#include "egg-tree-multi-dnd.h"

GType
egg_tree_multi_drag_source_get_type( void )
{
	static GType type = 0;

	if( G_UNLIKELY( type == 0 )){
		static GTypeInfo info = {
			0, NULL, NULL,
			NULL, NULL, NULL,
			0, 0,
			NULL
		};

		type = g_type_register_static( G_TYPE_INTERFACE, "EggTreeMultiDragSource", &info, 0 );
	}

	return( type );
}

void
egg_tree_multi_drag_add_drag_support( EggTreeMultiDragSource *drag_source, GtkTreeView *tree_view )
{
	static const gchar *thisfn = "egg_tree_multi_drag_add_drag_support";

	g_debug( "%s: drag_source=%p, tree_view=%p (GTK4 DnD support not implemented yet)",
			thisfn, ( void * ) drag_source, ( void * ) tree_view );
}

gboolean
egg_tree_multi_drag_source_row_draggable( EggTreeMultiDragSource *drag_source, GList *path_list )
{
	EggTreeMultiDragSourceIface *iface;

	g_return_val_if_fail( EGG_IS_TREE_MULTI_DRAG_SOURCE( drag_source ), FALSE );
	g_return_val_if_fail( path_list != NULL, FALSE );

	iface = EGG_TREE_MULTI_DRAG_SOURCE_GET_IFACE( drag_source );
	if( iface->row_draggable ){
		return( iface->row_draggable( drag_source, path_list ));
	}

	return( TRUE );
}

gboolean
egg_tree_multi_drag_source_drag_data_delete( EggTreeMultiDragSource *drag_source, GList *path_list )
{
	EggTreeMultiDragSourceIface *iface;

	g_return_val_if_fail( EGG_IS_TREE_MULTI_DRAG_SOURCE( drag_source ), FALSE );
	g_return_val_if_fail( path_list != NULL, FALSE );

	iface = EGG_TREE_MULTI_DRAG_SOURCE_GET_IFACE( drag_source );
	if( iface->drag_data_delete ){
		return( iface->drag_data_delete( drag_source, path_list ));
	}

	return( FALSE );
}