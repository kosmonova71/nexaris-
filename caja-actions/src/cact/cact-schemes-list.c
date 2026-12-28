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
#include <gtk/gtk.h>
#endif

#include <glib/gi18n.h>

#include <api/na-core-utils.h>
#include <api/na-object-api.h>

#include "base-keysyms.h"
#include "cact-application.h"
#include "base-gtk-utils.h"
#include "cact-main-tab.h"
#include "cact-schemes-list.h"

/* ----------------------------------------------------------------------- */
/* CactSchemesRow: a simple GObject holding one scheme row's data          */
/* ----------------------------------------------------------------------- */

typedef struct _CactSchemesRow        CactSchemesRow;
typedef struct _CactSchemesRowClass   CactSchemesRowClass;

struct _CactSchemesRow {
	GObject   parent;
	gchar    *keyword;
	gchar    *description;
	gboolean  already_used;
};

struct _CactSchemesRowClass {
	GObjectClass parent_class;
};

G_DEFINE_TYPE( CactSchemesRow, cact_schemes_row, G_TYPE_OBJECT )

#define CACT_TYPE_SCHEMES_ROW             ( cact_schemes_row_get_type() )
#define CACT_SCHEMES_ROW( obj )           ( G_TYPE_CHECK_INSTANCE_CAST( ( obj ), CACT_TYPE_SCHEMES_ROW, CactSchemesRow ))
#define CACT_IS_SCHEMES_ROW( obj )        ( G_TYPE_CHECK_INSTANCE_TYPE( ( obj ), CACT_TYPE_SCHEMES_ROW ))

enum {
	PROP_SCHEMES_ROW_0,
	PROP_SCHEMES_ROW_KEYWORD,
	PROP_SCHEMES_ROW_DESCRIPTION,
	PROP_SCHEMES_ROW_ALREADY_USED,
	N_PROP_SCHEMES_ROW
};

static GParamSpec *st_schemes_row_properties[ N_PROP_SCHEMES_ROW ];

static void
cact_schemes_row_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec )
{
	CactSchemesRow *row = CACT_SCHEMES_ROW( object );

	switch( property_id ){
		case PROP_SCHEMES_ROW_KEYWORD:
			g_free( row->keyword );
			row->keyword = g_value_dup_string( value );
			break;
		case PROP_SCHEMES_ROW_DESCRIPTION:
			g_free( row->description );
			row->description = g_value_dup_string( value );
			break;
		case PROP_SCHEMES_ROW_ALREADY_USED:
			row->already_used = g_value_get_boolean( value );
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
			break;
	}
}

static void
cact_schemes_row_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec )
{
	CactSchemesRow *row = CACT_SCHEMES_ROW( object );

	switch( property_id ){
		case PROP_SCHEMES_ROW_KEYWORD:
			g_value_set_string( value, row->keyword );
			break;
		case PROP_SCHEMES_ROW_DESCRIPTION:
			g_value_set_string( value, row->description );
			break;
		case PROP_SCHEMES_ROW_ALREADY_USED:
			g_value_set_boolean( value, row->already_used );
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
			break;
	}
}

static void
cact_schemes_row_dispose( GObject *object )
{
	CactSchemesRow *row = CACT_SCHEMES_ROW( object );

	g_free( row->keyword );
	row->keyword = NULL;
	g_free( row->description );
	row->description = NULL;

	G_OBJECT_CLASS( cact_schemes_row_parent_class )->dispose( object );
}

static void
cact_schemes_row_class_init( CactSchemesRowClass *klass )
{
	GObjectClass *object_class = G_OBJECT_CLASS( klass );

	object_class->set_property = cact_schemes_row_set_property;
	object_class->get_property = cact_schemes_row_get_property;
	object_class->dispose = cact_schemes_row_dispose;

	st_schemes_row_properties[ PROP_SCHEMES_ROW_KEYWORD ] =
		g_param_spec_string( "keyword", "Keyword", "Scheme keyword", NULL,
			G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_schemes_row_properties[ PROP_SCHEMES_ROW_DESCRIPTION ] =
		g_param_spec_string( "description", "Description", "Scheme description", NULL,
			G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_schemes_row_properties[ PROP_SCHEMES_ROW_ALREADY_USED ] =
		g_param_spec_boolean( "already-used", "Already used", "Whether the scheme is already used",
			FALSE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );

	g_object_class_install_properties( object_class, N_PROP_SCHEMES_ROW, st_schemes_row_properties );
}

static void
cact_schemes_row_init( CactSchemesRow *row )
{
}

const gchar *cact_schemes_row_get_keyword( CactSchemesRow *row );
const gchar *cact_schemes_row_get_description( CactSchemesRow *row );
gboolean     cact_schemes_row_get_already_used( CactSchemesRow *row );
void         cact_schemes_row_set_already_used( CactSchemesRow *row, gboolean used );

/* ----------------------------------------------------------------------- */
/* SchemesListData                                                         */
/* ----------------------------------------------------------------------- */

/* data attached to the listview widget on initial load
 * at this time, only listview and mode are set
 * on runtime init, the current window is associated to the widget,
 *  and so, indirectly, to this data
 * at this time, window is set
 */
typedef struct {
	/* set when creating the model (on_initialize_gtk_toplevel)
	 */
	GtkListView       *listview;
	GListStore         *store;
	GtkSingleSelection *selection;
	guint              mode;

	/* set when initializing the view (on_initialize_base_window)
	 */
	BaseWindow        *window;
	gboolean           preferences_locked;
	gboolean           editable;
	pf_new_selection_cb pf_on_sel_changed;
	void              *user_data;
}
	SchemesListData;

/* column ordering in the model
 */
enum {
	SCHEMES_KEYWORD_COLUMN = 0,
	SCHEMES_DESC_COLUMN,
	SCHEMES_ALREADY_USED_COLUMN,
	SCHEMES_N_COLUMN
};

#define SCHEMES_LIST_DATA				"cact-schemes-list-data"
#define SCHEMES_LIST_LISTVIEW			"cact-schemes-list-listview"

static void             init_view_setup_defaults( SchemesListData *data );
static GSList          *init_view_get_default_list( SchemesListData *data );
static GSList          *init_view_get_default_default_list( SchemesListData *data );
static void             init_view_connect_signals( SchemesListData *data );
static void             init_view_select_first_row( SchemesListData *data );

static GSList          *get_list_schemes( GtkListView *listview );

static gboolean         on_key_pressed_event( GtkWidget *widget, GdkEvent *event, BaseWindow *window );
static void             on_selection_changed( GtkSelectionModel *selection, BaseWindow *window );
static void             on_add_clicked( GtkButton *button, BaseWindow *window );
static void             on_remove_clicked( GtkButton *button, BaseWindow *window );
static void             on_keyword_changed( GtkEditable *editable, gpointer user_data );
static void             on_desc_changed( GtkEditable *editable, gpointer user_data );

static void             insert_new_row( BaseWindow *window );
static void             delete_row( BaseWindow *window );

static GtkButton       *get_add_button( BaseWindow *window );
static GtkButton       *get_remove_button( BaseWindow *window );
static SchemesListData *get_schemes_list_data( GtkListView *listview );

/* list item factory callbacks
 */
static void     setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, SchemesListData *data );
static void     bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, SchemesListData *data );

/**
 * cact_schemes_list_create_model:
 * @listview: the #GtkListView.
 * @mode: whether we are opening this listview for preferences edition,
 *  or to add a new scheme from the default list.
 *
 * Create the listview model when initially loading the widget from
 * the UI manager.
 * Associates the SchemesListData structure to the widget.
 *
 * The default list of schemes is displayed in two cases:
 * - when adding a scheme to a NAObjectItem (cf. CactISchemesTab)
 *   so the schemes list is opened for selection
 *
 *   we have chosen to not allow default schemes list edition in this mode
 *   because we do not have ok/cancel buttons; the user may start with editing
 *   and does not have any way of cancel it
 *
 * - when editing the default schemes list in Preferences
 *   so each row may be edited
 *   edition is only allowed if preferences are not locked and default schemes
 *   list is not a mandatory pref.
 */
void
cact_schemes_list_create_model( GtkListView *listview, guint mode )
{
	static const char *thisfn = "cact_schemes_list_create_model";
	GListStore *store;
	GtkSingleSelection *selection;
	GtkListItemFactory *factory;
	SchemesListData *data;

	g_return_if_fail( GTK_IS_LIST_VIEW( listview ));
	g_debug( "%s: listview=%p, mode=%d", thisfn, ( void * ) listview, mode );

	data = get_schemes_list_data( listview );
	data->mode = mode;

	/* the data store: a flat GListStore of CactSchemesRow objects
	 */
	store = g_list_store_new( CACT_TYPE_SCHEMES_ROW );
	data->store = store;

	/* single selection (browse mode)
	 */
	selection = gtk_single_selection_new( G_LIST_MODEL( store ));
	data->selection = selection;
	gtk_list_view_set_model( GTK_LIST_VIEW( listview ), (GtkSelectionModel *) selection );
	g_object_unref( store );
	g_object_unref( selection );

	/* create the list item factory for rendering each row
	 */
	factory = gtk_signal_list_item_factory_new();
	g_signal_connect( factory, "setup", G_CALLBACK( setup_list_item ), data );
	g_signal_connect( factory, "bind", G_CALLBACK( bind_list_item ), data );
	gtk_list_view_set_factory( GTK_LIST_VIEW( listview ), GTK_LIST_ITEM_FACTORY( factory ));

	g_debug( "%s: model created", thisfn );
}

/**
 * cact_schemes_list_init_view:
 * @listview: the #GtkListView.
 * @window: the parent #BaseWindow which embeds the view.
 * @pf: a callback function which will be called on selection change.
 * @user_data: user data to be passed to the callback function.
 *
 * Connects signals at runtime initialization of the widget, and displays
 * the current default list of schemes.
 *
 * When mode is for preferences, this is all that is required for runtime
 * initialization.
 *
 * When mode is for add from defaults, i.e. when editing #NAIContext schemes
 * conditions, then #cact_schemes_list_setup_values() must also be called in
 * order to actually setup the already used schemes.
 */
void
cact_schemes_list_init_view( GtkListView *listview, BaseWindow *window, pf_new_selection_cb pf, void *user_data )
{
	static const gchar *thisfn = "cact_schemes_list_init_view";
	SchemesListData *data;
	CactApplication *application;
	NAUpdater *updater;

	g_debug( "%s: listview=%p, window=%p",
			thisfn,
			( void * ) listview,
			( void * ) window );

	g_return_if_fail( BASE_IS_WINDOW( window ));
	g_return_if_fail( GTK_IS_LIST_VIEW( listview ));

	g_object_set_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW, listview );

	data = get_schemes_list_data( listview );
	data->window = window;
	application = CACT_APPLICATION( base_window_get_application( window ));
	updater = cact_application_get_updater( application );
	data->preferences_locked = na_updater_are_preferences_locked( updater );
	data->editable = ( data->mode == SCHEMES_LIST_FOR_PREFERENCES && !data->preferences_locked );
	data->pf_on_sel_changed = pf;
	data->user_data = user_data;

	init_view_setup_defaults( data );
	init_view_connect_signals( data );
}

static void
init_view_setup_defaults( SchemesListData *data )
{
	GListStore *store;
	GSList *schemes, *iter;
	gchar **tokens;

	store = data->store;

	schemes = init_view_get_default_list( data );

	for( iter = schemes ; iter ; iter = iter->next ){

		tokens = g_strsplit(( gchar * ) iter->data, "|", 2 );
		CactSchemesRow *row = g_object_new( CACT_TYPE_SCHEMES_ROW,
				"keyword", tokens[0],
				"description", tokens[1],
				"already-used", FALSE,
				NULL );
		g_list_store_append( store, row );
		g_object_unref( row );
		g_strfreev( tokens );
	}

	na_core_utils_slist_free( schemes );
}

/*
 * return default schemes list
 * the returned list must be released with #na_core_utils_slist_free()
 */
static GSList *
init_view_get_default_list( SchemesListData *data )
{
	GSList *list = NULL;
	gboolean mandatory;

	list = na_settings_get_string_list( NA_IPREFS_SCHEME_DEFAULT_LIST, NULL, &mandatory );
	if( !list ){
		list = init_view_get_default_default_list( data );
	}
	na_core_utils_slist_dump( "default_list", list );

	data->editable &= !mandatory;

	return( list );
}

static GSList *
init_view_get_default_default_list( SchemesListData *data )
{
	GSList *list = NULL;

	/* i18n notes : description of 'file' scheme */
	list = g_slist_append( list, g_strdup_printf( "file|%s", _( "Local files")));
	/* i18n notes : description of 'sftp' scheme */
	list = g_slist_append( list, g_strdup_printf( "sftp|%s", _( "SSH files")));
	/* i18n notes : description of 'smb' scheme */
	list = g_slist_append( list, g_strdup_printf( "smb|%s", _( "Windows files")));
	/* i18n notes : description of 'ftp' scheme */
	list = g_slist_append( list, g_strdup_printf( "ftp|%s", _( "FTP files")));
	/* i18n notes : description of 'dav' scheme */
	list = g_slist_append( list, g_strdup_printf( "dav|%s", _( "WebDAV files")));

	return( list );
}

static void
init_view_connect_signals( SchemesListData *data )
{
	GtkSingleSelection *selection;
	GtkButton *add_button, *remove_button;

	selection = data->selection;
	base_window_signal_connect(
			data->window,
			G_OBJECT( selection ),
			"selection-changed",
			G_CALLBACK( on_selection_changed ));

	add_button = get_add_button( data->window );
	gtk_widget_set_sensitive( GTK_WIDGET( add_button ), data->editable );
	if( data->editable ){
		base_window_signal_connect(
				data->window,
				G_OBJECT( add_button ),
				"clicked",
				G_CALLBACK( on_add_clicked ));
	}

	remove_button = get_remove_button( data->window );
	gtk_widget_set_sensitive( GTK_WIDGET( remove_button ), data->editable );
	if( data->editable ){
		base_window_signal_connect(
				data->window,
				G_OBJECT( remove_button ),
				"clicked",
				G_CALLBACK( on_remove_clicked ));
	}

	if( data->editable ){
		base_window_signal_connect(
				data->window,
				G_OBJECT( data->listview ),
				"key-press-event",
				G_CALLBACK( on_key_pressed_event ));
	}
}

static void
init_view_select_first_row( SchemesListData *data )
{
	if( g_list_model_get_n_items( G_LIST_MODEL( data->store )) > 0 ){
		gtk_single_selection_set_selected( data->selection, 0 );
	}
}

/**
 * cact_schemes_list_setup_values:
 * @window: the #BaseWindow which embeds this listview.
 * @schemes: a #GSList of already used schemes.
 *
 * Set the used schemes for the current #NAIContext.
 */
void
cact_schemes_list_setup_values( BaseWindow *window, GSList *schemes )
{
	GtkListView *listview;
	SchemesListData *data;
	GListStore *store;
	CactSchemesRow *row;
	guint n, i;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW ));
	data = get_schemes_list_data( listview );
	store = data->store;

	n = g_list_model_get_n_items( G_LIST_MODEL( store ));
	for( i = 0 ; i < n ; i++ ){
		row = CACT_SCHEMES_ROW( g_list_model_get_item( G_LIST_MODEL( store ), i ));
		if( row ){
			const gchar *keyword = cact_schemes_row_get_keyword( row );
			if( na_core_utils_slist_find_negated( schemes, keyword )){
				cact_schemes_row_set_already_used( row, TRUE );
				g_object_set( G_OBJECT( row ), "description", g_strdup_printf( _( "%s (already used)"), cact_schemes_row_get_description( row )), NULL );
			}
			g_object_unref( row );
		}
	}
}

/**
 * cact_schemes_list_show_all:
 * @window: the #BaseWindow which embeds this listview.
 *
 * Update visibility of widgets after all widgets are showed.
 */
void
cact_schemes_list_show_all( BaseWindow *window )
{
	GtkListView *listview;
	SchemesListData *data;
	GtkButton *button;

	g_return_if_fail( BASE_IS_WINDOW( window ));

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW ));
	data = get_schemes_list_data( listview );

	button = get_add_button( window );
	gtk_widget_set_visible( GTK_WIDGET( button ), data->mode == SCHEMES_LIST_FOR_PREFERENCES );

	button = get_remove_button( window );
	gtk_widget_set_visible( GTK_WIDGET( button ), data->mode == SCHEMES_LIST_FOR_PREFERENCES );

	init_view_select_first_row( data );
}

/**
 * cact_schemes_list_get_current_scheme:
 * @window: the #BaseWindow which embeds this listview.
 *
 * Returns: the currently selected scheme, if any, as a newly allocated
 * string which should be g_free() by the caller.
 */
gchar *
cact_schemes_list_get_current_scheme( BaseWindow *window )
{
	GtkListView *listview;
	SchemesListData *data;
	gchar *keyword = NULL;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW ));
	data = get_schemes_list_data( listview );

	if( gtk_single_selection_get_selected( data->selection ) != G_MAXUINT ){
		guint pos = gtk_single_selection_get_selected( data->selection );
		CactSchemesRow *row = CACT_SCHEMES_ROW( g_list_model_get_item( G_LIST_MODEL( data->store ), pos ));
		if( row ){
			keyword = g_strdup( cact_schemes_row_get_keyword( row ));
			g_object_unref( row );
		}
	}

	return( keyword );
}

/**
 * cact_schemes_list_save_defaults:
 * @window: the #BaseWindow which embeds this listview.
 *
 * Save the list of schemes as a NexarisConf preference.
 *
 * Default schemes are saved under a 'schemes' key as a list of strings,
 * where each string is of the form 'keyword|description'.
 */
void
cact_schemes_list_save_defaults( BaseWindow *window )
{
	GtkListView *listview;
	GSList *schemes;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW ));
	schemes = get_list_schemes( listview );

	na_settings_set_string_list( NA_IPREFS_SCHEME_DEFAULT_LIST, schemes );

	na_core_utils_slist_free( schemes );
}

static GSList *
get_list_schemes( GtkListView *listview )
{
	SchemesListData *data;
	GSList *list = NULL;
	CactSchemesRow *row;
	guint n, i;

	data = get_schemes_list_data( listview );
	n = g_list_model_get_n_items( G_LIST_MODEL( data->store ));

	for( i = 0 ; i < n ; i++ ){
		row = CACT_SCHEMES_ROW( g_list_model_get_item( G_LIST_MODEL( data->store ), i ));
		if( row ){
			const gchar *keyword = cact_schemes_row_get_keyword( row );
			const gchar *description = cact_schemes_row_get_description( row );
			gchar *scheme = g_strdup_printf( "%s|%s", keyword, description );
			list = g_slist_prepend( list, scheme );
			g_object_unref( row );
		}
	}

	return( list );
}

/**
 * cact_schemes_list_dispose:
 * @window: the #BaseWindow which embeds this listview.
 */
void
cact_schemes_list_dispose( BaseWindow *window )
{
	static const gchar *thisfn = "cact_schemes_list_dispose";
	GtkListView *listview;
	SchemesListData *data;

	g_debug( "%s: window=%p", thisfn, ( void * ) window );

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW ));
	data = get_schemes_list_data( listview );

	gtk_selection_model_unselect_all( (GtkSelectionModel *) data->selection );
	g_list_store_remove_all( data->store );
}

static gboolean
on_key_pressed_event( GtkWidget *widget, GdkEvent *event, BaseWindow *window )
{
	gboolean stop;

	stop = FALSE;

	if( gdk_key_event_get_keyval( event ) == CACT_KEY_F2 ){
		/* inline edit: focused entry already handles editing */
		stop = TRUE;
	}

	if( gdk_key_event_get_keyval( event ) == CACT_KEY_Insert || gdk_key_event_get_keyval( event ) == CACT_KEY_KP_Insert ){
		insert_new_row( window );
		stop = TRUE;
	}

	if( gdk_key_event_get_keyval( event ) == CACT_KEY_Delete || gdk_key_event_get_keyval( event ) == CACT_KEY_KP_Delete ){
		delete_row( window );
		stop = TRUE;
	}

	return( stop );
}

static void
on_selection_changed( GtkSelectionModel *selection, BaseWindow *window )
{
	GtkButton *button;
	GtkListView *listview;
	SchemesListData *data;
	CactSchemesRow *row;
	guint pos;
	gchar *keyword;
	gboolean used;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW ));
	data = ( SchemesListData * ) g_object_get_data( G_OBJECT( listview ), SCHEMES_LIST_DATA );

	button = get_remove_button( window );
	pos = gtk_single_selection_get_selected( GTK_SINGLE_SELECTION( selection ) );
	gtk_widget_set_sensitive( GTK_WIDGET( button ),
			data->editable && pos != G_MAXUINT );

	if( data->pf_on_sel_changed ){
		keyword = NULL;
		used = FALSE;

		if( pos != G_MAXUINT ){
			row = CACT_SCHEMES_ROW( g_list_model_get_item( G_LIST_MODEL( data->store ), pos ));
			if( row ){
				keyword = g_strdup( cact_schemes_row_get_keyword( row ));
				used = cact_schemes_row_get_already_used( row );
				g_object_unref( row );
			}
		}

		data->pf_on_sel_changed( keyword, used, data->user_data );

		g_free( keyword );
	}
}

static void
on_add_clicked( GtkButton *button, BaseWindow *window )
{
	insert_new_row( window );
}

static void
on_remove_clicked( GtkButton *button, BaseWindow *window )
{
	delete_row( window );
}

static void
on_keyword_changed( GtkEditable *editable, gpointer user_data )
{
	/* handled in bind_list_item via entry->row mapping */
}

static void
on_desc_changed( GtkEditable *editable, gpointer user_data )
{
	/* handled in bind_list_item via entry->row mapping */
}

static void
insert_new_row( BaseWindow *window )
{
	GtkListView *listview;
	SchemesListData *data;
	CactSchemesRow *row;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW ));
	data = get_schemes_list_data( listview );

	row = g_object_new( CACT_TYPE_SCHEMES_ROW,
			"keyword", _( "new-scheme" ),
			"description", _( "New scheme description" ),
			"already-used", FALSE,
			NULL );
	g_list_store_insert( data->store, 0, row );
	g_object_unref( row );
}

static void
delete_row( BaseWindow *window )
{
	GtkListView *listview;
	SchemesListData *data;
	guint pos;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), SCHEMES_LIST_LISTVIEW ));
	data = get_schemes_list_data( listview );

	pos = gtk_single_selection_get_selected( data->selection );
	if( pos != G_MAXUINT ){
		g_list_store_remove( data->store, pos );

		/* move selection to next row or previous
		 */
		if( g_list_model_get_n_items( G_LIST_MODEL( data->store )) > 0 ){
			guint n = g_list_model_get_n_items( G_LIST_MODEL( data->store ));
			guint new_pos = ( pos < n ) ? pos : n - 1;
			gtk_single_selection_set_selected( data->selection, new_pos );
		}
	}
}

static GtkButton *
get_add_button( BaseWindow *window )
{
	GtkButton *button;

	button = GTK_BUTTON( base_window_get_widget( window, "AddSchemeButton" ));

	return( button );
}

static GtkButton *
get_remove_button( BaseWindow *window )
{
	GtkButton *button;

	button = GTK_BUTTON( base_window_get_widget( window, "RemoveSchemeButton" ));

	return( button );
}

static SchemesListData *
get_schemes_list_data( GtkListView *listview )
{
	SchemesListData *data;

	data = ( SchemesListData * ) g_object_get_data( G_OBJECT( listview ), SCHEMES_LIST_DATA );

	if( data == NULL ){
		data = g_new0( SchemesListData, 1 );
		g_object_set_data( G_OBJECT( listview ), SCHEMES_LIST_DATA, data );
		data->listview = listview;
	}

	return( data );
}

/* ----------------------------------------------------------------------- */
/* List item factory                                                       */
/* ----------------------------------------------------------------------- */

static void
setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, SchemesListData *data )
{
	GtkWidget *box;
	GtkWidget *keyword_entry;
	GtkWidget *desc_entry;

	box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	gtk_widget_set_hexpand( box, TRUE );

	keyword_entry = gtk_entry_new();
	gtk_widget_set_size_request( keyword_entry, 20 * 8, -1 );
	gtk_widget_set_hexpand( keyword_entry, TRUE );

	desc_entry = gtk_entry_new();
	gtk_widget_set_size_request( desc_entry, 40 * 8, -1 );
	gtk_widget_set_hexpand( desc_entry, TRUE );

	gtk_box_append( GTK_BOX( box ), keyword_entry );
	gtk_box_append( GTK_BOX( box ), desc_entry );

	gtk_list_item_set_child( list_item, box );
	g_object_set_data_full( G_OBJECT( list_item ), "schemes-keyword-entry", keyword_entry, NULL );
	g_object_set_data_full( G_OBJECT( list_item ), "schemes-desc-entry", desc_entry, NULL );
}

static void
bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, SchemesListData *data )
{
	CactSchemesRow *row;
	GtkWidget *box;
	GtkWidget *keyword_entry;
	GtkWidget *desc_entry;
	gboolean editable;

	row = CACT_SCHEMES_ROW( gtk_list_item_get_item( list_item ));
	if( !row ){
		return;
	}

	box = gtk_list_item_get_child( list_item );
	if( !box ){
		g_object_unref( row );
		return;
	}

	keyword_entry = gtk_widget_get_first_child( box );
	desc_entry = gtk_widget_get_next_sibling( keyword_entry );

	editable = data->editable;

	gtk_editable_set_text( GTK_EDITABLE( keyword_entry ), cact_schemes_row_get_keyword( row ));
	gtk_editable_set_text( GTK_EDITABLE( desc_entry ), cact_schemes_row_get_description( row ));
	gtk_editable_set_editable( GTK_EDITABLE( keyword_entry ), editable );
	gtk_editable_set_editable( GTK_EDITABLE( desc_entry ), editable );

	/* styling: italic if already used */
	if( cact_schemes_row_get_already_used( row )){
		gtk_widget_add_css_class( keyword_entry, "cact-scheme-used" );
		gtk_widget_add_css_class( desc_entry, "cact-scheme-used" );
	} else {
		gtk_widget_remove_css_class( keyword_entry, "cact-scheme-used" );
		gtk_widget_remove_css_class( desc_entry, "cact-scheme-used" );
	}

	/* greyed out if preferences locked */
	if( data->preferences_locked ){
		gtk_widget_add_css_class( keyword_entry, "cact-scheme-locked" );
		gtk_widget_add_css_class( desc_entry, "cact-scheme-locked" );
	} else {
		gtk_widget_remove_css_class( keyword_entry, "cact-scheme-locked" );
		gtk_widget_remove_css_class( desc_entry, "cact-scheme-locked" );
	}

	/* connect changed signals to update the row data */
	g_signal_connect_swapped( keyword_entry, "changed", G_CALLBACK( on_keyword_changed ), row );
	g_signal_connect_swapped( desc_entry, "changed", G_CALLBACK( on_desc_changed ), row );

	g_object_unref( row );
}

/* ----------------------------------------------------------------------- */
/* CactSchemesRow accessors                                                */
/* ----------------------------------------------------------------------- */

const gchar *
cact_schemes_row_get_keyword( CactSchemesRow *row )
{
	g_return_val_if_fail( CACT_IS_SCHEMES_ROW( row ), NULL );
	return( row->keyword );
}

const gchar *
cact_schemes_row_get_description( CactSchemesRow *row )
{
	g_return_val_if_fail( CACT_IS_SCHEMES_ROW( row ), NULL );
	return( row->description );
}

gboolean
cact_schemes_row_get_already_used( CactSchemesRow *row )
{
	g_return_val_if_fail( CACT_IS_SCHEMES_ROW( row ), FALSE );
	return( row->already_used );
}

void
cact_schemes_row_set_already_used( CactSchemesRow *row, gboolean used )
{
	g_return_if_fail( CACT_IS_SCHEMES_ROW( row ) );
	if( row->already_used != used ){
		row->already_used = used;
		g_object_notify_by_pspec( G_OBJECT( row ), st_schemes_row_properties[ PROP_SCHEMES_ROW_ALREADY_USED ] );
	}
}
