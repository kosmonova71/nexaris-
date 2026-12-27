/*
 * Caja-Actions
 * A Caja extension which offers configurable context menu actions.
 *
 * Copyright (C) 2005 The GNOME Foundation
 * Copyright (C) 2006-2008 Frederic Ruaudel and others (see AUTHORS)
 * Copyright (C) 2009-2012 Pierre Wieser and others (see AUTHORS)
 *
 * Caja-Actions is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General  Public  License as
 * published by the Free Software Foundation; either  version 2 of
 * the License, or (at your option) any later version.
 *
 * Caja-Actions is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Caja-Actions; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 *
 * Authors:
 *   Frederic Ruaudel <grumz@grumz.net>
 *   Rodrigo Moya <rodrigo@Nexarisdb.org>
 *   Pierre Wieser <pwieser@trychlos.org>
 *   ... and many others (see AUTHORS)
 *
 * GTK4 port: drag-and-drop inside the edition treeview is not
 * implemented yet (GTK3 GtkTargetList/GtkSelectionData/GdkDragContext
 * were removed). Only the drag source iface callbacks used by the
 * model are provided; GTK4 DnD will replace them with
 * GtkDragSource/GtkDropTarget and GdkContentProvider.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib.h>
#include <glib/gi18n.h>
#include <string.h>

#include <api/na-core-utils.h>
#include <api/na-object-api.h>

#include <core/na-importer.h>

#include "cact-application.h"
#include "cact-clipboard.h"
#include "cact-main-statusbar.h"
#include "cact-main-window.h"
#include "cact-tree-model.h"
#include "cact-tree-model-priv.h"
#include "cact-tree-ieditable.h"

gboolean
cact_tree_model_dnd_imulti_drag_source_row_draggable( EggTreeMultiDragSource *drag_source, GList *rows )
{
	static const gchar *thisfn = "cact_tree_model_dnd_imulti_drag_source_row_draggable";

	g_debug( "%s: drag_source=%p, rows=%p (%d items)",
			thisfn, ( void * ) drag_source, ( void * ) rows, g_list_length( rows ));

	g_return_val_if_fail( CACT_IS_TREE_MODEL( drag_source ), FALSE );

	return( TRUE );
}

gboolean
cact_tree_model_dnd_imulti_drag_source_drag_data_delete( EggTreeMultiDragSource *drag_source, GList *rows )
{
	static const gchar *thisfn = "cact_tree_model_dnd_imulti_drag_source_drag_data_delete";

	g_debug( "%s: drag_source=%p, rows=%p", thisfn, ( void * ) drag_source, ( void * ) rows );

	g_return_val_if_fail( CACT_IS_TREE_MODEL( drag_source ), FALSE );

	return( TRUE );
}

GdkDragAction
cact_tree_model_dnd_imulti_drag_source_get_drag_actions( EggTreeMultiDragSource *drag_source )
{
	static const gchar *thisfn = "cact_tree_model_dnd_imulti_drag_source_get_drag_actions";

	g_debug( "%s: drag_source=%p", thisfn, ( void * ) drag_source );

	g_return_val_if_fail( CACT_IS_TREE_MODEL( drag_source ), GDK_ACTION_COPY | GDK_ACTION_MOVE );

	return( GDK_ACTION_COPY | GDK_ACTION_MOVE );
}