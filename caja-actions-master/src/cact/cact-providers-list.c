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

#include <api/na-core-utils.h>
#include <api/na-object-api.h>

#include <core/na-io-provider.h>

#include "cact-application.h"
#include "base-gtk-utils.h"
#include "cact-providers-list.h"

/* ----------------------------------------------------------------------- */
/* CactProvidersRow: a simple GObject holding one provider row's data      */
/* ----------------------------------------------------------------------- */

typedef struct _CactProvidersRow        CactProvidersRow;
typedef struct _CactProvidersRowClass   CactProvidersRowClass;

struct _CactProvidersRow {
	GObject     parent;
	gboolean    readable;
	gboolean    readable_mandatory;
	gboolean    writable;
	gboolean    writable_mandatory;
	gchar      *libelle;
	gchar      *id;
};

struct _CactProvidersRowClass {
	GObjectClass parent_class;
};

G_DEFINE_TYPE( CactProvidersRow, cact_providers_row, G_TYPE_OBJECT )

#define CACT_TYPE_PROVIDERS_ROW             ( cact_providers_row_get_type() )
#define CACT_PROVIDERS_ROW( obj )           ( G_TYPE_CHECK_INSTANCE_CAST( ( obj ), CACT_TYPE_PROVIDERS_ROW, CactProvidersRow ))
#define CACT_IS_PROVIDERS_ROW( obj )        ( G_TYPE_CHECK_INSTANCE_TYPE( ( obj ), CACT_TYPE_PROVIDERS_ROW ))

enum {
	PROP_PROVIDERS_ROW_0,
	PROP_PROVIDERS_ROW_READABLE,
	PROP_PROVIDERS_ROW_READABLE_MANDATORY,
	PROP_PROVIDERS_ROW_WRITABLE,
	PROP_PROVIDERS_ROW_WRITABLE_MANDATORY,
	PROP_PROVIDERS_ROW_LIBELLE,
	PROP_PROVIDERS_ROW_ID,
	N_PROP_PROVIDERS_ROW
};

static GParamSpec *st_providers_row_properties[ N_PROP_PROVIDERS_ROW ];

static void
cact_providers_row_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec )
{
	CactProvidersRow *row = CACT_PROVIDERS_ROW( object );

	switch( property_id ){
		case PROP_PROVIDERS_ROW_READABLE:
			row->readable = g_value_get_boolean( value );
			break;
		case PROP_PROVIDERS_ROW_READABLE_MANDATORY:
			row->readable_mandatory = g_value_get_boolean( value );
			break;
		case PROP_PROVIDERS_ROW_WRITABLE:
			row->writable = g_value_get_boolean( value );
			break;
		case PROP_PROVIDERS_ROW_WRITABLE_MANDATORY:
			row->writable_mandatory = g_value_get_boolean( value );
			break;
		case PROP_PROVIDERS_ROW_LIBELLE:
			g_free( row->libelle );
			row->libelle = g_value_dup_string( value );
			break;
		case PROP_PROVIDERS_ROW_ID:
			g_free( row->id );
			row->id = g_value_dup_string( value );
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
			break;
	}
}

static void
cact_providers_row_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec )
{
	CactProvidersRow *row = CACT_PROVIDERS_ROW( object );

	switch( property_id ){
		case PROP_PROVIDERS_ROW_READABLE:
			g_value_set_boolean( value, row->readable );
			break;
		case PROP_PROVIDERS_ROW_READABLE_MANDATORY:
			g_value_set_boolean( value, row->readable_mandatory );
			break;
		case PROP_PROVIDERS_ROW_WRITABLE:
			g_value_set_boolean( value, row->writable );
			break;
		case PROP_PROVIDERS_ROW_WRITABLE_MANDATORY:
			g_value_set_boolean( value, row->writable_mandatory );
			break;
		case PROP_PROVIDERS_ROW_LIBELLE:
			g_value_set_string( value, row->libelle );
			break;
		case PROP_PROVIDERS_ROW_ID:
			g_value_set_string( value, row->id );
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
			break;
	}
}

static void
cact_providers_row_dispose( GObject *object )
{
	CactProvidersRow *row = CACT_PROVIDERS_ROW( object );

	g_free( row->libelle );
	row->libelle = NULL;
	g_free( row->id );
	row->id = NULL;

	G_OBJECT_CLASS( cact_providers_row_parent_class )->dispose( object );
}

static void
cact_providers_row_class_init( CactProvidersRowClass *klass )
{
	GObjectClass *object_class = G_OBJECT_CLASS( klass );

	object_class->set_property = cact_providers_row_set_property;
	object_class->get_property = cact_providers_row_get_property;
	object_class->dispose = cact_providers_row_dispose;

	st_providers_row_properties[ PROP_PROVIDERS_ROW_READABLE ] =
		g_param_spec_boolean( "readable", "Readable", "Whether the provider is readable",
			FALSE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_providers_row_properties[ PROP_PROVIDERS_ROW_READABLE_MANDATORY ] =
		g_param_spec_boolean( "readable-mandatory", "Readable mandatory", "Whether readable is mandatory",
			FALSE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_providers_row_properties[ PROP_PROVIDERS_ROW_WRITABLE ] =
		g_param_spec_boolean( "writable", "Writable", "Whether the provider is writable",
			FALSE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_providers_row_properties[ PROP_PROVIDERS_ROW_WRITABLE_MANDATORY ] =
		g_param_spec_boolean( "writable-mandatory", "Writable mandatory", "Whether writable is mandatory",
			FALSE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_providers_row_properties[ PROP_PROVIDERS_ROW_LIBELLE ] =
		g_param_spec_string( "libelle", "Libelle", "Provider display name", NULL,
			G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_providers_row_properties[ PROP_PROVIDERS_ROW_ID ] =
		g_param_spec_string( "id", "Id", "Provider id", NULL,
			G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );

	g_object_class_install_properties( object_class, N_PROP_PROVIDERS_ROW, st_providers_row_properties );
}

static void
cact_providers_row_init( CactProvidersRow *row )
{
}

/* forward declarations for accessors
 */
gboolean    cact_providers_row_get_readable( CactProvidersRow *row );
gboolean    cact_providers_row_get_readable_mandatory( CactProvidersRow *row );
gboolean    cact_providers_row_get_writable( CactProvidersRow *row );
gboolean    cact_providers_row_get_writable_mandatory( CactProvidersRow *row );
const gchar *cact_providers_row_get_libelle( CactProvidersRow *row );
const gchar *cact_providers_row_get_id( CactProvidersRow *row );
void        cact_providers_row_set_readable( CactProvidersRow *row, gboolean readable );
void        cact_providers_row_set_writable( CactProvidersRow *row, gboolean writable );

/* ----------------------------------------------------------------------- */
/* ProvidersListData                                                       */
/* ----------------------------------------------------------------------- */

/* data attached to the listview widget on gtk toplevel initialization
 * at this time, only listview is set
 * at base window initialization time, the current window is associated
 */
typedef struct {
	/* set when creating the model (on_initialize_gtk_toplevel)
	 */
	GtkListView           *listview;
	GListStore             *store;
	GtkSingleSelection    *selection;

	/* set when initializing the view (on_initialize_base_window)
	 */
	BaseWindow    *window;
	gboolean       preferences_locked;
	gboolean       editable;
}
	ProvidersListData;

#define PROVIDERS_LIST_DATA				"cact-providers-list-data"
#define PROVIDERS_LIST_LISTVIEW			"cact-providers-list-listview"

static gboolean st_on_selection_change = FALSE;

static void               init_view_setup_providers( GtkListView *listview, BaseWindow *window );
static void               init_view_connect_signals( GtkListView *listview, BaseWindow *window );
static void               init_view_select_first_row( GtkListView *listview );

static void               on_selection_changed( GtkSelectionModel *selection, BaseWindow *window );
static void               on_readable_toggled( GtkToggleButton *button, BaseWindow *window );
static void               on_writable_toggled( GtkToggleButton *button, BaseWindow *window );
static void               on_up_clicked( GtkButton *button, BaseWindow *window );
static void               on_down_clicked( GtkButton *button, BaseWindow *window );

static GtkButton         *get_up_button( BaseWindow *window );
static GtkButton         *get_down_button( BaseWindow *window );
static ProvidersListData *get_providers_list_data( GtkListView *listview );

/* list item factory callbacks
 */
static void     setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, ProvidersListData *data );
static void     bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, ProvidersListData *data );

/**
 * cact_providers_list_create_model:
 * @listview: the #GtkListView.
 *
 * Create the listview model when initially loading the widget from
 * the UI manager.
 */
void
cact_providers_list_create_model( GtkListView *listview )
{
	static const char *thisfn = "cact_providers_list_create_model";
	GListStore *store;
	GtkSingleSelection *selection;
	GtkListItemFactory *factory;
	ProvidersListData *data;

	g_return_if_fail( GTK_IS_LIST_VIEW( listview ));

	g_debug( "%s: listview=%p", thisfn, ( void * ) listview );

	data = get_providers_list_data( listview );

	/* the data store: a flat GListStore of CactProvidersRow objects
	 */
	store = g_list_store_new( CACT_TYPE_PROVIDERS_ROW );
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
 * cact_providers_list_init_view:
 * @window: the parent #BaseWindow which embeds the view.
 * @listview: the #GtkListView.
 *
 * Connects signals at runtime initialization of the widget, and setup
 * current default values.
 */
void
cact_providers_list_init_view( BaseWindow *window, GtkListView *listview )
{
	static const gchar *thisfn = "cact_providers_list_init_view";
	ProvidersListData *data;
	CactApplication *application;
	NAUpdater *updater;

	g_return_if_fail( BASE_IS_WINDOW( window ));
	g_return_if_fail( GTK_IS_LIST_VIEW( listview ));

	g_debug( "%s: listview=%p, window=%p", thisfn, ( void * ) listview, ( void * ) window );

	g_object_set_data( G_OBJECT( window ), PROVIDERS_LIST_LISTVIEW, listview );

	data = get_providers_list_data( listview );
	data->window = window;
	application = CACT_APPLICATION( base_window_get_application( window ));
	updater = cact_application_get_updater( application );
	data->preferences_locked = na_updater_are_preferences_locked( updater );

	init_view_setup_providers( listview, window );
	init_view_connect_signals( listview, window );

	init_view_select_first_row( listview );
}

static void
init_view_setup_providers( GtkListView *listview, BaseWindow *window )
{
	static const gchar *thisfn = "cact_providers_list_init_view_setup_providers";
	CactApplication *application;
	NAUpdater *updater;
	GListStore *store;
	ProvidersListData *data;
	const GList *providers;
	const GList *iter;
	gchar *id, *libelle;
	gboolean readable, readable_mandatory;
	gboolean writable, writable_mandatory;
	NAIOProvider *provider;

	data = get_providers_list_data( listview );
	store = data->store;

	application = CACT_APPLICATION( base_window_get_application( window ));
	updater = cact_application_get_updater( application );
	providers = na_io_provider_get_io_providers_list( NA_PIVOT( updater ));

	for( iter = providers ; iter ; iter = iter->next ){
		provider = NA_IO_PROVIDER( iter->data );
		id = na_io_provider_get_id( provider );
		libelle = na_io_provider_get_name( provider );
		readable = na_io_provider_is_conf_readable( provider, NA_PIVOT( updater ), &readable_mandatory );
		writable = na_io_provider_is_conf_writable( provider, NA_PIVOT( updater ), &writable_mandatory );

		g_debug( "%s: id=%s, readable=%s (mandatory=%s), writable=%s (mandatory=%s)",
				thisfn, id,
				readable ? "True":"False", readable_mandatory ? "True":"False",
				writable ? "True":"False", writable_mandatory ? "True":"False" );

		if( !libelle || !g_utf8_strlen( libelle, -1 )){
			g_free( libelle );

			if( na_io_provider_is_available( provider )){
				/* Translators: default name when the I/O providers doesn't provide one */
				libelle = g_strdup_printf( "<%s: %s>", id, _( "no name" ));

			} else {
				/* Translators: name displayed when the corresponding I/O provider is unavailable at runtime */
				libelle = g_strdup_printf( "<%s: %s>", id, _( "unavailable I/O provider" ));
			}
		}

		CactProvidersRow *row = g_object_new( CACT_TYPE_PROVIDERS_ROW,
				"readable", readable,
				"readable-mandatory", readable_mandatory,
				"writable", writable,
				"writable-mandatory", writable_mandatory,
				"libelle", libelle,
				"id", id,
				NULL );
		g_list_store_append( store, row );
		g_object_unref( row );

		g_free( libelle );
		g_free( id );
	}
}

static void
init_view_connect_signals( GtkListView *listview, BaseWindow *window )
{
	ProvidersListData *data;
	GtkButton *up_button, *down_button;

	data = get_providers_list_data( listview );
	base_window_signal_connect(
			window,
			G_OBJECT( (GtkSelectionModel *) data->selection ),
			"selection-changed",
			G_CALLBACK( on_selection_changed ));

	up_button = get_up_button( window );
	base_window_signal_connect(
			window,
			G_OBJECT( up_button ),
			"clicked",
			G_CALLBACK( on_up_clicked ));

	down_button = get_down_button( window );
	base_window_signal_connect(
			window,
			G_OBJECT( down_button ),
			"clicked",
			G_CALLBACK( on_down_clicked ));
}

static void
init_view_select_first_row( GtkListView *listview )
{
	ProvidersListData *data;

	data = get_providers_list_data( listview );
	if( g_list_model_get_n_items( G_LIST_MODEL( data->store )) > 0 ){
		gtk_single_selection_set_selected( data->selection, 0 );
	}
}

/**
 * cact_providers_list_save:
 * @window: the #BaseWindow which embeds this listview.
 *
 * Save the I/O provider status as a user preference.
 */
void
cact_providers_list_save( BaseWindow *window )
{
	static const gchar *thisfn = "cact_providers_list_save";
	GtkListView *listview;
	ProvidersListData *data;
	GSList *order;
	CactProvidersRow *row;
	guint n, i;

	g_debug( "%s: window=%p", thisfn, ( void * ) window );

	order = NULL;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), PROVIDERS_LIST_LISTVIEW ));
	data = get_providers_list_data( listview );

	n = g_list_model_get_n_items( G_LIST_MODEL( data->store ));
	for( i = 0 ; i < n ; i++ ){
		row = CACT_PROVIDERS_ROW( g_list_model_get_item( G_LIST_MODEL( data->store ), i ));
		if( row ){
			const gchar *id = cact_providers_row_get_id( row );
			gboolean readable = cact_providers_row_get_readable( row );
			gboolean writable = cact_providers_row_get_writable( row );
			gchar *group;

			group = g_strdup_printf( "%s %s", NA_IPREFS_IO_PROVIDER_GROUP, id );
			na_settings_set_boolean_ex( group, NA_IPREFS_IO_PROVIDER_READABLE, readable );
			na_settings_set_boolean_ex( group, NA_IPREFS_IO_PROVIDER_WRITABLE, writable );
			g_free( group );

			order = g_slist_prepend( order, g_strdup( id ));
			g_object_unref( row );
		}
	}

	order = g_slist_reverse( order );
	na_settings_set_string_list( NA_IPREFS_IO_PROVIDERS_WRITE_ORDER, order );

	na_core_utils_slist_free( order );
}

/**
 * cact_providers_list_dispose:
 * @window: the #BaseWindow which embeds this listview.
 *
 * Release the content of the page when we are closing the Preferences dialog.
 */
void
cact_providers_list_dispose( BaseWindow *window )
{
	static const gchar *thisfn = "cact_providers_list_dispose";
	GtkListView *listview;
	ProvidersListData *data;

	g_debug( "%s: window=%p", thisfn, ( void * ) window );

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), PROVIDERS_LIST_LISTVIEW ));
	data = get_providers_list_data( listview );

	gtk_selection_model_unselect_all( (GtkSelectionModel *) data->selection );
	g_list_store_remove_all( data->store );
}

/*
 * may up/down if:
 * - preferences are not locked
 * - i/o providers order is not mandatory
 */
static void
on_selection_changed( GtkSelectionModel *selection, BaseWindow *window )
{
	GtkButton *button;
	GtkListView *listview;
	ProvidersListData *data;
	guint pos;
	gboolean may_up, may_down;
	gboolean order_mandatory;

	g_debug( "cact_providers_list_on_selection_changed: selection=%p, window=%p (%s)",
			( void * ) selection, ( void * ) window, G_OBJECT_TYPE_NAME( window ));

	may_up = FALSE;
	may_down = FALSE;
	/* TODO */
	order_mandatory = FALSE;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), PROVIDERS_LIST_LISTVIEW ));
	data = get_providers_list_data( listview );

	pos = gtk_single_selection_get_selected( GTK_SINGLE_SELECTION( selection ) );

	if( !data->preferences_locked &&
		!order_mandatory &&
		pos != G_MAXUINT ){

		may_up = ( pos > 0 );
		may_down = ( pos < g_list_model_get_n_items( G_LIST_MODEL( data->store )) - 1 );
	}

	button = get_up_button( window );
	gtk_widget_set_sensitive( GTK_WIDGET( button ), may_up );

	button = get_down_button( window );
	gtk_widget_set_sensitive( GTK_WIDGET( button ), may_down );
}

/*
 * may toggle if
 * - preferences are not locked
 * - readable status is not mandatory
 */
static void
on_readable_toggled( GtkToggleButton *button, BaseWindow *window )
{
	static const gchar *thisfn = "cact_providers_list_on_readable_toggled";
	ProvidersListData *data;
	GtkListView *listview;
	CactProvidersRow *row;
	guint pos;
	gboolean state;
	gboolean readable_mandatory;
	const gchar *id;

	if( !st_on_selection_change ){

		listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), PROVIDERS_LIST_LISTVIEW ));
		data = get_providers_list_data( listview );
		pos = gtk_single_selection_get_selected( data->selection );

		if( pos != G_MAXUINT ){
			row = CACT_PROVIDERS_ROW( g_list_model_get_item( G_LIST_MODEL( data->store ), pos ));
			if( row ){
				state = cact_providers_row_get_readable( row );
				id = cact_providers_row_get_id( row );
				readable_mandatory = cact_providers_row_get_readable_mandatory( row );

				g_debug( "%s: id=%s, readable=%s (mandatory=%s)", thisfn, id,
						state ? "True":"False", readable_mandatory ? "True":"False" );

				data = get_providers_list_data( listview );

				if( readable_mandatory || data->preferences_locked ){
					/* toggle back */
					gtk_toggle_button_set_active( button, !gtk_toggle_button_get_active( button ));
				} else {
					cact_providers_row_set_readable( row, !state );
				}

				g_object_unref( row );
			}
		}
	}
}

static void
on_writable_toggled( GtkToggleButton *button, BaseWindow *window )
{
	static const gchar *thisfn = "cact_providers_list_on_writable_toggled";
	ProvidersListData *data;
	GtkListView *listview;
	CactProvidersRow *row;
	guint pos;
	gboolean state;
	gboolean writable_mandatory;
	const gchar *id;

	if( !st_on_selection_change ){

		listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), PROVIDERS_LIST_LISTVIEW ));
		data = get_providers_list_data( listview );
		pos = gtk_single_selection_get_selected( data->selection );

		if( pos != G_MAXUINT ){
			row = CACT_PROVIDERS_ROW( g_list_model_get_item( G_LIST_MODEL( data->store ), pos ));
			if( row ){
				state = cact_providers_row_get_writable( row );
				id = cact_providers_row_get_id( row );
				writable_mandatory = cact_providers_row_get_writable_mandatory( row );

				g_debug( "%s: id=%s, writable=%s (mandatory=%s)", thisfn, id,
						state ? "True":"False", writable_mandatory ? "True":"False" );

				data = get_providers_list_data( listview );

				if( writable_mandatory || data->preferences_locked ){
					/* toggle back */
					gtk_toggle_button_set_active( button, !gtk_toggle_button_get_active( button ));
				} else {
					cact_providers_row_set_writable( row, !state );
				}

				g_object_unref( row );
			}
		}
	}
}

/*
 * may up/down if:
 * - preferences are not locked
 * - i/o providers order is not mandatory
 */
static void
on_up_clicked( GtkButton *button, BaseWindow *window )
{
	GtkListView *listview;
	ProvidersListData *data;
	CactProvidersRow *row;
	guint pos;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), PROVIDERS_LIST_LISTVIEW ));
	data = get_providers_list_data( listview );

	pos = gtk_single_selection_get_selected( data->selection );
	if( pos != G_MAXUINT && pos > 0 ){
		row = CACT_PROVIDERS_ROW( g_list_model_get_item( G_LIST_MODEL( data->store ), pos ));
		if( row ){
			g_list_store_remove( data->store, pos );
			g_list_store_insert( data->store, pos - 1, row );
			g_object_unref( row );
			gtk_single_selection_set_selected( data->selection, pos - 1 );
		}
	}
}

static void
on_down_clicked( GtkButton *button, BaseWindow *window )
{
	GtkListView *listview;
	ProvidersListData *data;
	CactProvidersRow *row;
	guint pos;
	guint n_items;

	listview = GTK_LIST_VIEW( g_object_get_data( G_OBJECT( window ), PROVIDERS_LIST_LISTVIEW ));
	data = get_providers_list_data( listview );

	pos = gtk_single_selection_get_selected( data->selection );
	n_items = g_list_model_get_n_items( G_LIST_MODEL( data->store ));
	if( pos != G_MAXUINT && pos < n_items - 1 ){
		row = CACT_PROVIDERS_ROW( g_list_model_get_item( G_LIST_MODEL( data->store ), pos ));
		if( row ){
			g_list_store_remove( data->store, pos );
			g_list_store_insert( data->store, pos + 1, row );
			g_object_unref( row );
			gtk_single_selection_set_selected( data->selection, pos + 1 );
		}
	}
}

static GtkButton *
get_up_button( BaseWindow *window )
{
	GtkButton *button;

	button = GTK_BUTTON( base_window_get_widget( window, "ProviderButtonUp" ));

	return( button );
}

static GtkButton *
get_down_button( BaseWindow *window )
{
	GtkButton *button;

	button = GTK_BUTTON( base_window_get_widget( window, "ProviderButtonDown" ));

	return( button );
}

static ProvidersListData *
get_providers_list_data( GtkListView *listview )
{
	ProvidersListData *data;

	data = ( ProvidersListData * ) g_object_get_data( G_OBJECT( listview ), PROVIDERS_LIST_DATA );

	if( data == NULL ){
		data = g_new0( ProvidersListData, 1 );
		g_object_set_data( G_OBJECT( listview ), PROVIDERS_LIST_DATA, data );
		data->listview = listview;
	}

	return( data );
}

/* ----------------------------------------------------------------------- */
/* List item factory                                                       */
/* ----------------------------------------------------------------------- */

static void
setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, ProvidersListData *data )
{
	GtkWidget *box;
	GtkWidget *readable_btn;
	GtkWidget *writable_btn;
	GtkWidget *label;

	box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	gtk_widget_set_hexpand( box, TRUE );

	readable_btn = gtk_check_button_new();
	writable_btn = gtk_check_button_new();
	label = gtk_label_new( NULL );
	gtk_label_set_xalign( GTK_LABEL( label ), 0.0 );
	gtk_widget_set_hexpand( label, TRUE );

	gtk_box_append( GTK_BOX( box ), readable_btn );
	gtk_box_append( GTK_BOX( box ), writable_btn );
	gtk_box_append( GTK_BOX( box ), label );

	gtk_list_item_set_child( list_item, box );
	g_object_set_data_full( G_OBJECT( list_item ), "providers-readable-btn", readable_btn, NULL );
	g_object_set_data_full( G_OBJECT( list_item ), "providers-writable-btn", writable_btn, NULL );
	g_object_set_data_full( G_OBJECT( list_item ), "providers-label", label, NULL );
}

static void
bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, ProvidersListData *data )
{
	CactProvidersRow *row;
	GtkWidget *box;
	GtkWidget *readable_btn;
	GtkWidget *writable_btn;
	GtkWidget *label;

	row = CACT_PROVIDERS_ROW( gtk_list_item_get_item( list_item ));
	if( !row ){
		return;
	}

	box = gtk_list_item_get_child( list_item );
	if( !box ){
		g_object_unref( row );
		return;
	}

	readable_btn = GTK_WIDGET( g_object_get_data( G_OBJECT( list_item ), "providers-readable-btn" ));
	writable_btn = GTK_WIDGET( g_object_get_data( G_OBJECT( list_item ), "providers-writable-btn" ));
	label = GTK_WIDGET( g_object_get_data( G_OBJECT( list_item ), "providers-label" ));

	if( !readable_btn || !writable_btn || !label ){
		/* fall back: find children directly */
		GtkWidget *first = gtk_widget_get_first_child( box );
		GtkWidget *second = first ? gtk_widget_get_next_sibling( first ) : NULL;
		GtkWidget *third = second ? gtk_widget_get_next_sibling( second ) : NULL;
		readable_btn = first ? first : readable_btn;
		writable_btn = second ? second : writable_btn;
		label = third ? third : label;
	}

	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( readable_btn ), cact_providers_row_get_readable( row ));
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( writable_btn ), cact_providers_row_get_writable( row ));
	gtk_label_set_text( GTK_LABEL( label ), cact_providers_row_get_libelle( row ));

	/* styling: italic grey if unavailable provider */
	/* (the provider availability is not stored in the row, so we check via the window) */
	(void) data;

	/* sensitivity based on editable state */
	gtk_widget_set_sensitive( readable_btn, data->editable && !cact_providers_row_get_readable_mandatory( row ) && !data->preferences_locked );
	gtk_widget_set_sensitive( writable_btn, data->editable && !cact_providers_row_get_writable_mandatory( row ) && !data->preferences_locked );

	/* connect toggled signals */
	g_signal_connect_swapped( readable_btn, "toggled", G_CALLBACK( on_readable_toggled ), data->window );
	g_signal_connect_swapped( writable_btn, "toggled", G_CALLBACK( on_writable_toggled ), data->window );

	g_object_unref( row );
}

/* ----------------------------------------------------------------------- */
/* CactProvidersRow accessors                                              */
/* ----------------------------------------------------------------------- */

gboolean
cact_providers_row_get_readable( CactProvidersRow *row )
{
	g_return_val_if_fail( CACT_IS_PROVIDERS_ROW( row ), FALSE );
	return( row->readable );
}

gboolean
cact_providers_row_get_readable_mandatory( CactProvidersRow *row )
{
	g_return_val_if_fail( CACT_IS_PROVIDERS_ROW( row ), FALSE );
	return( row->readable_mandatory );
}

gboolean
cact_providers_row_get_writable( CactProvidersRow *row )
{
	g_return_val_if_fail( CACT_IS_PROVIDERS_ROW( row ), FALSE );
	return( row->writable );
}

gboolean
cact_providers_row_get_writable_mandatory( CactProvidersRow *row )
{
	g_return_val_if_fail( CACT_IS_PROVIDERS_ROW( row ), FALSE );
	return( row->writable_mandatory );
}

const gchar *
cact_providers_row_get_libelle( CactProvidersRow *row )
{
	g_return_val_if_fail( CACT_IS_PROVIDERS_ROW( row ), NULL );
	return( row->libelle );
}

const gchar *
cact_providers_row_get_id( CactProvidersRow *row )
{
	g_return_val_if_fail( CACT_IS_PROVIDERS_ROW( row ), NULL );
	return( row->id );
}

void
cact_providers_row_set_readable( CactProvidersRow *row, gboolean readable )
{
	g_return_if_fail( CACT_IS_PROVIDERS_ROW( row ) );
	if( row->readable != readable ){
		row->readable = readable;
		g_object_notify_by_pspec( G_OBJECT( row ), st_providers_row_properties[ PROP_PROVIDERS_ROW_READABLE ] );
	}
}

void
cact_providers_row_set_writable( CactProvidersRow *row, gboolean writable )
{
	g_return_if_fail( CACT_IS_PROVIDERS_ROW( row ) );
	if( row->writable != writable ){
		row->writable = writable;
		g_object_notify_by_pspec( G_OBJECT( row ), st_providers_row_properties[ PROP_PROVIDERS_ROW_WRITABLE ] );
	}
}
