/*
 * Caja-Actions
 * A Caja extension which offers configurable context menu actions.
 *
 * Copyright (C) 2005 The GNOME Foundation
 * Copyright (C) 2006-2008 Frederic Ruaudel and others (see AUTHORS)
 * Copyright (C) 2009-2012 Pierre Wieser and others (see AUTHORS)
 *
 * Caja-Actions is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General  Public  License  as
 * published by the Free Software Foundation; either  version  2  of
 * the License, or (at your option) any later version.
 *
 * Caja-Actions is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even  the  implied  warranty  of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See  the  GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public  License
 * along with Caja-Actions; see the file  COPYING.  If  not,  see
 * <http://www.gnu.org/licenses/>.
 *
 * Authors:
 *   Frederic Ruaudel <grumz@grumz.net>
 *   Rodrigo Moya <rodrigo@Nexarisdb.org>
 *   Pierre Wieser <pwieser@trychlos.org>
 *   ... and many others (see AUTHORS)
 */

/**
 * SECTION: cact_tree_model
 * @short_description: #CactTreeModel class definition.
 * @include: cact/cact-tree-model.h
 *
 * GTK4 port: GtkTreeView / GtkTreeStore / GtkTreeModelFilter are removed in
 * GTK4. The tree is flattened into a GListStore wrapped in a
 * GtkFilterListModel (profile visibility) and a GtkSortListModel (ordering).
 * Selection is handled by a GtkMultiSelection exposed through
 * cact_tree_model_get_selection_model().
 *
 * Path-based GTK3 APIs (GtkTreePath/GtkTreeIter) are replaced by positions
 * (guint) throughout, matching the GtkListView model.
 */
#ifndef __CACT_TREE_MODEL_H__
#define __CACT_TREE_MODEL_H__

#include <api/na-object.h>

#include <gio/gio.h>
#include <gtk/gtk.h>

#include "cact-tree-view.h"

G_BEGIN_DECLS

#define CACT_TYPE_TREE_MODEL                ( cact_tree_model_get_type())
#define CACT_TREE_MODEL( object )           ( G_TYPE_CHECK_INSTANCE_CAST(( object ), CACT_TYPE_TREE_MODEL, CactTreeModel ))
#define CACT_TREE_MODEL_CLASS( klass )      ( G_TYPE_CHECK_CLASS_CAST(( klass ), CACT_TYPE_TREE_MODEL, CactTreeModelClass ))
#define CACT_IS_TREE_MODEL( object )        ( G_TYPE_CHECK_INSTANCE_TYPE(( object ), CACT_TYPE_TREE_MODEL ))
#define CACT_IS_TREE_MODEL_CLASS( klass )   ( G_TYPE_CHECK_CLASS_TYPE(( klass ), CACT_TYPE_TREE_MODEL ))
#define CACT_TREE_MODEL_GET_CLASS( object ) ( G_TYPE_INSTANCE_GET_CLASS(( object ), CACT_TYPE_TREE_MODEL, CactTreeModelClass ))

typedef struct _CactTreeModelPrivate        CactTreeModelPrivate;

typedef struct {
	/*< private >*/
	GObject              parent;
	CactTreeModelPrivate *private;
}
	CactTreeModel;

typedef struct _CactTreeModelClassPrivate   CactTreeModelClassPrivate;

typedef struct {
	/*< private >*/
	GObjectClass              parent;
	CactTreeModelClassPrivate *private;
}
	CactTreeModelClass;

GType          cact_tree_model_get_type( void );

CactTreeModel *cact_tree_model_new( BaseWindow *window, CactTreeMode mode );

/* The model chain exposed to the view:
 *   GListStore (data) -> GtkFilterListModel (visibility) -> GtkSortListModel (order)
 *   -> GtkMultiSelection (selection) -> GtkListView (view)
 */
GtkSelectionModel *cact_tree_model_get_selection_model( CactTreeModel *model );
GListModel       *cact_tree_model_get_model           ( CactTreeModel *model );

void              cact_tree_model_fill        ( CactTreeModel *model, GList *items );
void              cact_tree_model_delete      ( CactTreeModel *model, NAObject *object );
guint            cact_tree_model_insert_before( CactTreeModel *model, const NAObject *object, guint position );
guint            cact_tree_model_insert_into ( CactTreeModel *model, const NAObject *object, guint position );

NAObjectItem     *cact_tree_model_get_item_by_id( const CactTreeModel *model, const gchar *id );
GList            *cact_tree_model_get_items     ( const CactTreeModel *model, guint mode );
NAObject         *cact_tree_model_object_at_position( const CactTreeModel *model, guint position );
guint             cact_tree_model_object_to_position( const CactTreeModel *model, const NAObject *object );

G_END_DECLS

#endif /* __CACT_TREE_MODEL_H__ */
