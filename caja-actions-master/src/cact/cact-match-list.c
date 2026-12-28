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

#include <glib.h>
#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include <api/na-object-api.h>
#include <api/na-core-utils.h>

#include "base-keysyms.h"
#include "base-gtk-utils.h"
#include "cact-main-tab.h"
#include "cact-match-list.h"

/* column ordering (kept for API reference)
 */
enum {
	ITEM_COLUMN = 0,
	MUST_MATCH_COLUMN,
	MUST_NOT_MATCH_COLUMN,
	N_COLUMN
};

/* ----------------------------------------------------------------------- */
/* CactMatchRow: a simple GObject holding one match row's data             */
/* ----------------------------------------------------------------------- */

typedef struct _CactMatchRow        CactMatchRow;
typedef struct _CactMatchRowClass   CactMatchRowClass;

struct _CactMatchRow {
	GObject   parent;
	gchar    *filter;
	gboolean  must_match;
	gboolean  must_not_match;
};

struct _CactMatchRowClass {
	GObjectClass parent_class;
};

GType cact_match_row_get_type( void );

G_DEFINE_TYPE( CactMatchRow, cact_match_row, G_TYPE_OBJECT )

#define CACT_TYPE_MATCH_ROW             ( cact_match_row_get_type() )
#define CACT_MATCH_ROW( obj )           ( G_TYPE_CHECK_INSTANCE_CAST( ( obj ), CACT_TYPE_MATCH_ROW, CactMatchRow ))
#define CACT_IS_MATCH_ROW( obj )        ( G_TYPE_CHECK_INSTANCE_TYPE( ( obj ), CACT_TYPE_MATCH_ROW ))

enum {
	PROP_MATCH_ROW_0,
	PROP_MATCH_ROW_FILTER,
	PROP_MATCH_ROW_MUST_MATCH,
	PROP_MATCH_ROW_MUST_NOT_MATCH,
	N_PROP_MATCH_ROW
};

static GParamSpec *st_match_row_properties[ N_PROP_MATCH_ROW ];

static void
cact_match_row_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec )
{
	CactMatchRow *row = CACT_MATCH_ROW( object );

	switch( property_id ){
		case PROP_MATCH_ROW_FILTER:
			g_free( row->filter );
			row->filter = g_value_dup_string( value );
			break;
		case PROP_MATCH_ROW_MUST_MATCH:
			row->must_match = g_value_get_boolean( value );
			break;
		case PROP_MATCH_ROW_MUST_NOT_MATCH:
			row->must_not_match = g_value_get_boolean( value );
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
			break;
	}
}

static void
cact_match_row_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec )
{
	CactMatchRow *row = CACT_MATCH_ROW( object );

	switch( property_id ){
		case PROP_MATCH_ROW_FILTER:
			g_value_set_string( value, row->filter );
			break;
		case PROP_MATCH_ROW_MUST_MATCH:
			g_value_set_boolean( value, row->must_match );
			break;
		case PROP_MATCH_ROW_MUST_NOT_MATCH:
			g_value_set_boolean( value, row->must_not_match );
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
			break;
	}
}

static void
cact_match_row_dispose( GObject *object )
{
	CactMatchRow *row = CACT_MATCH_ROW( object );

	g_free( row->filter );
	row->filter = NULL;

	G_OBJECT_CLASS( cact_match_row_parent_class )->dispose( object );
}

static void
cact_match_row_class_init( CactMatchRowClass *klass )
{
	GObjectClass *object_class = G_OBJECT_CLASS( klass );

	object_class->set_property = cact_match_row_set_property;
	object_class->get_property = cact_match_row_get_property;
	object_class->dispose = cact_match_row_dispose;

	st_match_row_properties[ PROP_MATCH_ROW_FILTER ] =
		g_param_spec_string( "filter", "Filter", "Filter text", NULL,
			G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_match_row_properties[ PROP_MATCH_ROW_MUST_MATCH ] =
		g_param_spec_boolean( "must-match", "Must match", "Whether this is a must-match filter",
			FALSE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_match_row_properties[ PROP_MATCH_ROW_MUST_NOT_MATCH ] =
		g_param_spec_boolean( "must-not-match", "Must not match", "Whether this is a must-not-match filter",
			FALSE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );

	g_object_class_install_properties( object_class, N_PROP_MATCH_ROW, st_match_row_properties );
}

static void
cact_match_row_init( CactMatchRow *row )
{
}

const gchar *cact_match_row_get_filter( CactMatchRow *row );
void         cact_match_row_set_filter( CactMatchRow *row, const gchar *filter );
gboolean     cact_match_row_get_must_match( CactMatchRow *row );
void         cact_match_row_set_must_match( CactMatchRow *row, gboolean must_match );
gboolean     cact_match_row_get_must_not_match( CactMatchRow *row );
void         cact_match_row_set_must_not_match( CactMatchRow *row, gboolean must_not_match );

const gchar *
cact_match_row_get_filter( CactMatchRow *row )
{
	g_return_val_if_fail( CACT_IS_MATCH_ROW( row ), NULL );
	return( row->filter );
}

void
cact_match_row_set_filter( CactMatchRow *row, const gchar *filter )
{
	g_return_if_fail( CACT_IS_MATCH_ROW( row ) );
	if( g_strcmp0( row->filter, filter ) != 0 ){
		g_free( row->filter );
		row->filter = g_strdup( filter );
		g_object_notify_by_pspec( G_OBJECT( row ), st_match_row_properties[ PROP_MATCH_ROW_FILTER ] );
	}
}

gboolean
cact_match_row_get_must_match( CactMatchRow *row )
{
	g_return_val_if_fail( CACT_IS_MATCH_ROW( row ), FALSE );
	return( row->must_match );
}

void
cact_match_row_set_must_match( CactMatchRow *row, gboolean must_match )
{
	g_return_if_fail( CACT_IS_MATCH_ROW( row ) );
	if( row->must_match != must_match ){
		row->must_match = must_match;
		if( must_match && row->must_not_match ){
			row->must_not_match = FALSE;
			g_object_notify_by_pspec( G_OBJECT( row ), st_match_row_properties[ PROP_MATCH_ROW_MUST_NOT_MATCH ] );
		}
		g_object_notify_by_pspec( G_OBJECT( row ), st_match_row_properties[ PROP_MATCH_ROW_MUST_MATCH ] );
	}
}

gboolean
cact_match_row_get_must_not_match( CactMatchRow *row )
{
	g_return_val_if_fail( CACT_IS_MATCH_ROW( row ), FALSE );
	return( row->must_not_match );
}

void
cact_match_row_set_must_not_match( CactMatchRow *row, gboolean must_not_match )
{
	g_return_if_fail( CACT_IS_MATCH_ROW( row ) );
	if( row->must_not_match != must_not_match ){
		row->must_not_match = must_not_match;
		if( must_not_match && row->must_match ){
			row->must_match = FALSE;
			g_object_notify_by_pspec( G_OBJECT( row ), st_match_row_properties[ PROP_MATCH_ROW_MUST_MATCH ] );
		}
		g_object_notify_by_pspec( G_OBJECT( row ), st_match_row_properties[ PROP_MATCH_ROW_MUST_NOT_MATCH ] );
	}
}

/* ----------------------------------------------------------------------- */
/* MatchListData                                                           */
/* ----------------------------------------------------------------------- */

typedef struct {
	BaseWindow      *window;
	gchar           *tab_name;
	guint            tab_id;
	GtkListView         *listview;
	GtkSingleSelection *selection;
	GListStore         *store;
	GtkWidget          *addbutton;
	GtkWidget       *removebutton;
	pget_filters     pget;
	pset_filters     pset;
	pon_add_cb       pon_add;
	pon_remove_cb    pon_remove;
	guint            match_header;
	gchar           *item_header;
	gboolean         editable_filter;
	/* dynamic data */
	gboolean         on_selection_change;
	gboolean         editable_item;
}
	MatchListData;

static void         initialize_pseudo_iface( MatchListData *data );
static void         create_list_model( MatchListData *data );
static void         on_base_initialize_window( BaseWindow *window, MatchListData *data );
static void         on_main_selection_changed( BaseWindow *window, GList *selected_items, MatchListData *data );

static void         on_add_filter_clicked( GtkButton *button, MatchListData *data );
static void         on_remove_filter_clicked( GtkButton *button, MatchListData *data );
static gboolean     on_key_pressed_event( GtkWidget *widget, GdkEvent *event, MatchListData *data );
static void         on_row_filter_changed( GtkEditable *editable, GtkListItem *list_item );
static void         on_row_must_match_toggled( GtkToggleButton *button, GtkListItem *list_item );
static void         on_row_must_not_match_toggled( GtkToggleButton *button, GtkListItem *list_item );
static void         on_selection_changed( GtkSelectionModel *selection, guint position, guint n_items, MatchListData *data );

static void         add_filter( MatchListData *data, const gchar *filter, const gchar *prefix );
static guint        count_filters( const gchar *filter, MatchListData *data );
static void         delete_current_row( MatchListData *data );
static void         edit_inline( MatchListData *data );
static void         insert_new_row( MatchListData *data );
static void         insert_new_row_data( MatchListData *data, const gchar *filter, gboolean match, gboolean no_match );
static void         insert_new_row_data_nosync( MatchListData *data, const gchar *filter, gboolean match, gboolean no_match );
static gchar       *search_for_unique_label( const gchar *propal, MatchListData *data );
static void         sync_filters_to_context( MatchListData *data );
static GSList       *cact_match_list_get_rows_data( MatchListData *data );

static void         on_instance_finalized( MatchListData *data, BaseWindow *window );

/* list item factory callbacks
 */
static void         setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, MatchListData *data );
static void         bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, MatchListData *data );
static gint         cact_match_row_compare_filter( gconstpointer a, gconstpointer b, gpointer user_data );

/**
 * cact_match_list_init_with_args:
 * @window: the #BaseWindow window which contains the view.
 * @tab_name: a string constant which identifies this page.
 * @tab_id: our id for this page.
 * @listview: the #GtkListView widget.
 * @addbutton: the #GtkButton widget.
 * @removebutton: the #GtkButton widget.
 * @pget: a pointer to the function to get the list of filters.
 * @pset: a pointer to the function to set the list of filters.
 * @pon_add: an optional pointer to a function which handles the Add button.
 * @pon_remove: an optional pointer to a function which handles the Remove button.
 * @item_header: the title of the item header.
 *
 * Initialize this pseudo-interface, and creates the list model.
 *
 * This function can only be called when (and so should be called immediately
 * after) the Gtk toplevel has been first initialized. This is because we need
 * here pointers to GtkListView and GtkButton widgets.
 */
void
cact_match_list_init_with_args( BaseWindow *window, const gchar *tab_name,
				guint tab_id,
				GtkWidget *listview,
				GtkWidget *addbutton,
				GtkWidget *removebutton,
				pget_filters pget,
				pset_filters pset,
				pon_add_cb pon_add,
				pon_remove_cb pon_remove,
				guint match_header,
				const gchar *item_header,
				gboolean editable_filter )
{
	static const gchar *thisfn = "cact_match_list_init_with_args";
	MatchListData *data;

	g_return_if_fail( BASE_IS_WINDOW( window ));

	g_debug( "%s: window=%p, tab_name=%s", thisfn, ( void * ) window, tab_name );

	data = g_new0( MatchListData, 1 );

	/* parameters
	 */
	data->window = window;
	data->tab_name = g_strdup( tab_name );
	data->tab_id = tab_id;
	data->listview = GTK_LIST_VIEW( listview );
	data->addbutton = addbutton;
	data->removebutton = removebutton;
	data->pget = pget;
	data->pset = pset;
	data->pon_add = pon_add;
	data->pon_remove = pon_remove;
	data->match_header = match_header;
	data->item_header = g_strdup( item_header );
	data->editable_filter = editable_filter;

	/* dynamic data
	 */
	data->on_selection_change = FALSE;
	data->editable_item = FALSE;

	g_object_set_data( G_OBJECT( window ), tab_name, data );

	initialize_pseudo_iface( data );
	create_list_model( data );
}

static void
initialize_pseudo_iface( MatchListData *data )
{
	base_window_signal_connect_with_data(
			data->window,
			G_OBJECT( data->window ),
			BASE_SIGNAL_INITIALIZE_WINDOW,
			G_CALLBACK( on_base_initialize_window ),
			data );

	g_object_weak_ref( G_OBJECT( data->window ), ( GWeakNotify ) on_instance_finalized, data );
}

static void
create_list_model( MatchListData *data )
{
	GListStore *store;
	GtkCustomSorter *sorter;
	GtkSortListModel *sort_model;
	GtkListItemFactory *factory;

	store = g_list_store_new( CACT_TYPE_MATCH_ROW );
	data->store = store;

	/* keep the default ascending order by filter, like the GTK3 view
	 */
	sorter = gtk_custom_sorter_new( cact_match_row_compare_filter, NULL, NULL );
	sort_model = gtk_sort_list_model_new( G_LIST_MODEL( store ), GTK_SORTER( sorter ));
	g_object_unref( sorter );
	data->selection = gtk_single_selection_new( G_LIST_MODEL( sort_model ));
	gtk_list_view_set_model( GTK_LIST_VIEW( data->listview ), ( GtkSelectionModel * ) data->selection );
	g_object_unref( store );

	/* create the list item factory for rendering each row
	 */
	factory = gtk_signal_list_item_factory_new();
	g_signal_connect( factory, "setup", G_CALLBACK( setup_list_item ), data );
	g_signal_connect( factory, "bind", G_CALLBACK( bind_list_item ), data );
	gtk_list_view_set_factory( GTK_LIST_VIEW( data->listview ), GTK_LIST_ITEM_FACTORY( factory ));
}

/*
 *  Initializes the tab widget at each time the widget will be displayed.
 * Connect signals.
 */
static void
on_base_initialize_window( BaseWindow *window, MatchListData *data )
{
	g_return_if_fail( data != NULL );

	if( data->pon_add ){
		base_window_signal_connect(
				window,
				G_OBJECT( data->addbutton ),
				"clicked",
				G_CALLBACK( data->pon_add ));
	} else {
		base_window_signal_connect_with_data(
				window,
				G_OBJECT( data->addbutton ),
				"clicked",
				G_CALLBACK( on_add_filter_clicked ),
				data );
	}

	if( data->pon_remove ){
		base_window_signal_connect(
				window,
				G_OBJECT( data->removebutton ),
				"clicked",
				G_CALLBACK( data->pon_remove ));
	} else {
		base_window_signal_connect_with_data(
				window,
				G_OBJECT( data->removebutton ),
				"clicked",
				G_CALLBACK( on_remove_filter_clicked ),
				data );
	}

	base_window_signal_connect_with_data(
			window,
			G_OBJECT( ( GtkSelectionModel * ) data->selection ),
			"selection-changed",
			G_CALLBACK( on_selection_changed ),
			data );

	base_window_signal_connect_with_data(
			window,
			G_OBJECT( data->listview ),
			"key-press-event",
			G_CALLBACK( on_key_pressed_event ),
			data );

	base_window_signal_connect_with_data(
			window,
			G_OBJECT( window ),
			MAIN_SIGNAL_SELECTION_CHANGED,
			G_CALLBACK( on_main_selection_changed ),
			data );
}

/*
 * Called each time the selection changes in the Actions tree view.
 *
 * Basically we are using here a rather common scheme:
 * - object has a GSList of strings, each of one being a filter description,
 *   which may be negated
 * - the list is displayed in a listview with radio toggle buttons
 *   so that a user cannot have both positive and negative assertions
 *   for the same basename filter
 * - update the object with a summary of the listbox contents
 */
static void
on_main_selection_changed( BaseWindow *window, GList *selected_items, MatchListData *data )
{
	static const gchar *thisfn = "cact_match_list_on_main_selection_changed";
	NAIContext *context;
	gboolean enable_tab;
	GSList *filters;
	GListModel *model;
	GtkSingleSelection *selection;

	g_return_if_fail( BASE_IS_WINDOW( window ));
	g_return_if_fail( data != NULL );

	( void ) selected_items;

	g_object_get( G_OBJECT( window ),
			MAIN_PROP_CONTEXT, &context, MAIN_PROP_EDITABLE, &data->editable_item,
			NULL );

	enable_tab = ( context != NULL );
	cact_main_tab_enable_page( CACT_MAIN_WINDOW( data->window ), data->tab_id, enable_tab );

	data->on_selection_change = TRUE;

	filters = context ? ( *data->pget )( context ) : NULL;
	g_debug( "%s: filters=%p (count=%d)", thisfn, ( void * ) filters, filters ? g_slist_length( filters ) : -1 );

	selection = data->selection;
	model = gtk_single_selection_get_model( selection );
	g_list_store_remove_all( data->store );

	if( filters ){
		na_core_utils_slist_dump( thisfn, filters );
		GSList *iter;
		for( iter = filters ; iter ; iter = iter->next ){
			const gchar *filter = ( const gchar * ) iter->data;
			gboolean match = TRUE;
			gboolean no_match = FALSE;

			if( filter[0] == '!' ){
				match = FALSE;
				no_match = TRUE;
				filter = filter + 1;
			}

			insert_new_row_data_nosync( data, filter, match, no_match );
		}
		na_core_utils_slist_free( filters );
	}

	base_gtk_utils_set_editable( G_OBJECT( data->addbutton ), data->editable_item );
	base_gtk_utils_set_editable( G_OBJECT( data->removebutton ), data->editable_item );
	gtk_widget_set_sensitive( data->removebutton, FALSE );

	data->on_selection_change = FALSE;

	if( g_list_model_get_n_items( model ) > 0 ){
		gtk_single_selection_set_selected( selection, 0 );
	}
}

/**
 * cact_match_list_insert_row:
 * @window: the #BaseWindow window which contains the view.
 * @tab_name: a string constant which identifies this page.
 * @filter: the item to add.
 * @match: whether the 'must match' column is checked.
 * @not_match: whether the 'must not match' column is checked.
 *
 * Add a new row to the list view.
 */
void
cact_match_list_insert_row( BaseWindow *window, const gchar *tab_name, const gchar *filter, gboolean match, gboolean not_match )
{
	MatchListData *data;

	data = ( MatchListData * ) g_object_get_data( G_OBJECT( window ), tab_name );
	g_return_if_fail( data != NULL );

	insert_new_row_data( data, filter, match, not_match );
}

/**
 * cact_match_list_get_rows:
 * @window: the #BaseWindow window which contains the view.
 * @tab_name: a string constant which identifies this page.
 *
 * Returns the list of rows as a newly allocated string list which should
 * be na_core_utils_slist_free() by the caller.
 */
static GSList *
cact_match_list_get_rows_data( MatchListData *data )
{
	GSList *filters;
	GListModel *model;
	CactMatchRow *row;
	guint n, i;

	model = gtk_single_selection_get_model( data->selection );
	filters = NULL;
	n = g_list_model_get_n_items( model );
	for( i = 0 ; i < n ; i++ ){
		row = CACT_MATCH_ROW( g_list_model_get_item( model, i ));
		if( row ){
			const gchar *filter = cact_match_row_get_filter( row );
			if( filter && *filter ){
				if( cact_match_row_get_must_not_match( row )){
					filters = g_slist_prepend( filters, g_strdup_printf( "!%s", filter ));
				} else {
					filters = g_slist_prepend( filters, g_strdup( filter ));
				}
			}
			g_object_unref( row );
		}
	}

	return( filters );
}

GSList *
cact_match_list_get_rows( BaseWindow *window, const gchar *tab_name )
{
	MatchListData *data;

	data = ( MatchListData * ) g_object_get_data( G_OBJECT( window ), tab_name );
	g_return_val_if_fail( data != NULL, NULL );

	return( cact_match_list_get_rows_data( data ));
}

/* callback function called when the user clicks on "Add" button
 * and no application callback has been provided by the caller
 * at initialization time
 */
static void
on_add_filter_clicked( GtkButton *button, MatchListData *data )
{
	( void ) button;
	insert_new_row( data );
}

static void
on_remove_filter_clicked( GtkButton *button, MatchListData *data )
{
	( void ) button;
	delete_current_row( data );
}

static gboolean
on_key_pressed_event( GtkWidget *widget, GdkEvent *event, MatchListData *data )
{
	gboolean stop;

	stop = FALSE;

	if( gdk_event_get_event_type( event ) != GDK_KEY_PRESS ){
		return( FALSE );
	}

	if( gdk_key_event_get_keyval( event ) == CACT_KEY_F2 ){
		if( data->editable_filter ){
			edit_inline( data );
			stop = TRUE;
		}
	}

	if( gdk_key_event_get_keyval( event ) == CACT_KEY_Insert || gdk_key_event_get_keyval( event ) == CACT_KEY_KP_Insert ){
		if( data->editable_item ){
			insert_new_row( data );
			stop = TRUE;
		}
	}

	if( gdk_key_event_get_keyval( event ) == CACT_KEY_Delete || gdk_key_event_get_keyval( event ) == CACT_KEY_KP_Delete ){
		if( data->editable_item ){
			delete_current_row( data );
			stop = TRUE;
		}
	}

	return( stop );
}

static void
on_selection_changed( GtkSelectionModel *selection, guint position, guint n_items, MatchListData *data )
{
	guint pos;

	( void ) selection;
	( void ) position;
	( void ) n_items;
	pos = gtk_single_selection_get_selected( data->selection );
	gtk_widget_set_sensitive( data->removebutton,
			data->editable_item && pos != ( guint ) -1 );
}

static void
add_filter( MatchListData *data, const gchar *filter, const gchar *prefix )
{
	NAIContext *context;
	GSList *filters;
	gchar *to_add;

	g_object_get( G_OBJECT( data->window ), MAIN_PROP_CONTEXT, &context, NULL );

	if( context ){
		filters = ( *data->pget )( context );
		to_add = g_strdup_printf( "%s%s", prefix, filter );
		filters = g_slist_prepend( filters, to_add );
		( *data->pset )( context, filters );
		na_core_utils_slist_free( filters );

		g_signal_emit_by_name( G_OBJECT( data->window ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
	}
}

static guint
count_filters( const gchar *filter, MatchListData *data )
{
	guint count;
	GSList *filters;

	filters = cact_match_list_get_rows_data( data );
	count = na_core_utils_slist_count( filters, filter );
	na_core_utils_slist_free( filters );

	return( count );
}

static void
delete_current_row( MatchListData *data )
{
	GtkSingleSelection *selection;
	GListModel *list_model;
	guint pos;
	int store_pos;
	guint i;
	guint n_store;
	gchar *filter;
	NAIContext *context;
	GSList *filters;
	gchar *to_remove;
	CactMatchRow *row;

	selection = data->selection;
	list_model = gtk_single_selection_get_model( selection );

	pos = gtk_single_selection_get_selected( selection );
	if( pos == ( guint ) -1 )
		return;

	row = CACT_MATCH_ROW( g_list_model_get_item( list_model, pos ));
	if( !row )
		return;

	filter = g_strdup( cact_match_row_get_filter( row ));

	store_pos = -1;
	n_store = g_list_model_get_n_items( G_LIST_MODEL( data->store ));
	for( i = 0 ; i < n_store ; i++ ){
		GObject *item = g_list_model_get_item( G_LIST_MODEL( data->store ), i );
		if( item == G_OBJECT( row ) ){
			store_pos = i;
			g_object_unref( item );
			break;
		}
		g_object_unref( item );
	}

	g_object_unref( row );

	if( store_pos == -1 ){
		g_free( filter );
		return;
	}

	g_list_store_remove( data->store, store_pos );

	g_object_get( G_OBJECT( data->window ), MAIN_PROP_CONTEXT, &context, NULL );

	if( context ){
		filters = ( *data->pget )( context );

		if( filters ){
			to_remove = g_strdup_printf( "!%s", filter );
			filters = na_core_utils_slist_remove_ascii( filters, to_remove );
			g_free( to_remove );
			filters = na_core_utils_slist_remove_ascii( filters, filter );
			( *data->pset )( context, filters );
			na_core_utils_slist_free( filters );

			g_signal_emit_by_name( G_OBJECT( data->window ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
		}
	}

	g_free( filter );

	/* move selection to next row or previous
	 */
	if( g_list_model_get_n_items( list_model ) > 0 ){
		guint n = g_list_model_get_n_items( list_model );
		guint new_pos = ( pos < n ) ? pos : n - 1;
		gtk_single_selection_set_selected( selection, new_pos );
	}
}

static void
edit_inline( MatchListData *data )
{
	GtkSingleSelection *selection = data->selection;
	guint pos = gtk_single_selection_get_selected( selection );

	if( pos != ( guint ) -1 )
		gtk_single_selection_set_selected( selection, pos );
}

static void
insert_new_row( MatchListData *data )
{
	/* i18n notes : new filter for a new row in a match/no match list */
	static const gchar *filter_label = N_( "new-filter" );
	gchar *label;

	label = search_for_unique_label( gettext( filter_label ), data );
	insert_new_row_data( data, label, TRUE, FALSE );
	g_free( label );
}

static void
insert_new_row_data_nosync( MatchListData *data, const gchar *filter, gboolean match, gboolean no_match )
{
	CactMatchRow *row;

	g_return_if_fail( !( match && no_match ));

	row = g_object_new( CACT_TYPE_MATCH_ROW,
			"filter",         filter,
			"must-match",     match,
			"must-not-match", no_match,
			NULL );
	g_list_store_insert( data->store, 0, row );
	g_object_unref( row );
}

static void
insert_new_row_data( MatchListData *data, const gchar *filter, gboolean match, gboolean not_match )
{
	insert_new_row_data_nosync( data, filter, match, not_match );

	if( match ){
		add_filter( data, filter, "" );
	}

	if( not_match ){
		add_filter( data, filter, "!" );
	}
}

static gchar *
search_for_unique_label( const gchar *propal, MatchListData *data )
{
	gchar *label;
	guint count;

	label = g_strdup( propal );
	count = 1;

	while( count_filters( label, data ) >= 1 ){
		g_free( label );
		label = g_strdup_printf( "%s-%d", propal, ++count );
	}

	return( label );
}

static void
sync_filters_to_context( MatchListData *data )
{
	NAIContext *context;
	GSList *filters;
	GListModel *model;
	CactMatchRow *row;
	guint n, i;

	g_object_get( G_OBJECT( data->window ), MAIN_PROP_CONTEXT, &context, NULL );
	if( !context ){
		return;
	}

	model = gtk_single_selection_get_model( data->selection );
	filters = NULL;
	n = g_list_model_get_n_items( model );
	for( i = 0 ; i < n ; i++ ){
		row = CACT_MATCH_ROW( g_list_model_get_item( model, i ));
		if( row ){
			const gchar *filter = cact_match_row_get_filter( row );
			if( filter && *filter ){
				if( cact_match_row_get_must_not_match( row )){
					filters = g_slist_prepend( filters, g_strdup_printf( "!%s", filter ));
				} else {
					filters = g_slist_prepend( filters, g_strdup( filter ));
				}
			}
			g_object_unref( row );
		}
	}

	( *data->pset )( context, filters );
	na_core_utils_slist_free( filters );

	g_signal_emit_by_name( G_OBJECT( data->window ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
}

static void
on_row_filter_changed( GtkEditable *editable, GtkListItem *list_item )
{
	CactMatchRow *row;
	gchar *new_text;
	MatchListData *data;

	row = CACT_MATCH_ROW( gtk_list_item_get_item( list_item ));
	if( !row )
		return;

	new_text = g_strdup( gtk_editable_get_text( editable ));
	cact_match_row_set_filter( row, new_text );
	g_free( new_text );

	data = ( MatchListData * ) g_object_get_data( G_OBJECT( row ), "match-list-data" );
	if( data && !data->on_selection_change ){
		sync_filters_to_context( data );
	}
}

static void
on_row_must_match_toggled( GtkToggleButton *button, GtkListItem *list_item )
{
	CactMatchRow *row;
	MatchListData *data;

	row = CACT_MATCH_ROW( gtk_list_item_get_item( list_item ));
	if( !row )
		return;

	cact_match_row_set_must_match( row, gtk_toggle_button_get_active( button ) );

	data = ( MatchListData * ) g_object_get_data( G_OBJECT( row ), "match-list-data" );
	if( data && !data->on_selection_change ){
		sync_filters_to_context( data );
	}
}

static void
on_row_must_not_match_toggled( GtkToggleButton *button, GtkListItem *list_item )
{
	CactMatchRow *row;
	MatchListData *data;

	row = CACT_MATCH_ROW( gtk_list_item_get_item( list_item ));
	if( !row )
		return;

	cact_match_row_set_must_not_match( row, gtk_toggle_button_get_active( button ) );

	data = ( MatchListData * ) g_object_get_data( G_OBJECT( row ), "match-list-data" );
	if( data && !data->on_selection_change ){
		sync_filters_to_context( data );
	}
}

static gint
cact_match_row_compare_filter( gconstpointer a, gconstpointer b, gpointer user_data )
{
	( void ) user_data;
	const CactMatchRow *row_a = CACT_MATCH_ROW( a );
	const CactMatchRow *row_b = CACT_MATCH_ROW( b );

	return( g_strcmp0( row_a->filter, row_b->filter ));
}

static void
on_instance_finalized( MatchListData *data, BaseWindow *window )
{
	static const gchar *thisfn = "cact_match_list_on_instance_finalized";

	g_return_if_fail( data != NULL );

	g_debug( "%s: window=%p, user_data=%p, tab_name=%s",
			thisfn,
			( void * ) window,
			( void * ) data, data->tab_name );

	g_object_set_data( G_OBJECT( window ), data->tab_name, NULL );

	if( data->selection )
		g_object_unref( data->selection );

	g_free( data->tab_name );
	g_free( data->item_header );

	g_free( data );
}

/* ----------------------------------------------------------------------- */
/* List item factory                                                       */
/* ----------------------------------------------------------------------- */

static void
setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, MatchListData *data )
{
	GtkWidget *box;
	GtkWidget *filter_entry;
	GtkWidget *must_match_btn;
	GtkWidget *must_not_match_btn;

	( void ) factory;

	box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	gtk_widget_set_hexpand( box, TRUE );

	filter_entry = gtk_entry_new();
	gtk_widget_set_size_request( filter_entry, 280, -1 );
	gtk_widget_set_hexpand( filter_entry, TRUE );
	gtk_editable_set_editable( GTK_EDITABLE( filter_entry ), data->editable_filter );

	must_match_btn = gtk_check_button_new();
	gtk_widget_set_halign( must_match_btn, GTK_ALIGN_START );
	gtk_widget_set_hexpand( must_match_btn, FALSE );

	must_not_match_btn = gtk_check_button_new();
	gtk_widget_set_halign( must_not_match_btn, GTK_ALIGN_START );
	gtk_widget_set_hexpand( must_not_match_btn, FALSE );

	gtk_box_append( GTK_BOX( box ), filter_entry );
	gtk_box_append( GTK_BOX( box ), must_match_btn );
	gtk_box_append( GTK_BOX( box ), must_not_match_btn );

	gtk_list_item_set_child( list_item, box );
	g_object_set_data_full( G_OBJECT( list_item ), "match-list-filter-entry", filter_entry, NULL );
	g_object_set_data_full( G_OBJECT( list_item ), "match-list-must-match-btn", must_match_btn, NULL );
	g_object_set_data_full( G_OBJECT( list_item ), "match-list-must-not-match-btn", must_not_match_btn, NULL );

	g_signal_connect( filter_entry, "changed", G_CALLBACK( on_row_filter_changed ), list_item );
	g_signal_connect( must_match_btn, "toggled", G_CALLBACK( on_row_must_match_toggled ), list_item );
	g_signal_connect( must_not_match_btn, "toggled", G_CALLBACK( on_row_must_not_match_toggled ), list_item );
}

static void
bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, MatchListData *data )
{
	CactMatchRow *row;
	GtkWidget *box;
	GtkWidget *filter_entry;
	GtkWidget *must_match_btn;
	GtkWidget *must_not_match_btn;

	( void ) factory;

	row = CACT_MATCH_ROW( gtk_list_item_get_item( list_item ));
	if( !row ){
		return;
	}

	box = gtk_list_item_get_child( list_item );
	if( !box ){
		return;
	}

	filter_entry = GTK_WIDGET( g_object_get_data( G_OBJECT( list_item ), "match-list-filter-entry" ));
	must_match_btn = GTK_WIDGET( g_object_get_data( G_OBJECT( list_item ), "match-list-must-match-btn" ));
	must_not_match_btn = GTK_WIDGET( g_object_get_data( G_OBJECT( list_item ), "match-list-must-not-match-btn" ));

	if( !filter_entry || !must_match_btn || !must_not_match_btn ){
		/* fall back: find children directly */
		GtkWidget *first = gtk_widget_get_first_child( box );
		GtkWidget *second = first ? gtk_widget_get_next_sibling( first ) : NULL;
		GtkWidget *third = second ? gtk_widget_get_next_sibling( second ) : NULL;
		filter_entry = first ? first : filter_entry;
		must_match_btn = second ? second : must_match_btn;
		must_not_match_btn = third ? third : must_not_match_btn;
	}

	g_signal_handlers_block_by_func( filter_entry, on_row_filter_changed, list_item );
	g_signal_handlers_block_by_func( must_match_btn, on_row_must_match_toggled, list_item );
	g_signal_handlers_block_by_func( must_not_match_btn, on_row_must_not_match_toggled, list_item );

	gtk_editable_set_text( GTK_EDITABLE( filter_entry ), cact_match_row_get_filter( row ));
	gtk_editable_set_editable( GTK_EDITABLE( filter_entry ), data->editable_filter );
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( must_match_btn ), cact_match_row_get_must_match( row ));
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( must_not_match_btn ), cact_match_row_get_must_not_match( row ));

	/* store the data pointer on the row for use in change handlers */
	g_object_set_data( G_OBJECT( row ), "match-list-data", data );

	g_signal_handlers_unblock_by_func( filter_entry, on_row_filter_changed, list_item );
	g_signal_handlers_unblock_by_func( must_match_btn, on_row_must_match_toggled, list_item );
	g_signal_handlers_unblock_by_func( must_not_match_btn, on_row_must_not_match_toggled, list_item );
}
