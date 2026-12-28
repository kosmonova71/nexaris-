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
 * implemented yet. GTK3 GtkTargetList/GtkSelectionData/GdkDragContext
 * and EggTreeMultiDragSource were removed. These stubs provide
 * safe no-op implementations pending a full GTK4 DnD port using
 * GtkDragSource/GtkDropTarget and GdkContentProvider.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib.h>
#include <glib/gi18n.h>

#include "cact-tree-model.h"
#include "cact-tree-model-priv.h"

/* GTK4 DnD stubs: EggTreeMultiDragSource does not exist in GTK4.
 * These functions are kept as stubs for source compatibility.
 * They will be replaced by GtkDragSource / GtkDropTarget handlers.
 */

gboolean
cact_tree_model_dnd_imulti_drag_source_row_draggable( gpointer drag_source, gpointer rows )
{
	(void) drag_source;
	(void) rows;
	return( FALSE );
}

gboolean
cact_tree_model_dnd_imulti_drag_source_drag_data_delete( gpointer drag_source, gpointer rows )
{
	(void) drag_source;
	(void) rows;
	return( FALSE );
}

GdkDragAction
cact_tree_model_dnd_imulti_drag_source_get_drag_actions( gpointer drag_source )
{
	(void) drag_source;
	return( GDK_ACTION_COPY | GDK_ACTION_MOVE );
}
