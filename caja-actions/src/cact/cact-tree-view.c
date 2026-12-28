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

#include <api/na-object-api.h>

#include <core/na-gtk-utils.h>

#include "base-keysyms.h"
#include "cact-application.h"
#include "cact-main-window.h"
#include "cact-marshal.h"
#include "cact-tree-view.h"
#include "cact-tree-model.h"
#include "cact-tree-ieditable.h"

/* private class data
 */
struct _CactTreeViewClassPrivate {
	void *empty;						/* so that gcc -pedantic is happy */
};

/* private instance data
 */
struct _CactTreeViewPrivate {
	gboolean       dispose_has_run;

	/* properties set at instanciation time
	 */
	BaseWindow    *window;
	GtkWidget   *parent;
	gchar         *widget_name;
	guint          mode;
	gboolean       notify_allowed;

	/* runtime data
	 */
	GtkListView   *list_view;
	CactTreeModel *model;
};

/* instance properties
 */
enum {
	TREE_PROP_0,

	TREE_PROP_WINDOW_ID,
	TREE_PROP_PARENT_ID,
	TREE_PROP_WIDGET_NAME_ID,
	TREE_PROP_MODE_ID,
	TREE_PROP_NOTIFY_ALLOWED_ID,

	TREE_PROP_N_PROPERTIES
};

/* signals
 */
enum {
	COUNT_CHANGED,
	FOCUS_IN,
	FOCUS_OUT,
	LEVEL_ZERO_CHANGED,
	MODIFIED_STATUS,
	SELECTION_CHANGED,
	LAST_SIGNAL
};

static gint          st_signals[ LAST_SIGNAL ] = { 0 };
static GObjectClass *st_parent_class           = NULL;

static GType      register_type( void );
static void       class_init( CactTreeViewClass *klass );
static void       tree_ieditable_iface_init( CactTreeIEditableInterface *iface, void *user_data );
static void       instance_init( GTypeInstance *instance, gpointer klass );
static void       instance_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec );
static void       instance_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec );
static void       instance_constructed( GObject *object );
static void       instance_dispose( GObject *application );
static void       instance_finalize( GObject *application );

static void       initialize_gtk( CactTreeView *view );
static void       on_base_initialize_view( BaseWindow *window, gpointer user_data );
static void       on_base_all_widgets_showed( BaseWindow *window, gpointer user_data );
static gboolean   on_button_press_event( GtkWidget *widget, GdkEvent *event, BaseWindow *window );
static gboolean   on_focus_in( GtkWidget *widget, GdkEvent *event, BaseWindow *window );
static gboolean   on_focus_out( GtkWidget *widget, GdkEvent *event, BaseWindow *window );
static gboolean   on_key_pressed_event( GtkWidget *widget, GdkEvent *event, BaseWindow *window );
static gboolean   on_popup_menu( GtkWidget *widget, BaseWindow *window );
static void       on_tree_view_realized( GtkWidget *listview, BaseWindow *window );
static void       on_selection_changed( GtkSelectionModel *selection, BaseWindow *window );
static void       clear_selection( CactTreeView *view );
static void       setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, CactTreeView *view );
static void       bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, CactTreeView *view );
static GList     *get_selected_items( CactTreeView *view );
static GtkWidget *get_list_view( CactTreeView *items_view );
static void       navigate_to_next( CactTreeView *view );
static void       navigate_to_prev( CactTreeView *view );
static void       do_open_popup( BaseWindow *window, GdkEvent *event );
static void       select_row_at_position_by_guint( CactTreeView *view, guint position );

GType
cact_tree_view_get_type( void )
{
	static GType type = 0;

	static const GInterfaceInfo tree_ieditable_iface_info = {
		( GInterfaceInitFunc ) tree_ieditable_iface_init,
		NULL,
		NULL
	};

	if( !type ){
		type = register_type();
		g_type_add_interface_static( type, CACT_TREE_IEDITABLE_TYPE, &tree_ieditable_iface_info );
	}

	return( type );
}

static GType
register_type( void )
{
	static const gchar *thisfn = "cact_tree_view_register_type";
	GType type;

	static GTypeInfo info = {
		sizeof( CactTreeViewClass ),
		( GBaseInitFunc ) NULL,
		( GBaseFinalizeFunc ) NULL,
		( GClassInitFunc ) class_init,
		NULL,
		NULL,
		sizeof( CactTreeView ),
		0,
		( GInstanceInitFunc ) instance_init
	};

	g_debug( "%s", thisfn );

	type = g_type_register_static( G_TYPE_OBJECT, "CactTreeView", &info, 0 );

	return( type );
}

static void
class_init( CactTreeViewClass *klass )
{
	static const gchar *thisfn = "cact_tree_view_class_init";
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
					/* Translators: this is a class name and should not be translated */
					_( "BaseWindow" ),
					/* Translators: CactTreeView property long description */
					_( "The BaseWindow parent" ),
					G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	g_object_class_install_property( object_class, TREE_PROP_PARENT_ID,
			g_param_spec_pointer(
					TREE_PROP_PARENT,
					/* Translators: CactTreeView property short description */
					_( "Container" ),
					/* Translators: CactTreeView property long description */
					_( "A GtkWidget which contains the GtkListView widget" ),
					G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	g_object_class_install_property( object_class, TREE_PROP_WIDGET_NAME_ID,
			g_param_spec_string(
					TREE_PROP_WIDGET_NAME,
					/* Translators: CactTreeView property short description */
					_( "Widget name" ),
					/* Translators: CactTreeView property long description */
					_( "The name of GtkListView widget" ),
					"",
					G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	g_object_class_install_property( object_class, TREE_PROP_MODE_ID,
			g_param_spec_uint(
					TREE_PROP_MODE,
					/* Translators: CactTreeView property short description */
					_( "Management mode" ),
					/* Translators: CactTreeView property long description */
					_( "Management mode of the list view, selection or edition" ),
					0,
					TREE_MODE_N_MODES,
					TREE_MODE_SELECTION,
					G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	g_object_class_install_property( object_class, TREE_PROP_NOTIFY_ALLOWED_ID,
			g_param_spec_boolean(
					TREE_PROP_NOTIFY_ALLOWED,
					/* Translators: CactTreeView property short description */
					_( "Allow notify" ),
					/* Translators: CactTreeView property loong description */
					_( "Whether notifications are allowed" ),
					FALSE,
					G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	/**
	 * CactTreeView::tree-signal-count-changed:
	 *
	 * This signal is emitted on BaseWindow parent when the count of items
	 * has changed in the underlying list store.
	 *
	 *   Counting rows is needed to maintain action sensitivities in the
	 *   menubar : at least 'Tools\Export' menu item depends if we have
	 *   exportables, i.e. at least one menu or action.
	 *   Also, the total count of menu/actions/profiles is displayed in the
	 *   statusbar.
	 *
	 *   Rows are first counted when the listview is primarily filled, or
	 *   refilled on demand. Counters are then incremented (resp. decremented)
	 *   when inserting or pasting (resp. deleting) rows in the list.
	 *
	 * Signal args:
	 * - reset if %TRUE, add if %FALSE
	 * - menus count/increment (may be negative)
	 * - actions count/increment (may be negative)
	 * - profiles count/increment (may be negative)
	 *
	 * Handler prototype:
	 * void ( *handler )( BaseWindow *window, gboolean reset,
	 *                    guint menus_count, guint actions_count, guint profiles_count, gpointer user_data );
	 */
	st_signals[ COUNT_CHANGED ] = g_signal_new(
			TREE_SIGNAL_COUNT_CHANGED,
			G_TYPE_OBJECT,
			G_SIGNAL_RUN_LAST,
			0,						/* no default handler */
			NULL,
			NULL,
			cact_cclosure_marshal_VOID__BOOLEAN_INT_INT_INT,
			G_TYPE_NONE,
			4,
			G_TYPE_BOOLEAN, G_TYPE_INT, G_TYPE_INT, G_TYPE_INT );

	/**
	 * CactTreeView::tree-signal-focus-in:
	 *
	 * This signal is emitted on the window when the view gains the focus.
	 * In particular, edition menu is disabled outside of the treeview.
	 *
	 * Signal args: none
	 *
	 * Handler prototype:
	 * void ( *handler )( BaseWindow *window, gpointer user_data )
	 */
	st_signals[ FOCUS_IN ] = g_signal_new(
			TREE_SIGNAL_FOCUS_IN,
			G_TYPE_OBJECT,
			G_SIGNAL_RUN_LAST,
			0,
			NULL,
			NULL,
			g_cclosure_marshal_VOID__VOID,
			G_TYPE_NONE,
			0 );

	/**
	 * CactTreeView::tree-signal-focus-out:
	 *
	 * This signal is emitted on the window when the view loses the focus.
	 * In particular, edition menu is disabled outside of the treeview.
	 *
	 * Signal args: none
	 *
	 * Handler prototype:
	 * void ( *handler )( BaseWindow *window, gpointer user_data )
	 */
	st_signals[ FOCUS_OUT ] = g_signal_new(
			TREE_SIGNAL_FOCUS_OUT,
			G_TYPE_OBJECT,
			G_SIGNAL_RUN_LAST,
			0,
			NULL,
			NULL,
			g_cclosure_marshal_VOID__VOID,
			G_TYPE_NONE,
			0 );

	/**
	 * CactTreeView::tree-signal-level-zero-changed:
	 *
	 * This signal is emitted on the BaseWindow each time the level zero
	 * has changed because an item has been removed or inserted, or when
	 * the level zero has been saved.
	 *
	 * Signal args:
	 * - whether the level zero has changed (%TRUE), or comes to be saved
	 *   (%FALSE).
	 *
	 * Handler prototype:
	 * void ( *handler )( BaseWindow *window, gboolean is_modified, gpointer user_data );
	 */
	st_signals[ LEVEL_ZERO_CHANGED ] = g_signal_new(
			TREE_SIGNAL_LEVEL_ZERO_CHANGED,
			G_TYPE_OBJECT,
			G_SIGNAL_RUN_LAST,
			0,					/* no default handler */
			NULL,
			NULL,
			g_cclosure_marshal_VOID__BOOLEAN,
			G_TYPE_NONE,
			1,
			G_TYPE_BOOLEAN );

	/**
	 * CactTreeView::tree-signal-modified-status-changed:
	 *
	 * This signal is emitted on the BaseWindow when the view detects that
	 * the count of modified NAObjectItems has changed, when an item is
	 * deleted, or when the level zero is changed.
	 *
	 * The signal is actually emitted by the CactTreeIEditable interface
	 * which takes care of all edition features.
	 *
	 * Signal args:
	 * - the new modification status of the tree
	 *
	 * Handler prototype:
	 * void ( *handler )( BaseWindow *window, gboolean is_modified, gpointer user_data )
	 */
	st_signals[ MODIFIED_STATUS ] = g_signal_new(
			TREE_SIGNAL_MODIFIED_STATUS_CHANGED,
			G_TYPE_OBJECT,
			G_SIGNAL_RUN_LAST,
			0,
			NULL,
			NULL,
			g_cclosure_marshal_VOID__BOOLEAN,
			G_TYPE_NONE,
			1,
			G_TYPE_BOOLEAN );

	klass->private = g_new0( CactTreeViewClassPrivate, 1 );
}

static void
tree_ieditable_iface_init( CactTreeIEditableInterface *iface, void *user_data )
{
	static const gchar *thisfn = "cact_main_window_tree_ieditable_iface_init";

	g_debug( "%s: iface=%p, user_data=%p", thisfn, ( void * ) iface, ( void * ) user_data );
}

static void
instance_init( GTypeInstance *instance, gpointer klass )
{
	static const gchar *thisfn = "cact_tree_view_instance_init";
	CactTreeView *self;

	g_return_if_fail( CACT_IS_TREE_VIEW( instance ));

	g_debug( "%s: instance=%p (%s), klass=%p",
			thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ), ( void * ) klass );

	self = CACT_TREE_VIEW( instance );

	self->private = g_new0( CactTreeViewPrivate, 1 );

	self->private->dispose_has_run = FALSE;
}

static void
instance_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec )
{
	CactTreeView *self;

	g_return_if_fail( CACT_IS_TREE_VIEW( object ));
	self = CACT_TREE_VIEW( object );

	if( !self->private->dispose_has_run ){

		switch( property_id ){
			case TREE_PROP_WINDOW_ID:
				g_value_set_pointer( value, self->private->window );
				break;

			case TREE_PROP_PARENT_ID:
				g_value_set_pointer( value, self->private->parent );
				break;

			case TREE_PROP_WIDGET_NAME_ID:
				g_value_set_string( value, self->private->widget_name );
				break;

			case TREE_PROP_MODE_ID:
				g_value_set_uint( value, self->private->mode );
				break;

			case TREE_PROP_NOTIFY_ALLOWED_ID:
				g_value_set_boolean( value, self->private->notify_allowed );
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
	CactTreeView *self;

	g_return_if_fail( CACT_IS_TREE_VIEW( object ));
	self = CACT_TREE_VIEW( object );

	if( !self->private->dispose_has_run ){

		switch( property_id ){
			case TREE_PROP_WINDOW_ID:
				self->private->window = g_value_get_pointer( value );
				break;

			case TREE_PROP_PARENT_ID:
				self->private->parent = g_value_get_pointer( value );
				break;

			case TREE_PROP_WIDGET_NAME_ID:
				g_free( self->private->widget_name );
				self->private->widget_name = g_value_dup_string( value );
				break;

			case TREE_PROP_MODE_ID:
				self->private->mode = g_value_get_uint( value );
				break;

			case TREE_PROP_NOTIFY_ALLOWED_ID:
				self->private->notify_allowed = g_value_get_boolean( value );
				break;

			default:
				G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
				break;
		}
	}
}

static void
instance_constructed( GObject *object )
{
	static const gchar *thisfn = "cact_tree_view_instance_constructed";
	CactTreeViewPrivate *priv;

	g_return_if_fail( CACT_IS_TREE_VIEW( object ));

	priv = CACT_TREE_VIEW( object )->private;

	if( !priv->dispose_has_run ){

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->constructed ){
			G_OBJECT_CLASS( st_parent_class )->constructed( object );
		}

		g_debug( "%s: object=%p (%s)", thisfn, ( void * ) object, G_OBJECT_TYPE_NAME( object ));

		base_window_signal_connect(
				priv->window,
				G_OBJECT( priv->window ),
				BASE_SIGNAL_INITIALIZE_WINDOW,
				G_CALLBACK( on_base_initialize_view ));

		base_window_signal_connect(
				priv->window,
				G_OBJECT( priv->window ),
				BASE_SIGNAL_SHOW_WIDGETS,
				G_CALLBACK( on_base_all_widgets_showed ));

		g_object_set_data( G_OBJECT( priv->window ), WINDOW_DATA_TREE_VIEW, object );

		initialize_gtk( CACT_TREE_VIEW( object ));
	}
}

static void
instance_dispose( GObject *object )
{
	static const gchar *thisfn = "cact_tree_view_instance_dispose";
	CactTreeView *self;

	g_return_if_fail( CACT_IS_TREE_VIEW( object ));

	self = CACT_TREE_VIEW( object );

	if( !self->private->dispose_has_run ){
		g_debug( "%s: object=%p (%s)", thisfn, ( void * ) object, G_OBJECT_TYPE_NAME( object ));

		self->private->dispose_has_run = TRUE;

		if( self->private->mode == TREE_MODE_EDITION ){
			cact_tree_ieditable_terminate( CACT_TREE_IEDITABLE( self ));
		}

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->dispose ){
			G_OBJECT_CLASS( st_parent_class )->dispose( object );
		}
	}
}

static void
instance_finalize( GObject *instance )
{
	static const gchar *thisfn = "cact_tree_view_instance_finalize";
	CactTreeView *self;

	g_return_if_fail( CACT_IS_TREE_VIEW( instance ));

	g_debug( "%s: instance=%p (%s)", thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ));

	self = CACT_TREE_VIEW( instance );

	g_free( self->private->widget_name );

	g_free( self->private );

	/* chain call to parent class */
	if( G_OBJECT_CLASS( st_parent_class )->finalize ){
		G_OBJECT_CLASS( st_parent_class )->finalize( instance );
	}
}

/**
 * cact_tree_view_new:
 * @window: the BaseWindow which embeds the list view.
 * @parent: the GtkWidget parent of the list view.
 * @listview_name: the GtkListView widget name.
 * @mode: management mode.
 *
 * Returns: a newly allocated CactTreeView object, which will be owned
 * by the caller. It is useless to unref it as it will automatically
 * auto-destroys itself at @window finalization.
 *
 * This function is called from CactMainWindow::on_base_initialize_gtk()
 * signal handler, thus only once during the application life.
 */
CactTreeView *
cact_tree_view_new( BaseWindow *window,  GtkWidget *parent, const gchar *listview_name, CactTreeMode mode )
{
	CactTreeView *view;

	view = g_object_new( CACT_TYPE_TREE_VIEW,
			TREE_PROP_WINDOW,      window,
			TREE_PROP_PARENT,      parent,
			TREE_PROP_WIDGET_NAME, listview_name,
			TREE_PROP_MODE,        mode,
			NULL );

	return( view );
}

/*
 * called from instance_constructed()
 *   from cact_tree_view_new()
 *     from CactMainWindow::on_base_initialize_gtk() signal handler
 */
static void
initialize_gtk( CactTreeView *items_view )
{
	static const gchar *thisfn = "cact_tree_view_initialize_gtk";
	GtkListView *listview;
	CactTreeModel *model;
	GtkWidget *label;
	GtkListItemFactory *factory;

	g_debug( "%s: items_view=%p", thisfn, ( void * ) items_view );

	listview = GTK_LIST_VIEW( get_list_view( items_view ));
	model = cact_tree_model_new( items_view->private->window, items_view->private->mode );

	gtk_list_view_set_model( listview, cact_tree_model_get_selection_model( model ));

	/* associates the ItemsView to the label */
	label = na_gtk_utils_find_widget_by_name( items_view->private->parent, "ActionsListLabel" );
	gtk_label_set_mnemonic_widget( GTK_LABEL( label ), GTK_WIDGET( listview ));

	/* create the list item factory for rendering each row */
	factory = gtk_signal_list_item_factory_new();
	g_signal_connect( factory, "setup", G_CALLBACK( setup_list_item ), items_view );
	g_signal_connect( factory, "bind", G_CALLBACK( bind_list_item ), items_view );
	gtk_list_view_set_factory( GTK_LIST_VIEW( listview ), GTK_LIST_ITEM_FACTORY( factory ));

	/* keep a reference to the CactTreeModel for later use
	 * (the list view holds its own reference via gtk_list_view_set_model)
	 */
	items_view->private->model = model;
	g_object_unref( model );

	g_debug( "%s: listview created", thisfn );
}

static void
on_base_initialize_view( BaseWindow *window, gpointer user_data )
{
	static const gchar *thisfn = "cact_tree_view_on_base_initialize_view";
	CactTreeView *items_view;
	GtkListView *listview;
	GtkSelectionModel *selection;

	items_view = CACT_TREE_VIEW( g_object_get_data( G_OBJECT( window ), WINDOW_DATA_TREE_VIEW ));

	if( !items_view->private->dispose_has_run ){

		g_debug( "%s: window=%p (%s), user_data=%p",
				thisfn,
				( void * ) window, G_OBJECT_TYPE_NAME( window ),
				( void * ) user_data );

		listview = GTK_LIST_VIEW( get_list_view( items_view ));
		items_view->private->list_view = listview;

		/* monitors the selection */
		selection = gtk_list_view_get_model( listview );
		base_window_signal_connect(
				window,
				G_OBJECT( selection ),
				"selection-changed",
				G_CALLBACK( on_selection_changed ));

		/* delay all other signal connections until the widget be realized
		 */
		base_window_signal_connect(
				window,
				G_OBJECT( listview ),
				"realize",
				G_CALLBACK( on_tree_view_realized ));

		if( items_view->private->mode == TREE_MODE_EDITION ){
			cact_tree_ieditable_initialize( CACT_TREE_IEDITABLE( items_view ), listview, items_view->private->model, window );
		}
	}
}

static void
on_base_all_widgets_showed( BaseWindow *window, gpointer user_data )
{
	static const gchar *thisfn = "cact_tree_view_on_base_all_widgets_showed";
	CactTreeView *items_view;

	items_view = CACT_TREE_VIEW( g_object_get_data( G_OBJECT( window ), WINDOW_DATA_TREE_VIEW ));

	if( !items_view->private->dispose_has_run ){
		g_debug( "%s: window=%p (%s), user_data=%p",
				thisfn, ( void * ) window, G_OBJECT_TYPE_NAME( window ), ( void * ) user_data );
	}
}

static gboolean
on_button_press_event( GtkWidget *widget, GdkEvent *event, BaseWindow *window )
{
	gboolean stop = FALSE;

	/* single click on right button */
	if( gdk_event_get_event_type( event ) == GDK_BUTTON_PRESS && gdk_button_event_get_button( event ) == 3 ){
		do_open_popup( window, event );
		stop = TRUE;
	}

	return( stop );
}

/*
 * focus is monitored to avoid an accelerator being pressed while on a tab
 * triggers an unwaited operation on the list
 * e.g. when editing an entry field on the tab, pressing Del should _not_
 * delete current row in the list!
 */
static gboolean
on_focus_in( GtkWidget *widget, GdkEvent *event, BaseWindow *window )
{
	gboolean stop = FALSE;

	g_signal_emit_by_name( window, TREE_SIGNAL_FOCUS_IN );

	return( stop );
}

static gboolean
on_focus_out( GtkWidget *widget, GdkEvent *event, BaseWindow *window )
{
	gboolean stop = FALSE;

	g_signal_emit_by_name( window, TREE_SIGNAL_FOCUS_OUT );

	return( stop );
}

static gboolean
on_key_pressed_event( GtkWidget *widget, GdkEvent *event, BaseWindow *window )
{
	gboolean stop = FALSE;
	CactTreeView *items_view;

	items_view = CACT_TREE_VIEW( g_object_get_data( G_OBJECT( window ), WINDOW_DATA_TREE_VIEW ));

	if( !items_view->private->dispose_has_run ){

		if( gdk_key_event_get_keyval( event ) == CACT_KEY_Return || gdk_key_event_get_keyval( event ) == CACT_KEY_KP_Enter ){
			/* Enter: toggle inline edition */
			stop = TRUE;
		}
		if( gdk_key_event_get_keyval( event ) == CACT_KEY_Right || gdk_key_event_get_keyval( event ) == GDK_KEY_Down ){
			navigate_to_next( items_view );
			stop = TRUE;
		}
		if( gdk_key_event_get_keyval( event ) == CACT_KEY_Left || gdk_key_event_get_keyval( event ) == GDK_KEY_Up ){
			navigate_to_prev( items_view );
			stop = TRUE;
		}
	}

	return( stop );
}

/*
 * triggered by the "popup-menu" signal, itself triggered by the keybindings
 */
static gboolean
on_popup_menu( GtkWidget *widget, BaseWindow *window )
{
	do_open_popup( window, NULL );
	return( TRUE );
}
/*
 * handles the "selection-changed" signal emitted on the GtkSelectionModel
 */
static void
on_selection_changed( GtkSelectionModel *selection, BaseWindow *window )
{
	static const gchar *thisfn = "cact_tree_view_on_selection_changed";
	CactTreeView *items_view;
	GList *selected_items;

	items_view = CACT_TREE_VIEW( g_object_get_data( G_OBJECT( window ), WINDOW_DATA_TREE_VIEW ));

	if( !items_view->private->dispose_has_run ){
		if( items_view->private->notify_allowed ){
			g_debug( "%s: selection=%p, window=%p", thisfn, ( void * ) selection, ( void * ) window );

			selected_items = get_selected_items( items_view );
			g_signal_emit_by_name( window, MAIN_SIGNAL_SELECTION_CHANGED, selected_items );
		}
	}
}

static void
on_tree_view_realized( GtkWidget *listview, BaseWindow *window )
{
	g_debug( "cact_tree_view_on_tree_view_realized" );

	/* navigate with the keyboard */
	base_window_signal_connect(
			window,
			G_OBJECT( listview ),
			"key-press-event",
			G_CALLBACK( on_key_pressed_event ));

	/* monitors whether the focus is on the view */
	base_window_signal_connect(
			window,
			G_OBJECT( listview ),
			"focus-in-event",
			G_CALLBACK( on_focus_in ));

	base_window_signal_connect(
			window,
			G_OBJECT( listview ),
			"focus-out-event",
			G_CALLBACK( on_focus_out ));

	/* monitors mouse events */
	base_window_signal_connect(
			window,
			G_OBJECT( listview ),
			"button-press-event",
			G_CALLBACK( on_button_press_event ));

	base_window_signal_connect(
			window,
			G_OBJECT( listview ),
			"popup-menu",
			G_CALLBACK( on_popup_menu ));

	/* force the listview to have the focus at start
	 * and select the first row if it exists
	 */
	gtk_widget_grab_focus( listview );
}

/**
 * cact_tree_view_fill:
 * @view: this #CactTreeView instance.
 *
 * Fill the list view with the provided list of items.
 *
 * Notification of selection changes is temporary suspended during the
 * fillup of the list, so that client is not cluttered with tons of
 * selection-changed messages.
 */
void
cact_tree_view_fill( CactTreeView *view, GList *items )
{
	static const gchar *thisfn = "cact_tree_view_fill";
	CactTreeModel *model;
	gint nb_menus, nb_actions, nb_profiles;

	g_return_if_fail( CACT_IS_TREE_VIEW( view ));

	if( !view->private->dispose_has_run ){
		g_debug( "%s: view=%p, items=%p (count=%u)",
				thisfn, ( void * ) view, ( void * ) items, g_list_length( items ));

		clear_selection( view );
		view->private->notify_allowed = FALSE;
		model = view->private->model;
		cact_tree_model_fill( model, items );

		view->private->notify_allowed = TRUE;
		na_object_count_items( items, &nb_menus, &nb_actions, &nb_profiles );
		g_signal_emit_by_name( view->private->window, TREE_SIGNAL_COUNT_CHANGED, TRUE, nb_menus, nb_actions, nb_profiles );
		g_signal_emit_by_name( view->private->window, TREE_SIGNAL_MODIFIED_STATUS_CHANGED, FALSE );

		select_row_at_position_by_guint( view, 0 );
	}
}

/**
 * cact_tree_view_are_notify_allowed:
 * @view: this #CactTreeView instance.
 *
 * Returns: %TRUE if notifications are allowed, %FALSE else.
 */
gboolean
cact_tree_view_are_notify_allowed( const CactTreeView *view )
{
	gboolean are_allowed;

	g_return_val_if_fail( CACT_IS_TREE_VIEW( view ), FALSE );

	are_allowed = FALSE;

	if( !view->private->dispose_has_run ){

		are_allowed = view->private->notify_allowed;
	}

	return( are_allowed );
}

/**
 * cact_tree_view_set_notify_allowed:
 * @view: this #CactTreeView instance.
 * @allow: whether the notifications are to be allowed.
 */
void
cact_tree_view_set_notify_allowed( CactTreeView *view, gboolean allow )
{
	g_return_if_fail( CACT_IS_TREE_VIEW( view ));

	if( !view->private->dispose_has_run ){

		view->private->notify_allowed = allow;
	}
}

/**
 * cact_tree_view_get_item_by_id:
 * @view: this #CactTreeView instance.
 * @id: the searched #NAObjectItem.
 *
 * Returns: a pointer on the searched #NAObjectItem if it exists, or %NULL.
 *
 * The returned pointer is owned by the underlying model, and should
 * not be released by the caller.
 */
NAObjectItem *
cact_tree_view_get_item_by_id( const CactTreeView *view, const gchar *id )
{
	NAObjectItem *item;

	g_return_val_if_fail( CACT_IS_TREE_VIEW( view ), NULL );

	item = NULL;

	if( !view->private->dispose_has_run ){

		item = cact_tree_model_get_item_by_id( view->private->model, id );
	}

	return( item );
}

/**
 * cact_tree_view_get_items:
 * @view: this #CactTreeView instance.
 *
 * Returns: the content of the current list as a newly allocated list
 * which should be na_object_free_items() by the caller.
 */
GList *
cact_tree_view_get_items( const CactTreeView *view )
{
	return( cact_tree_view_get_items_ex( view, TREE_LIST_ALL ));
}

/**
 * cact_tree_view_get_items_ex:
 * @view: this #CactTreeView instance.
 * @mode: the list content
 *
 * Returns: the content of the current list as a newly allocated list
 * which should be na_object_free_items() by the caller.
 */
GList *
cact_tree_view_get_items_ex( const CactTreeView *view, guint mode )
{
	GList *items;
	CactTreeModel *model;
	GList *deleted;

	g_return_val_if_fail( CACT_IS_TREE_VIEW( view ), NULL );

	items = NULL;

	if( !view->private->dispose_has_run ){

		deleted = NULL;

		if( view->private->mode == TREE_MODE_EDITION ){
			if( mode & TREE_LIST_DELETED ){
				deleted = cact_tree_ieditable_get_deleted( CACT_TREE_IEDITABLE( view ));
			}
		}

		model = view->private->model;
		items = cact_tree_model_get_items( model, mode );

		items = g_list_concat( items, deleted );
	}

	return( items );
}

/**
 * cact_tree_view_select_row_at_position:
 * @view: this #CactTreeView object.
 * @position: the position to be selected.
 *
 * Select the row at the required position.
 *
 * If nothing can be selected (and notify is allowed), at least send a
 * message with an empty selection.
 */
void
cact_tree_view_select_row_at_position( CactTreeView *view, guint position )
{
	static const gchar *thisfn = "cact_tree_view_select_row_at_position";
	gboolean something = FALSE;
	GtkSelectionModel *selection;
	GListModel *model;

	g_return_if_fail( CACT_IS_TREE_VIEW( view ));

	if( !view->private->dispose_has_run ){

		g_debug( "%s: view=%p, position=%u", thisfn, ( void * ) view, position );

		model = (GListModel *) gtk_list_view_get_model( GTK_LIST_VIEW( view->private->list_view ));
		if( position < g_list_model_get_n_items( model )){

			selection = gtk_list_view_get_model( GTK_LIST_VIEW( view->private->list_view ));
			gtk_selection_model_select_item( selection, position, TRUE );
			something = TRUE;
		}

		if( !something ){
			if( view->private->notify_allowed ){
				g_signal_emit_by_name( view->private->window, MAIN_SIGNAL_SELECTION_CHANGED, NULL );
			}
		}
	}
}

static void
clear_selection( CactTreeView *view )
{
	GtkSelectionModel *selection;

	selection = gtk_list_view_get_model( GTK_LIST_VIEW( view->private->list_view ));
	gtk_selection_model_unselect_all( selection );
}

static GList *
get_selected_items( CactTreeView *view )
{
	GList *items;
	GtkSelectionModel *selection;
	GListModel *model;
	GtkBitset *selected;
	guint n_items, i;

	items = NULL;
	selection = gtk_list_view_get_model( GTK_LIST_VIEW( view->private->list_view ));
	model = (GListModel *) selection;

	selected = gtk_selection_model_get_selection( selection );
	n_items = gtk_bitset_get_size( selected );

	for( i = 0 ; i < n_items ; i++ ){
		guint position;
		NAObject *object;

		position = gtk_bitset_get_nth( selected, i );
		object = NA_OBJECT( g_list_model_get_item( model, position ));
		if( object ){
			items = g_list_prepend( items, na_object_ref( object ));
			g_object_unref( object );
		}
	}

	gtk_bitset_unref( selected );

	return( g_list_reverse( items ));
}

static GtkWidget *
get_list_view( CactTreeView *items_view )
{
	return( na_gtk_utils_find_widget_by_name(
			items_view->private->parent,
			items_view->private->widget_name ));
}

/*
 * navigate_to_next:
 * @view: this #CactTreeView object.
 *
 * On right/down arrow, go to the next row.
 */
static void
navigate_to_next( CactTreeView *view )
{
	GtkSelectionModel *selection;
	GListModel *model;
	GtkBitset *selected;
	guint n_items;
	guint pos;

	selection = gtk_list_view_get_model( GTK_LIST_VIEW( view->private->list_view ));
	model = (GListModel *) selection;

	n_items = g_list_model_get_n_items( model );

	/* find current selection */
	selected = gtk_selection_model_get_selection( selection );
	if( gtk_bitset_get_size( selected ) == 1 ){
		pos = gtk_bitset_get_nth( selected, 0 );
		if( pos + 1 < n_items ){
			gtk_selection_model_select_item( selection, pos + 1, TRUE );
		}
	} else if( n_items > 0 ){
		gtk_selection_model_select_item( selection, 0, TRUE );
	}
	gtk_bitset_unref( selected );
}

/*
 * navigate_to_prev:
 * @view: this #CactTreeView object.
 *
 * On left/up arrow, go to the previous row.
 */
static void
navigate_to_prev( CactTreeView *view )
{
	GtkSelectionModel *selection;
	GListModel *model;
	GtkBitset *selected;
	guint n_items;
	guint pos;

	selection = gtk_list_view_get_model( GTK_LIST_VIEW( view->private->list_view ));
	model = (GListModel *) selection;

	n_items = g_list_model_get_n_items( model );

	/* find current selection */
	selected = gtk_selection_model_get_selection( selection );
	if( gtk_bitset_get_size( selected ) == 1 ){
		pos = gtk_bitset_get_nth( selected, 0 );
		if( pos > 0 ){
			gtk_selection_model_select_item( selection, pos - 1, TRUE );
		}
	} else if( n_items > 0 ){
		gtk_selection_model_select_item( selection, n_items - 1, TRUE );
	}
	gtk_bitset_unref( selected );
}

static void
do_open_popup( BaseWindow *window, GdkEvent *event )
{
	if( event ){
	}

	g_signal_emit_by_name( window, MAIN_SIGNAL_CONTEXT_MENU, event, "/ui/TreeContext" );
}

/*
 * cact_tree_view_select_row_at_position_by_guint:
 * @view: this #CactTreeView object.
 * @position: the position to be selected.
 *
 * cf. cact_tree_view_select_row_at_position().
 */
/*
 * GTK4 port: the list is flat (no expanded/collapsed nodes), so both
 * operations are no-ops. They are kept as public wrappers because the
 * menubar still exposes View / Expand all and View / Collapse all.
 */
void
cact_tree_view_expand_all( CactTreeView *view )
{
	g_return_if_fail( CACT_IS_TREE_VIEW( view ));

	if( !view->private->dispose_has_run ){
		g_debug( "cact_tree_view_expand_all: view=%p (flat list, nothing to expand)",
				( void * ) view );
	}
}

void
cact_tree_view_collapse_all( CactTreeView *view )
{
	g_return_if_fail( CACT_IS_TREE_VIEW( view ));

	if( !view->private->dispose_has_run ){
		g_debug( "cact_tree_view_collapse_all: view=%p (flat list, nothing to collapse)",
				( void * ) view );
	}
}

static void
select_row_at_position_by_guint( CactTreeView *view, guint position )
{
	cact_tree_view_select_row_at_position( view, position );
}

/*
 * List item factory setup: create the row widget (icon + label).
 */
static void
setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, CactTreeView *view )
{
	GtkWidget *box;
	GtkWidget *image;
	GtkWidget *label;

	box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	image = gtk_image_new();
	label = gtk_label_new( NULL );
	gtk_label_set_xalign( GTK_LABEL( label ), 0.0 );
	gtk_label_set_ellipsize( GTK_LABEL( label ), PANGO_ELLIPSIZE_END );

	gtk_box_append( GTK_BOX( box ), image );
	gtk_box_append( GTK_BOX( box ), label );

	gtk_list_item_set_child( list_item, box );
	g_object_set_data_full( G_OBJECT( list_item ), "cact-tree-view-image", image, NULL );
	g_object_set_data_full( G_OBJECT( list_item ), "cact-tree-view-label", label, NULL );
}

/*
 * List item factory bind: populate the row widget with object data.
 */
static void
bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, CactTreeView *view )
{
	NAObject *object;
	GtkWidget *image;
	GtkWidget *label;
	const gchar *icon_name;
	gchar *label_text;

	object = NA_OBJECT( gtk_list_item_get_item( list_item ));
	if( !object ){
		return;
	}

	image = GTK_WIDGET( g_object_get_data( G_OBJECT( list_item ), "cact-tree-view-image" ));
	label = GTK_WIDGET( g_object_get_data( G_OBJECT( list_item ), "cact-tree-view-label" ));

	if( !image || !label ){
		GtkWidget *box = gtk_list_item_get_child( list_item );
		if( box ){
			image = gtk_widget_get_first_child( box );
			label = gtk_widget_get_next_sibling( image );
		}
	}

	icon_name = na_object_get_icon( object );
	if( icon_name && *icon_name ){
		gtk_image_set_from_icon_name( GTK_IMAGE( image ), icon_name );
	} else {
		gtk_image_clear( GTK_IMAGE( image ));
	}

	label_text = na_object_get_label( object );
	gtk_label_set_text( GTK_LABEL( label ), label_text );
	g_free( label_text );

	/* styling: CSS classes for modified/invalid state */
	gtk_widget_remove_css_class( label, "cact-modified" );
	gtk_widget_remove_css_class( label, "cact-invalid" );

	if( view->private->mode == TREE_MODE_EDITION ){
		if( na_object_is_modified( object )){
			gtk_widget_add_css_class( label, "cact-modified" );
		}
		if( !na_object_is_valid( object )){
			gtk_widget_add_css_class( label, "cact-invalid" );
		}
	}
}
