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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n.h>
#include <string.h>

#include <api/na-object-api.h>

#include <core/na-iprefs.h>

#include "cact-application.h"
#include "cact-clipboard.h"
#include "base-gtk-utils.h"
#include "cact-main-tab.h"
#include "cact-tree-model.h"
#include "cact-tree-model-priv.h"

/* private class data
 */
struct _CactTreeModelClassPrivate {
	void *empty;						/* so that gcc -pedantic is happy */
};

/* instance properties
 */
#define TREE_PROP_MODE				"tree-prop-mode"

enum {
	TREE_PROP_0,

	TREE_PROP_WINDOW_ID,
	TREE_PROP_MODE_ID,

	TREE_PROP_N_PROPERTIES
};

/* iterating over the flat model
 */
typedef gboolean ( *FnIterOnModel )( const CactTreeModel *, GListModel *, guint position, NAObject *, gpointer );

/* getting the list of items
 */
typedef struct {
	guint  mode;
	GList *items;
}
	ntmGetItems;

/* searching for an object by id
 */
typedef struct {
	gchar     *id;
	NAObject  *object;
}
	ntmFindId;

/* searching for an object by its address
 */
typedef struct {
	const NAObject *object;
	guint          *position;
}
	ntmFindObject;

/* collecting positions of an object and its descendants
 */
typedef struct {
	GListStore *store;
	NAObject   *object;
	GList      *positions;
}
	ntmCollectPositions;

#define TREE_MODEL_ORDER_MODE			"cact-tree-model-order-mode"

static GObjectClass *st_parent_class = NULL;

static GType    register_type( void );
static void     class_init( CactTreeModelClass *klass );
static void     instance_init( GTypeInstance *instance, gpointer klass );
static void     instance_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec );
static void     instance_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec );
static void     instance_constructed( GObject *model );
static void     instance_dispose( GObject *model );
static void     instance_finalize( GObject *model );

static void     on_settings_order_mode_changed( const gchar *group, const gchar *key, gconstpointer new_value, gboolean mandatory, CactTreeModel *model );
static void     on_tab_updatable_item_updated( BaseWindow *window, NAIContext *context, guint data, CactTreeModel *model );

static void     fill_model_store( GListStore *store, NAObject *object );
static gboolean filter_visible( gpointer item, gpointer user_data );
static gint     sort_compare( gpointer a, gpointer b, gpointer user_data );
static gboolean find_item_iter( const CactTreeModel *model, GListModel *store, guint position, NAObject *object, ntmFindId *nfo );
static gboolean find_object_iter( const CactTreeModel *model, GListModel *store, guint position, NAObject *object, ntmFindObject *nfo );
static gboolean get_items_iter( const CactTreeModel *model, GListModel *store, guint position, NAObject *object, ntmGetItems *ngi );
static void     iter_on_model( const CactTreeModel *model, GListModel *store, FnIterOnModel fn, gpointer user_data );
static void     collect_positions( GListStore *store, NAObject *object, GList **positions );
static gint     position_compare_desc( gconstpointer a, gconstpointer b );
static void     remove_if_exists( CactTreeModel *model, GListModel *store, const NAObject *object );

GType
cact_tree_model_get_type( void )
{
	static GType model_type = 0;

	if( !model_type ){
		model_type = register_type();
	}

	return( model_type );
}

static GType
register_type (void)
{
	static const gchar *thisfn = "cact_tree_model_register_type";
	GType type;

	static const GTypeInfo info = {
		sizeof( CactTreeModelClass ),
		NULL,							/* base_init */
		NULL,							/* base_finalize */
		( GClassInitFunc ) class_init,
		NULL,							/* class_finalize */
		NULL,							/* class_data */
		sizeof( CactTreeModel ),
		0,
		( GInstanceInitFunc ) instance_init
	};

	g_debug( "%s", thisfn );

	type = g_type_register_static( G_TYPE_OBJECT, "CactTreeModel", &info, 0 );

	return( type );
}

static void
class_init( CactTreeModelClass *klass )
{
	static const gchar *thisfn = "cact_tree_model_class_init";
	GObjectClass *object_class;

	g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

	st_parent_class = g_type_class_peek_parent( klass );

	object_class = G_OBJECT_CLASS( klass );
	object_class->get_property = instance_get_property;
	object_class->set_property = instance_set_property;
	object_class->constructed = instance_constructed;
	object_class->dispose = instance_dispose;
	object_class->finalize = instance_finalize;

	g_object_class_install_property( object_class, TREE_PROP_WINDOW_ID,
			g_param_spec_pointer(
					TREE_PROP_WINDOW,
					_( "Parent BaseWindow" ),
					_( "A pointer (not a reference) to the BaseWindow parent of the embedding treeview" ),
					G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	g_object_class_install_property( object_class, TREE_PROP_MODE_ID,
			g_param_spec_uint(
					TREE_PROP_MODE,
					_( "Edition mode" ),
					_( "Edition vs. Selection mode" ),
					0, TREE_MODE_N_MODES, 0,
					G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	klass->private = g_new0( CactTreeModelClassPrivate, 1 );
}

static void
instance_init( GTypeInstance *instance, gpointer klass )
{
	static const gchar *thisfn = "cact_tree_model_instance_init";
	CactTreeModel *self;

	g_return_if_fail( CACT_IS_TREE_MODEL( instance ));

	g_debug( "%s: instance=%p (%s), klass=%p",
			thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ), ( void * ) klass );

	self = CACT_TREE_MODEL( instance );

	self->private = g_new0( CactTreeModelPrivate, 1 );

	self->private->dispose_has_run = FALSE;
}

static void
instance_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec )
{
	CactTreeModel *self;

	g_return_if_fail( CACT_IS_TREE_MODEL( object ));
	self = CACT_TREE_MODEL( object );

	if( !self->private->dispose_has_run ){

		switch( property_id ){
			case TREE_PROP_WINDOW_ID:
				g_value_set_pointer( value, self->private->window );
				break;

			case TREE_PROP_MODE_ID:
				g_value_set_uint( value, self->private->mode );
				break;

			default:
				G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
				break;
		}
	}
}

static void
instance_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec )
{
	CactTreeModel *self;

	g_return_if_fail( CACT_IS_TREE_MODEL( object ));
	self = CACT_TREE_MODEL( object );

	if( !self->private->dispose_has_run ){

		switch( property_id ){
			case TREE_PROP_WINDOW_ID:
				self->private->window = g_value_get_pointer( value );
				break;

			case TREE_PROP_MODE_ID:
				self->private->mode = g_value_get_uint( value );
				break;

			default:
				G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
				break;
		}
	}
}

static void
instance_constructed( GObject *model )
{
	static const gchar *thisfn = "cact_tree_model_instance_constructed";
	CactTreeModelPrivate *priv;
	GListStore *store;
	GtkFilterListModel *filter_model;
	GtkSortListModel *sort_model;
	GtkSelectionModel *selection;
	gint order_mode;

	g_return_if_fail( CACT_IS_TREE_MODEL( model ));

	priv = CACT_TREE_MODEL( model )->private;

	if( !priv->dispose_has_run ){

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->constructed ){
			G_OBJECT_CLASS( st_parent_class )->constructed( model );
		}

		g_debug( "%s: model=%p (%s)", thisfn, ( void * ) model, G_OBJECT_TYPE_NAME( model ));

		priv->clipboard = cact_clipboard_new( priv->window );

		/* the data store: a flat GListStore of NAObjects
		 */
		store = g_list_store_new( NA_TYPE_OBJECT );
		priv->store = store;

		/* the visibility filter: profiles are shown only in edition mode
		 * and only when the parent action has more than one profile
		 */
		filter_model = gtk_filter_list_model_new( G_LIST_MODEL( store ),
				GTK_FILTER( gtk_custom_filter_new( ( GtkCustomFilterFunc ) filter_visible, model, NULL ) ));
		priv->filter_model = filter_model;

		/* the ordering model
		 */
		order_mode = na_iprefs_get_order_mode( NULL );
		sort_model = gtk_sort_list_model_new( G_LIST_MODEL( filter_model ),
				GTK_SORTER( gtk_custom_sorter_new( ( GCompareDataFunc ) sort_compare, GINT_TO_POINTER( order_mode ), NULL )));
		priv->sort_model = sort_model;

		/* the selection model: multiple selection
		 */
		selection = GTK_SELECTION_MODEL( gtk_multi_selection_new( G_LIST_MODEL( sort_model ) ));
		priv->selection = selection;

		if( priv->mode == TREE_MODE_EDITION ){

			na_settings_register_key_callback(
					NA_IPREFS_ITEMS_LIST_ORDER_MODE,
					G_CALLBACK( on_settings_order_mode_changed ),
					model );

			base_window_signal_connect_with_data(
					priv->window,
					G_OBJECT( priv->window ),
					TAB_UPDATABLE_SIGNAL_ITEM_UPDATED,
					G_CALLBACK( on_tab_updatable_item_updated ),
					model );
		}
	}
}

static void
instance_dispose( GObject *object )
{
	static const gchar *thisfn = "cact_tree_model_instance_dispose";
	CactTreeModel *self;
	CactTreeModelPrivate *priv;

	g_return_if_fail( CACT_IS_TREE_MODEL( object ));

	self = CACT_TREE_MODEL( object );
	priv = self->private;

	if( !priv->dispose_has_run ){
		g_debug( "%s: object=%p (%s)", thisfn, ( void * ) object, G_OBJECT_TYPE_NAME( object ));

		self->private->dispose_has_run = TRUE;

		/* clear the store first so its items are released
		 */
		if( priv->store ){
			g_list_store_remove_all( priv->store );
		}

		g_object_unref( self->private->clipboard );

		/* release the model chain: selection -> sort -> filter -> store
		 */
		if( priv->selection ){
			g_object_unref( priv->selection );
			priv->selection = NULL;
		}
		if( priv->sort_model ){
			g_object_unref( priv->sort_model );
			priv->sort_model = NULL;
		}
		if( priv->filter_model ){
			g_object_unref( priv->filter_model );
			priv->filter_model = NULL;
		}
		if( priv->store ){
			g_object_unref( priv->store );
			priv->store = NULL;
		}

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->dispose ){
			G_OBJECT_CLASS( st_parent_class )->dispose( object );
		}
	}
}

static void
instance_finalize( GObject *object )
{
	static const gchar *thisfn = "cact_tree_model_instance_finalize";
	CactTreeModel *self;

	g_return_if_fail( CACT_IS_TREE_MODEL( object ));

	g_debug( "%s: object=%p (%s)", thisfn, ( void * ) object, G_OBJECT_TYPE_NAME( object ));

	self = CACT_TREE_MODEL( object );

	g_free( self->private );

	/* chain call to parent class */
	if( G_OBJECT_CLASS( st_parent_class )->finalize ){
		G_OBJECT_CLASS( st_parent_class )->finalize( object );
	}
}

/**
 * cact_tree_model_new:
 * @window: a #BaseWindow window which embeds our CactTreeView
 * @mode: management mode.
 *
 * Returns: a newly created CactTreeModel object.
 *
 * The model chain is:
 *   GListStore (data) -> GtkFilterListModel (visibility) -> GtkSortListModel (order)
 *   -> GtkMultiSelection (selection)
 *
 * Called from CactTreeView::initialize_gtk() method
 */
CactTreeModel *
cact_tree_model_new( BaseWindow *window, CactTreeMode mode )
{
	static const gchar *thisfn = "cact_tree_model_new";
	CactTreeModel *model;

	g_return_val_if_fail( BASE_IS_WINDOW( window ), NULL );

	g_debug( "%s: window=%p, mode=%u", thisfn, ( void * ) window, mode );

	model = g_object_new( CACT_TYPE_TREE_MODEL,
			TREE_PROP_WINDOW,   window,
			TREE_PROP_MODE,     mode,
			NULL );

	return( model );
}

GtkSelectionModel *
cact_tree_model_get_selection_model( CactTreeModel *model )
{
	g_return_val_if_fail( CACT_IS_TREE_MODEL( model ), NULL );

	return( model->private->selection );
}

GListModel *
cact_tree_model_get_model( CactTreeModel *model )
{
	g_return_val_if_fail( CACT_IS_TREE_MODEL( model ), NULL );

	return( G_LIST_MODEL( model->private->sort_model ));
}

/*
 * NASettings callback for a change on NA_IPREFS_ITEMS_LIST_ORDER_MODE key
 */
static void
on_settings_order_mode_changed( const gchar *group, const gchar *key, gconstpointer new_value, gboolean mandatory, CactTreeModel *model )
{
	static const gchar *thisfn = "cact_tree_model_on_settings_order_mode_changed";
	const gchar *order_mode_str;
	guint order_mode;
	GtkCustomSorter *sorter;

	g_return_if_fail( CACT_IS_TREE_MODEL( model ));

	if( !model->private->dispose_has_run ){

		order_mode_str = ( const gchar * ) new_value;
		order_mode = na_iprefs_get_order_mode_by_label( order_mode_str );

		g_debug( "%s: group=%s, key=%s, order_mode=%u (%s), mandatory=%s, model=%p (%s)",
				thisfn, group, key, order_mode, order_mode_str,
				mandatory ? "True":"False", ( void * ) model, G_OBJECT_TYPE_NAME( model ));

		sorter = GTK_CUSTOM_SORTER( gtk_custom_sorter_new( ( GCompareDataFunc ) sort_compare, GINT_TO_POINTER( order_mode ), NULL ));
		gtk_sort_list_model_set_sorter( GTK_SORT_LIST_MODEL( model->private->sort_model ), GTK_SORTER( sorter ));
		g_object_unref( sorter );
	}
}

/*
 * the tree has been reloaded / an item label or icon changed
 * - refresh the display of the corresponding row
 */
static void
on_tab_updatable_item_updated( BaseWindow *window, NAIContext *context, guint data, CactTreeModel *model )
{
	static const gchar *thisfn = "cact_tree_model_on_tab_updatable_item_updated";
	guint position;
	NAObject *object;

	if( !model->private->dispose_has_run && model->private->store ){

		g_debug( "%s: window=%p, context=%p (%s), data=%u, model=%p",
				thisfn,
				( void * ) window,
				( void * ) context, G_OBJECT_TYPE_NAME( context ),
				data,
				( void * ) model );

		if( data & ( MAIN_DATA_LABEL | MAIN_DATA_ICON )){

			position = cact_tree_model_object_to_position( model, ( NAObject * ) context );
			if( position != GTK_INVALID_LIST_POSITION ){

				object = NA_OBJECT( g_list_model_get_item( G_LIST_MODEL( model->private->sort_model ), position ));
				if( object ){
					/* remove + re-insert at the same position so the list view
					 * re-binds the row and picks up the new label / icon
					 */
					g_list_store_remove( model->private->store, position );
					g_list_store_insert( model->private->store, position, object );
					g_object_unref( object );
				}
			}
		}
	}
}

/**
 * cact_tree_model_fill:
 * @model: this #CactTreeModel instance.
 * @items: this list of items, usually from #NAPivot, which will be used
 *  to fill up the model.
 *
 * Fill up the model with specified items.
 *
 * We enter with the GList owned by NAPivot which contains the ordered
 * list of level-zero items. We store a duplicate of this list (and its
 * descendants) in the flat model, so that we are able to freely edit it.
 */
void
cact_tree_model_fill( CactTreeModel *model, GList *items )
{
	static const gchar *thisfn = "cact_tree_model_fill";
	GList *it;
	NAObject *duplicate;

	g_return_if_fail( CACT_IS_TREE_MODEL( model ));

	g_debug( "%s: model=%p, items=%p (count=%d)",
			thisfn, ( void * ) model, ( void * ) items, g_list_length( items ));

	if( !model->private->dispose_has_run ){

		g_list_store_remove_all( model->private->store );

		for( it = items ; it ; it = it->next ){
			duplicate = ( NAObject * ) na_object_duplicate( it->data, DUPLICATE_REC );
			na_object_check_status( duplicate );
			fill_model_store( model->private->store, duplicate );
			na_object_unref( duplicate );
		}
	}
}

/**
 * cact_tree_model_delete:
 * @model: this #CactTreeModel instance.
 * @object: the #NAObject to be deleted.
 *
 * Recursively deletes the specified object and its descendants from the model.
 */
void
cact_tree_model_delete( CactTreeModel *model, NAObject *object )
{
	static const gchar *thisfn = "cact_tree_model_delete";
	GList *positions, *it;

	g_return_if_fail( CACT_IS_TREE_MODEL( model ));

	g_debug( "%s: model=%p, object=%p (%s)",
			thisfn, ( void * ) model, ( void * ) object, object ? G_OBJECT_TYPE_NAME( object ) : "null" );

	if( !model->private->dispose_has_run && model->private->store ){

		positions = NULL;
		collect_positions( model->private->store, object, &positions );

		/* remove from the highest position down so lower positions stay valid
		 */
		positions = g_list_sort( positions, ( GCompareFunc ) position_compare_desc );

		for( it = positions ; it ; it = it->next ){
			guint position = GPOINTER_TO_UINT( it->data );
			NAObject *obj;

			obj = NA_OBJECT( g_list_model_get_item( G_LIST_MODEL( model->private->store ), position ));
			if( obj ){
				g_list_store_remove( model->private->store, position );
				g_object_unref( obj );
			}
		}

		g_list_free_full( positions, g_free );
	}
}

/**
 * cact_tree_model_insert_before:
 * @model: this #CactTreeModel instance.
 * @object: a #NAObject-derived object to be inserted.
 * @position: the position at which to insert.
 *
 * Insert a new row at the given position in the flat model.
 *
 * The object is also linked into the NAObject hierarchy before its
 * (apparent) sibling, so that the parent/child bookkeeping stays
 * consistent.
 */
guint
cact_tree_model_insert_before( CactTreeModel *model, const NAObject *object, guint position )
{
	static const gchar *thisfn = "cact_tree_model_insert_before";
	CactTreeModelPrivate *priv;
	NAObject *sibling, *parent;

	if( !CACT_IS_TREE_MODEL( model ) || !NA_IS_OBJECT( object ) ){
		g_critical( "%s: invalid model or object", thisfn );
		return( 0 );
	}

	priv = model->private;
	if( priv->dispose_has_run ){
		return( 0 );
	}

	g_debug( "%s: model=%p, object=%p (%s, ref_count=%d), position=%u",
			thisfn,
			( void * ) model,
			( void * ) object, G_OBJECT_TYPE_NAME( object ), G_OBJECT( object )->ref_count,
			position );

	remove_if_exists( model, G_LIST_MODEL( priv->store ), object );

	if( position > 0 && priv->store ){
		sibling = NA_OBJECT( g_list_model_get_item( G_LIST_MODEL( priv->store ), position ));
		if( sibling ){
			parent = NA_OBJECT( na_object_get_parent( sibling ));
			if( parent ){
				na_object_insert_item( parent, NA_OBJECT( object ), NA_OBJECT( sibling ));
				na_object_set_parent( NA_OBJECT( object ), NA_OBJECT( parent ));
			}
			g_object_unref( sibling );
		}
	}

	g_list_store_insert( priv->store, position, ( gpointer ) object );

	return( position );
}

/**
 * cact_tree_model_insert_into:
 * @model: this #CactTreeModel instance.
 * @object: the #NAObject to be inserted.
 * @position: the wished position (the parent object is at this position).
 *
 * Insert the @object as a child of the object at @position, just after it
 * in the flat model.
 */
guint
cact_tree_model_insert_into( CactTreeModel *model, const NAObject *object, guint position )
{
	static const gchar *thisfn = "cact_tree_model_insert_into";
	CactTreeModelPrivate *priv;
	NAObject *parent;

	if( !CACT_IS_TREE_MODEL( model ) || !NA_IS_OBJECT( object ) ){
		g_critical( "%s: invalid model or object", thisfn );
		return( 0 );
	}

	priv = model->private;
	if( priv->dispose_has_run ){
		return( 0 );
	}

	g_debug( "%s: model=%p, object=%p (%s, ref_count=%d), position=%u",
			thisfn,
			( void * ) model,
			( void * ) object, G_OBJECT_TYPE_NAME( object ), G_OBJECT( object )->ref_count,
			position );

	remove_if_exists( model, G_LIST_MODEL( priv->store ), object );

	if( priv->store ){
		parent = NA_OBJECT( g_list_model_get_item( G_LIST_MODEL( priv->store ), position ));
		if( parent ){
			na_object_insert_item( parent, NA_OBJECT( object ), NULL );
			na_object_set_parent( NA_OBJECT( object ), parent );
			g_object_unref( parent );
		}
	}

	g_list_store_insert( priv->store, position + 1, ( gpointer ) object );

	return( position + 1 );
}

/**
 * cact_tree_model_get_item_by_id:
 * @model: this #CactTreeModel object.
 * @id: the searched #NAObjectItem.
 *
 * Returns: a pointer on the searched #NAObjectItem if it exists, or %NULL.
 *
 * The returned pointer is owned by the underlying model, and should
 * not be released by the caller.
 */
NAObjectItem *
cact_tree_model_get_item_by_id( const CactTreeModel *model, const gchar *id )
{
	static const gchar *thisfn = "cact_tree_model_get_item_by_id";
	ntmFindId nfi;

	g_return_val_if_fail( CACT_IS_TREE_MODEL( model ), NULL );

	nfi.object = NULL;

	if( !model->private->dispose_has_run ){
		g_debug( "%s: model=%p, id=%s", thisfn, ( void * ) model, id );

		nfi.id = ( gchar * ) id;
		iter_on_model( model, G_LIST_MODEL( model->private->store ), ( FnIterOnModel ) find_item_iter, &nfi );
	}

	return(( NAObjectItem * ) nfi.object );
}

/**
 * cact_tree_model_get_items:
 * @model: this #CactTreeModel object.
 * @mode: the content indicator for the returned list
 *
 * Returns: the content of the current store as a newly allocated list
 * which should be na_object_free_items() by the caller.
 */
GList *
cact_tree_model_get_items( const CactTreeModel *model, guint mode )
{
	static const gchar *thisfn = "cact_tree_model_get_items";
	GList *items;
	ntmGetItems ngi;

	g_return_val_if_fail( CACT_IS_TREE_MODEL( model ), NULL );

	items = NULL;

	if( !model->private->dispose_has_run ){
		g_debug( "%s: model=%p, mode=0x%xh", thisfn, ( void * ) model, mode );

		ngi.mode = mode;
		ngi.items = NULL;
		iter_on_model( model, G_LIST_MODEL( model->private->store ), ( FnIterOnModel ) get_items_iter, &ngi );
		items = g_list_reverse( ngi.items );
	}

	return( items );
}

/**
 * cact_tree_model_object_at_position:
 * @model: this #CactTreeModel instance.
 * @position: the position to be searched.
 *
 * Returns: the #NAObject at the given @position if any, or NULL.
 *
 * The returned reference is owned by the caller and should be
 * g_object_unref()'d when no longer needed.
 */
NAObject *
cact_tree_model_object_at_position( const CactTreeModel *model, guint position )
{
	NAObject *object;
	GListModel *store;

	g_return_val_if_fail( CACT_IS_TREE_MODEL( model ), NULL );

	object = NULL;

	if( !model->private->dispose_has_run ){

		store = G_LIST_MODEL( model->private->sort_model );
		if( position < g_list_model_get_n_items( store )){
			object = NA_OBJECT( g_list_model_get_item( store, position ));
		}
	}

	return( object );
}

/**
 * cact_tree_model_object_to_position:
 * @model: this #CactTreeModel.
 * @object: the searched NAObject.
 *
 * Returns: the current position of @object in the model, or
 * %GTK_INVALID_LIST_POSITION.
 */
guint
cact_tree_model_object_to_position( const CactTreeModel *model, const NAObject *object )
{
	static const gchar *thisfn = "cact_tree_model_object_to_position";
	ntmFindObject nfo;
	guint position;

	g_return_val_if_fail( CACT_IS_TREE_MODEL( model ), GTK_INVALID_LIST_POSITION );

	position = GTK_INVALID_LIST_POSITION;

	if( !model->private->dispose_has_run ){
		g_debug( "%s: model=%p, object=%p (%s)",
				thisfn, ( void * ) model, ( void * ) object, G_OBJECT_TYPE_NAME( object ));

		nfo.object = object;
		nfo.position = &position;

		iter_on_model( model, G_LIST_MODEL( model->private->store ), ( FnIterOnModel ) find_object_iter, &nfo );
	}

	return( position );
}

static void
fill_model_store( GListStore *store, NAObject *object )
{
	static const gchar *thisfn = "cact_tree_model_fill_model_store";
	GList *subitems, *it;

	g_debug( "%s entering: object=%p (%s, ref_count=%d)", thisfn,
			( void * ) object, G_OBJECT_TYPE_NAME( object ), G_OBJECT( object )->ref_count );

	/* an action or a menu
	 */
	if( NA_IS_OBJECT_ITEM( object )){
		g_list_store_append( store, object );
		subitems = na_object_get_items( object );
		for( it = subitems ; it ; it = it->next ){
			fill_model_store( store, it->data );
		}

	} else {
		g_return_if_fail( NA_IS_OBJECT_PROFILE( object ));
		g_list_store_append( store, object );
	}
}

/*
 * Only display profiles when we are in edition mode.
 *
 * This function is called for each item in the store.
 */
static gboolean
filter_visible( gpointer item, gpointer user_data )
{
	CactTreeModel *model = CACT_TREE_MODEL( user_data );
	NAObject *object = NA_OBJECT( item );
	NAObjectAction *action;
	gint count;

	if( !object ){
		return( FALSE );
	}

	/* an action or a menu are always displayed, whatever the current
	 * management mode may be
	 */
	if( NA_IS_OBJECT_ITEM( object )){
		return( TRUE );
	}

	/* profiles are just never displayed in selection mode
	 * in edition mode, they are displayed only when the action has
	 * more than one profile
	 */
	g_return_val_if_fail( NA_IS_OBJECT_PROFILE( object ), FALSE );

	if( CACT_TREE_MODEL( model )->private->mode == TREE_MODE_SELECTION ){
		return( FALSE );
	}

	action = NA_OBJECT_ACTION( na_object_get_parent( object ));
	count = na_object_get_items_count( action );
	return( count > 1 );
}

/*
 * search for an object, given its id
 */
static gboolean
find_item_iter( const CactTreeModel *model, GListModel *store, guint position, NAObject *object, ntmFindId *nfi )
{
	gchar *id;
	gboolean found = FALSE;

	if( NA_IS_OBJECT_ITEM( object )){
		id = na_object_get_id( object );
		found = ( g_ascii_strcasecmp( id, nfi->id ) == 0 );
		g_free( id );

		if( found ){
			nfi->object = object;
		}
	}

	/* stop iteration if found */
	return( found );
}

static gboolean
find_object_iter( const CactTreeModel *model, GListModel *store, guint position, NAObject *object, ntmFindObject *nfo )
{
	if( object == nfo->object ){
		*nfo->position = position;
	}

	/* stop iteration when found */
	return( nfo->position != NULL && *nfo->position != GTK_INVALID_LIST_POSITION );
}

/*
 * Builds the tree by iterating on the model
 * we may want selected, modified or both, or a combination of these modes
 */
static gboolean
get_items_iter( const CactTreeModel *model, GListModel *store, guint position, NAObject *object, ntmGetItems *ngi )
{
	if( ngi->mode & TREE_LIST_ALL ){
		if( NA_IS_OBJECT_ITEM( object ) && !na_object_get_parent( object )){
			ngi->items = g_list_prepend( ngi->items, na_object_ref( object ));
		}
	}

	/* don't stop iteration */
	return( FALSE );
}

static void
iter_on_model( const CactTreeModel *model, GListModel *store, FnIterOnModel fn, gpointer user_data )
{
	guint n_items, i;
	gboolean stop;

	stop = FALSE;
	n_items = g_list_model_get_n_items( store );

	for( i = 0 ; !stop && i < n_items ; i++ ){
		NAObject *object;

		object = NA_OBJECT( g_list_model_get_item( store, i ));
		if( object ){
			stop = ( *fn )( model, store, i, object, user_data );
			g_object_unref( object );
		}
	}
}

static void
collect_positions( GListStore *store, NAObject *object, GList **positions )
{
	guint position;

	if( g_list_store_find( store, ( gpointer ) object, &position )){
		*positions = g_list_prepend( *positions, GUINT_TO_POINTER( position ));
	}

	if( NA_IS_OBJECT_ITEM( object )){
		GList *subitems, *it;

		subitems = na_object_get_items( object );
		for( it = subitems ; it ; it = it->next ){
			collect_positions( store, it->data, positions );
		}
	}
}

static gint
position_compare_desc( gconstpointer a, gconstpointer b )
{
	guint pa = GPOINTER_TO_UINT( a );
	guint pb = GPOINTER_TO_UINT( b );

	if( pa > pb ){
		return( -1 );
	}
	if( pa < pb ){
		return( 1 );
	}
	return( 0 );
}

static gint
sort_compare( gpointer a, gpointer b, gpointer user_data )
{
	NAObject *obj_a = NA_OBJECT( a );
	NAObject *obj_b = NA_OBJECT( b );
	gint order_mode = GPOINTER_TO_INT( user_data );
	gint ret;

	if( order_mode == IPREFS_ORDER_ALPHA_DESCENDING ){
		ret = -na_object_sort_alpha_asc( obj_a, obj_b );
	} else if( order_mode == IPREFS_ORDER_ALPHA_ASCENDING ){
		ret = na_object_sort_alpha_asc( obj_a, obj_b );
	} else {
		ret = 0;
	}

	return( ret );
}

/*
 * if the object, identified by its id (historically a uuid), already exists,
 * then remove it first
 */
static void
remove_if_exists( CactTreeModel *model, GListModel *store, const NAObject *object )
{
	ntmFindId nfi;
	guint position;

	if( !NA_IS_OBJECT_ITEM( object )){
		return;
	}

	position = GTK_INVALID_LIST_POSITION;
	nfi.id = na_object_get_id( object );
	nfi.object = NULL;

	iter_on_model( model, store, ( FnIterOnModel ) find_item_iter, &nfi );

	if( nfi.object ){
		g_debug( "cact_tree_model_remove_if_exists: removing %s %p",
				G_OBJECT_TYPE_NAME( object ), ( void * ) object );
		/* nfi.object is the found object; find its position again to remove
		 */
		position = cact_tree_model_object_to_position( model, NA_OBJECT( nfi.object ));
		if( position != GTK_INVALID_LIST_POSITION ){
			NAObject *obj = NA_OBJECT( g_list_model_get_item( G_LIST_MODEL( model->private->store ), position ));
			g_list_store_remove( model->private->store, position );
			g_object_unref( obj );
		}
	}

	g_free( nfi.id );
}
