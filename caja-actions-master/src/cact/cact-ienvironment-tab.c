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
#include <gio/gio.h>
#include <gio/gliststore.h>
#include <stdlib.h>
#include <string.h>

#include <api/na-core-utils.h>
#include <api/na-object-api.h>

#include <core/na-desktop-environment.h>
#include <core/na-settings.h>

#include "base-gtk-utils.h"
#include "cact-main-tab.h"
#include "cact-ienvironment-tab.h"

/* private interface data
 */
struct _CactIEnvironmentTabInterfacePrivate {
	void *empty;						/* so that gcc -pedantic is happy */
};

/* i18n notes: selection count symbol, respectively 'less than', 'equal to' and 'greater than' */
typedef struct {
	gchar *sign;
	gchar *label;
}
	SelectionCountStruct;

static SelectionCountStruct st_counts[] = {
		{ "<", N_( "(strictly lesser than)" ) },
		{ "=", N_( "(equal to)" ) },
		{ ">", N_( "(strictly greater than)" ) },
		{ NULL }
};

/* column ordering in the OnlyShowIn/NotShowIn listview
 */
enum {
	ENV_BOOL_COLUMN = 0,
	ENV_LABEL_COLUMN,
	ENV_KEYWORD_COLUMN
};

/* Pseudo-property, set against the instance
 */
typedef struct {
	gboolean on_selection_change;
	GListStore         *desktop_store;
	GtkSingleSelection *desktop_selection;
	GtkListItemFactory *desktop_factory;
	GtkStringList      *count_model;
}
	IEnvironData;

#define DESKTOP_ROW_TYPE ( desktop_row_get_type())
#define DESKTOP_ROW(object) ( G_TYPE_CHECK_INSTANCE_CAST(( object ), DESKTOP_ROW_TYPE, DesktopRow ))

typedef struct {
	GObject parent_instance;
	gboolean active;
	gchar   *label;
	gchar   *keyword;
}
	DesktopRow;

typedef struct {
	GObjectClass parent_class;
}
	DesktopRowClass;

enum {
	DESKTOP_ROW_ACTIVE,
	DESKTOP_ROW_LABEL,
	DESKTOP_ROW_KEYWORD,
	DESKTOP_ROW_N_PROPS
};

static GParamSpec  *desktop_row_props[ DESKTOP_ROW_N_PROPS ];
static GObjectClass *desktop_row_parent_class = NULL;

static GType desktop_row_get_type( void );

static void     desktop_row_instance_init( GTypeInstance *instance, gpointer data );
static void     desktop_row_class_init( DesktopRowClass *klass );
static void     desktop_row_finalize( GObject *object );

static DesktopRow *
desktop_row_new( gboolean active, const gchar *label, const gchar *keyword )
{
	DesktopRow *row;

	row = g_object_new( DESKTOP_ROW_TYPE, NULL );
	g_object_set( row,
			"active",  active,
			"label",   label,
			"keyword", keyword,
			NULL );

	return row;
}

static GType
desktop_row_get_type( void )
{
	static GType type = 0;

	if( G_UNLIKELY( type == 0 )){
		static const GTypeInfo info = {
			sizeof( DesktopRowClass ),
			NULL,
			NULL,
			( GClassInitFunc ) desktop_row_class_init,
			NULL,
			NULL,
			sizeof( DesktopRow ),
			0,
			desktop_row_instance_init
		};

		type = g_type_register_static( G_TYPE_OBJECT, "DesktopRow", &info, 0 );
	}

	return( type );
}

static void
desktop_row_class_init( DesktopRowClass *klass )
{
	GObjectClass *object_class = G_OBJECT_CLASS( klass );

	desktop_row_parent_class = G_OBJECT_CLASS( g_type_class_peek_parent( klass ));

	object_class->finalize    = desktop_row_finalize;

	desktop_row_props[ DESKTOP_ROW_ACTIVE ] = g_param_spec_boolean(
			"active", "Active", "Whether the desktop is selected",
			FALSE, G_PARAM_READWRITE );
	desktop_row_props[ DESKTOP_ROW_LABEL ] = g_param_spec_string(
			"label", "Label", "Display label",
			NULL, G_PARAM_READWRITE );
	desktop_row_props[ DESKTOP_ROW_KEYWORD ] = g_param_spec_string(
			"keyword", "Keyword", "Desktop keyword",
			NULL, G_PARAM_READWRITE );

	g_object_class_install_properties( object_class, DESKTOP_ROW_N_PROPS, desktop_row_props );
}

static void
desktop_row_instance_init( GTypeInstance *instance, gpointer data )
{
	DesktopRow *row = DESKTOP_ROW( G_OBJECT( instance ) );

	row->active  = FALSE;
	row->label   = NULL;
	row->keyword = NULL;
}

static void
desktop_row_finalize( GObject *object )
{
	DesktopRow *row = DESKTOP_ROW( object );

	g_free( row->label );
	g_free( row->keyword );

	if( G_OBJECT_CLASS( desktop_row_parent_class )->finalize ){
		G_OBJECT_CLASS( desktop_row_parent_class )->finalize( object );
	}
}

#define IENVIRON_TAB_PROP_DATA				"cact-ienviron-tab-data"

static guint st_initializations = 0;		/* interface initialization count */

static GType         register_type( void );
static void          interface_base_init( CactIEnvironmentTabInterface *klass );
static void          interface_base_finalize( CactIEnvironmentTabInterface *klass );

static void          on_base_initialize_gtk( CactIEnvironmentTab *instance, GtkWindow *toplevel, gpointer user_data );
static void          on_base_initialize_window( CactIEnvironmentTab *instance, gpointer user_data );

static void          on_main_selection_changed( CactIEnvironmentTab *instance, GList *selected_items, gpointer user_data );

static void          on_selcount_ope_changed( GtkDropDown *combo, CactIEnvironmentTab *instance );
static void          on_selcount_int_changed( GtkEntry *entry, CactIEnvironmentTab *instance );
static void          on_selection_count_changed( CactIEnvironmentTab *instance );
static void          on_show_always_toggled( GtkToggleButton *togglebutton, CactIEnvironmentTab *instance );
static void          on_only_show_toggled( GtkToggleButton *togglebutton, CactIEnvironmentTab *instance );
static void          on_do_not_show_toggled( GtkToggleButton *togglebutton, CactIEnvironmentTab *instance );
static void          on_desktop_toggled( GtkCheckButton *check, gpointer user_data );
static void          on_try_exec_changed( GtkEntry *entry, CactIEnvironmentTab *instance );
static void          on_try_exec_browse( GtkButton *button, CactIEnvironmentTab *instance );
static void          on_show_if_registered_changed( GtkEntry *entry, CactIEnvironmentTab *instance );
static void          on_show_if_true_changed( GtkEntry *entry, CactIEnvironmentTab *instance );
static void          on_show_if_running_changed( GtkEntry *entry, CactIEnvironmentTab *instance );
static void          on_show_if_running_browse( GtkButton *button, CactIEnvironmentTab *instance );

static void          init_selection_count_dropdown( CactIEnvironmentTab *instance );
static gchar        *get_selection_count_selection( CactIEnvironmentTab *instance );
static void          set_selection_count_selection( CactIEnvironmentTab *instance, const gchar *ope, const gchar *uint );
static void          dispose_selection_count_dropdown( CactIEnvironmentTab *instance );

static void          init_desktop_listview( CactIEnvironmentTab *instance );
static void          apply_desktop_listview( CactIEnvironmentTab *instance, GSList *show );
static void          dispose_desktop_listview( CactIEnvironmentTab *instance );

static void          setup_desktop_row( GtkListItemFactory *factory, GtkListItem *list_item, CactIEnvironmentTab *instance );
static void          bind_desktop_row( GtkListItemFactory *factory, GtkListItem *list_item, CactIEnvironmentTab *instance );

static IEnvironData *get_ienviron_data( CactIEnvironmentTab *instance );
static void          on_instance_finalized( gpointer user_data, CactIEnvironmentTab *instance );

GType
cact_ienvironment_tab_get_type( void )
{
	static GType iface_type = 0;

	if( !iface_type ){
		iface_type = register_type();
	}

	return( iface_type );
}

static GType
register_type( void )
{
	static const gchar *thisfn = "cact_ienvironment_tab_register_type";
	GType type;

	static const GTypeInfo info = {
		sizeof( CactIEnvironmentTabInterface ),
		( GBaseInitFunc ) interface_base_init,
		( GBaseFinalizeFunc ) interface_base_finalize,
		NULL,
		NULL,
		NULL,
		0,
		0,
		NULL
	};

	g_debug( "%s", thisfn );

	type = g_type_register_static( G_TYPE_INTERFACE, "CactIEnvironmentTab", &info, 0 );

	g_type_interface_add_prerequisite( type, BASE_TYPE_WINDOW );

	return( type );
}

static void
interface_base_init( CactIEnvironmentTabInterface *klass )
{
	static const gchar *thisfn = "cact_ienvironment_tab_interface_base_init";

	if( !st_initializations ){

		g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

		klass->private = g_new0( CactIEnvironmentTabInterfacePrivate, 1 );
	}

	st_initializations += 1;
}

static void
interface_base_finalize( CactIEnvironmentTabInterface *klass )
{
	static const gchar *thisfn = "cact_ienvironment_tab_interface_base_finalize";

	st_initializations -= 1;

	if( !st_initializations ){

		g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

		g_free( klass->private );
	}
}

/**
 * cact_ienvironment_tab_init:
 * @instance: this #CactIEnvironmentTab instance.
 *
 * Initialize the interface
 * Connect to #BaseWindow signals
 */
void
cact_ienvironment_tab_init( CactIEnvironmentTab *instance )
{
	static const gchar *thisfn = "cact_ienvironment_tab_init";
	IEnvironData *data;

	g_return_if_fail( CACT_IS_IENVIRONMENT_TAB( instance ));

	g_debug( "%s: instance=%p (%s)",
			thisfn,
			( void * ) instance, G_OBJECT_TYPE_NAME( instance ));

	base_window_signal_connect(
			BASE_WINDOW( instance ),
			G_OBJECT( instance ),
			BASE_SIGNAL_INITIALIZE_GTK,
			G_CALLBACK( on_base_initialize_gtk ));

	base_window_signal_connect(
			BASE_WINDOW( instance ),
			G_OBJECT( instance ),
			BASE_SIGNAL_INITIALIZE_WINDOW,
			G_CALLBACK( on_base_initialize_window ));

	cact_main_tab_init( CACT_MAIN_WINDOW( instance ), TAB_ENVIRONMENT );

	data = get_ienviron_data( instance );
	data->on_selection_change = FALSE;

	g_object_weak_ref( G_OBJECT( instance ), ( GWeakNotify ) on_instance_finalized, NULL );
}

/*
 * on_base_initialize_gtk:
 * @window: this #CactIEnvironmentTab instance.
 *
 * Initializes the tab widget at initial load.
 */
static void
on_base_initialize_gtk( CactIEnvironmentTab *instance, GtkWindow *toplevel, void *user_data )
{
	static const gchar *thisfn = "cact_ienvironment_tab_on_base_initialize_gtk";

	g_return_if_fail( CACT_IS_IENVIRONMENT_TAB( instance ));

	g_debug( "%s: instance=%p (%s), toplevel=%p, user_data=%p",
			thisfn,
			( void * ) instance, G_OBJECT_TYPE_NAME( instance ),
			( void * ) toplevel,
			( void * ) user_data );

	init_selection_count_dropdown( instance );
	init_desktop_listview( instance );
}

/*
 * on_base_initialize_window:
 * @window: this #CactIEnvironmentTab instance.
 *
 * Initializes the tab widget at each time the widget will be displayed.
 * Connect signals and setup runtime values.
 */
static void
on_base_initialize_window( CactIEnvironmentTab *instance, void *user_data )
{
	static const gchar *thisfn = "cact_ienvironment_tab_on_base_initialize_window";

	g_return_if_fail( CACT_IS_IENVIRONMENT_TAB( instance ));

	g_debug( "%s: instance=%p (%s), user_data=%p",
			thisfn,
			( void * ) instance, G_OBJECT_TYPE_NAME( instance ),
			( void * ) user_data );

	base_window_signal_connect(
			BASE_WINDOW( instance ),
			G_OBJECT( instance ),
			MAIN_SIGNAL_SELECTION_CHANGED,
			G_CALLBACK( on_main_selection_changed ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"SelectionCountSigneCombobox",
			"changed",
			G_CALLBACK( on_selcount_ope_changed ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"SelectionCountNumberEntry",
			"changed",
			G_CALLBACK( on_selcount_int_changed ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"ShowAlwaysButton",
			"toggled",
			G_CALLBACK( on_show_always_toggled ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"OnlyShowButton",
			"toggled",
			G_CALLBACK( on_only_show_toggled ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"DoNotShowButton",
			"toggled",
			G_CALLBACK( on_do_not_show_toggled ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"TryExecEntry",
			"changed",
			G_CALLBACK( on_try_exec_changed ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"TryExecButton",
			"clicked",
			G_CALLBACK( on_try_exec_browse ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"ShowIfRegisteredEntry",
			"changed",
			G_CALLBACK( on_show_if_registered_changed ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"ShowIfTrueEntry",
			"changed",
			G_CALLBACK( on_show_if_true_changed ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"ShowIfRunningEntry",
			"changed",
			G_CALLBACK( on_show_if_running_changed ));

	base_window_signal_connect_by_name(
			BASE_WINDOW( instance ),
			"ShowIfRunningButton",
			"clicked",
			G_CALLBACK( on_show_if_running_browse ));
}

static void
on_main_selection_changed( CactIEnvironmentTab *instance, GList *selected_items, gpointer user_data )
{
	static const gchar *thisfn = "cact_ienvironment_tab_on_main_selection_changed";
	NAIContext *context;
	gboolean editable;
	gboolean enable_tab;
	gchar *sel_count, *selcount_ope, *selcount_int;
	GtkWidget *combo, *entry, *listview;
	GtkWidget *always_button, *show_button, *notshow_button;
	GtkWidget *browse_button;
	GSList *desktops;
	gchar *text;
	IEnvironData *data;

	g_return_if_fail( CACT_IS_IENVIRONMENT_TAB( instance ));

	g_debug( "%s: instance=%p (%s), selected_items=%p (count=%d)",
			thisfn,
			( void * ) instance, G_OBJECT_TYPE_NAME( instance ),
			( void * ) selected_items, g_list_length( selected_items ));

	g_object_get( G_OBJECT( instance ),
			MAIN_PROP_CONTEXT, &context, MAIN_PROP_EDITABLE, &editable,
			NULL );

	enable_tab = ( context != NULL );
	cact_main_tab_enable_page( CACT_MAIN_WINDOW( instance ), TAB_ENVIRONMENT, enable_tab );

	data = get_ienviron_data( instance );
	data->on_selection_change = TRUE;

	/* selection count
	 */
	sel_count = context ? na_object_get_selection_count( context ) : g_strdup( "" );
	na_core_utils_selcount_get_ope_int( sel_count, &selcount_ope, &selcount_int );
	set_selection_count_selection( instance, selcount_ope, selcount_int );
	g_free( selcount_int );
	g_free( selcount_ope );
	g_free( sel_count );

	combo = base_window_get_widget( BASE_WINDOW( instance ), "SelectionCountSigneCombobox" );
	base_gtk_utils_set_editable( G_OBJECT( combo ), editable );

	entry = base_window_get_widget( BASE_WINDOW( instance ), "SelectionCountNumberEntry" );
	base_gtk_utils_set_editable( G_OBJECT( entry ), editable );

	/* desktop environment
	 */
	always_button = base_window_get_widget( BASE_WINDOW( instance ), "ShowAlwaysButton" );
	show_button = base_window_get_widget( BASE_WINDOW( instance ), "OnlyShowButton" );
	notshow_button = base_window_get_widget( BASE_WINDOW( instance ), "DoNotShowButton" );

	desktops = context ? na_object_get_only_show_in( context ) : NULL;
	listview = base_window_get_widget( BASE_WINDOW( instance ), "EnvironmentsDesktopTreeView" );
	gtk_check_button_set_inconsistent( GTK_CHECK_BUTTON( always_button ), context == NULL );

	if( desktops && g_slist_length( desktops )){
		base_gtk_utils_radio_set_initial_state(
				GTK_CHECK_BUTTON( show_button ),
				G_CALLBACK( on_only_show_toggled ), instance, editable, ( context != NULL ));
		gtk_widget_set_sensitive( GTK_WIDGET( listview ), TRUE );

	} else {
		desktops = context ? na_object_get_not_show_in( context ) : NULL;

		if( desktops && g_slist_length( desktops )){
			base_gtk_utils_radio_set_initial_state(
					GTK_CHECK_BUTTON( notshow_button ),
					G_CALLBACK( on_do_not_show_toggled ), instance, editable, ( context != NULL ));
			gtk_widget_set_sensitive( GTK_WIDGET( listview ), TRUE );

		} else {
			base_gtk_utils_radio_set_initial_state(
					GTK_CHECK_BUTTON( always_button ),
					G_CALLBACK( on_show_always_toggled ), instance, editable, ( context != NULL ));
			gtk_widget_set_sensitive( GTK_WIDGET( listview ), FALSE );
			desktops = NULL;
		}
	}

	apply_desktop_listview( instance, desktops );

	/* execution environment
	 */
	entry = base_window_get_widget( BASE_WINDOW( instance ), "TryExecEntry" );
	text = context ? na_object_get_try_exec( context ) : g_strdup( "" );
	text = text && strlen( text ) ? text : g_strdup( "" );
	gtk_editable_set_text( GTK_EDITABLE( entry ), text );
	g_free( text );
	base_gtk_utils_set_editable( G_OBJECT( entry ), editable );

	browse_button = base_window_get_widget( BASE_WINDOW( instance ), "TryExecButton" );
	base_gtk_utils_set_editable( G_OBJECT( browse_button ), editable );

	entry = base_window_get_widget( BASE_WINDOW( instance ), "ShowIfRegisteredEntry" );
	text = context ? na_object_get_show_if_registered( context ) : g_strdup( "" );
	text = text && strlen( text ) ? text : g_strdup( "" );
	gtk_editable_set_text( GTK_EDITABLE( entry ), text );
	g_free( text );
	base_gtk_utils_set_editable( G_OBJECT( entry ), editable );

	entry = base_window_get_widget( BASE_WINDOW( instance ), "ShowIfTrueEntry" );
	text = context ? na_object_get_show_if_true( context ) : g_strdup( "" );
	text = text && strlen( text ) ? text : g_strdup( "" );
	gtk_editable_set_text( GTK_EDITABLE( entry ), text );
	g_free( text );
	base_gtk_utils_set_editable( G_OBJECT( entry ), editable );

	entry = base_window_get_widget( BASE_WINDOW( instance ), "ShowIfRunningEntry" );
	text = context ? na_object_get_show_if_running( context ) : g_strdup( "" );
	text = text && strlen( text ) ? text : g_strdup( "" );
	gtk_editable_set_text( GTK_EDITABLE( entry ), text );
	g_free( text );
	base_gtk_utils_set_editable( G_OBJECT( entry ), editable );

	browse_button = base_window_get_widget( BASE_WINDOW( instance ), "ShowIfRunningButton" );
	base_gtk_utils_set_editable( G_OBJECT( browse_button ), editable );

	data->on_selection_change = FALSE;
}

static void
on_selcount_ope_changed( GtkDropDown *combo, CactIEnvironmentTab *instance )
{
	on_selection_count_changed( instance );
}

static void
on_selcount_int_changed( GtkEntry *entry, CactIEnvironmentTab *instance )
{
	on_selection_count_changed( instance );
}

static void
on_selection_count_changed( CactIEnvironmentTab *instance )
{
	NAIContext *context;
	gchar *selcount;
	IEnvironData *data;

	data = get_ienviron_data( instance );

	if( !data->on_selection_change ){
		g_object_get( G_OBJECT( instance ), MAIN_PROP_CONTEXT, &context, NULL );

		if( context ){
			selcount = get_selection_count_selection( instance );
			na_object_set_selection_count( context, selcount );
			g_free( selcount );

			g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
		}
	}
}

/*
 * the behavior coded here as one main drawback:
 * - user will usually try to go through the radio buttons (always show,
 *   only show in, not show in) just to see what are their effects
 * - but each time we toggle one of these buttons, the list of desktop is raz :(
 *
 * this behavior is inherent because we have to save each modification in the
 * context as soon as this modification is made in the UI, so that user do not
 * have to save each modification before going to another tab/context/item
 *
 * as far as I know, this case is the only which has this drawback...
 */
static void
on_show_always_toggled( GtkToggleButton *toggle_button, CactIEnvironmentTab *instance )
{
	static const gchar *thisfn = "cact_ienvironment_tab_on_show_always_toggled";
	NAIContext *context;
	gboolean editable;
	gboolean active;
	GtkWidget *listview;

	g_return_if_fail( CACT_IS_IENVIRONMENT_TAB( instance ));

	g_debug( "%s: toggle_button=%p (active=%s), instance=%p",
			thisfn,
			( void * ) toggle_button, gtk_toggle_button_get_active( toggle_button ) ? "True":"False",
			( void * ) instance );

	g_object_get( G_OBJECT( instance ),
			MAIN_PROP_CONTEXT, &context, MAIN_PROP_EDITABLE, &editable,
			NULL );

	if( context ){
		active = gtk_toggle_button_get_active( toggle_button );

		if( editable ){
			listview = base_window_get_widget( BASE_WINDOW( instance ), "EnvironmentsDesktopTreeView" );
			gtk_widget_set_sensitive( GTK_WIDGET( listview ), !active );

			if( active ){
				apply_desktop_listview( instance, NULL );
				na_object_set_only_show_in( context, NULL );
				na_object_set_not_show_in( context, NULL );
				g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
			}

		} else {
			base_gtk_utils_radio_reset_initial_state(
					GTK_CHECK_BUTTON( toggle_button ), G_CALLBACK( on_show_always_toggled ));
		}
	}
}

static void
on_only_show_toggled( GtkToggleButton *toggle_button, CactIEnvironmentTab *instance )
{
	static const gchar *thisfn = "cact_ienvironment_tab_on_only_show_toggled";
	NAIContext *context;
	gboolean editable;
	gboolean active;
	GSList *show;

	g_debug( "%s: toggle_button=%p (active=%s), instance=%p",
			thisfn,
			( void * ) toggle_button, gtk_toggle_button_get_active( toggle_button ) ? "True":"False",
			( void * ) instance );

	g_object_get( G_OBJECT( instance ),
			MAIN_PROP_CONTEXT, &context, MAIN_PROP_EDITABLE, &editable,
			NULL );

	if( context ){
		active = gtk_toggle_button_get_active( toggle_button );

		if( editable ){
			if( active ){
				show = na_object_get_only_show_in( context );
				apply_desktop_listview( instance, show );
			} else {
				na_object_set_only_show_in( context, NULL );
				g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
			}

		} else {
			base_gtk_utils_radio_reset_initial_state(
					GTK_CHECK_BUTTON( toggle_button ), G_CALLBACK( on_only_show_toggled ));
		}
	}
}

static void
on_do_not_show_toggled( GtkToggleButton *toggle_button, CactIEnvironmentTab *instance )
{
	static const gchar *thisfn = "cact_ienvironment_tab_on_do_not_show_toggled";
	NAIContext *context;
	gboolean editable;
	gboolean active;
	GSList *show;

	g_debug( "%s: toggle_button=%p (active=%s), instance=%p",
			thisfn,
			( void * ) toggle_button, gtk_toggle_button_get_active( toggle_button ) ? "True":"False",
			( void * ) instance );

	g_object_get( G_OBJECT( instance ),
			MAIN_PROP_CONTEXT, &context, MAIN_PROP_EDITABLE, &editable,
			NULL );

	if( context ){
		active = gtk_toggle_button_get_active( toggle_button );

		if( editable ){
			if( active ){
				show = na_object_get_not_show_in( context );
				apply_desktop_listview( instance, show );
			} else {
				na_object_set_not_show_in( context, NULL );
				g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
			}

		} else {
			base_gtk_utils_radio_reset_initial_state(
					GTK_CHECK_BUTTON( toggle_button ), G_CALLBACK( on_do_not_show_toggled ));
		}
	}
}

static void
on_desktop_toggled( GtkCheckButton *check, gpointer user_data )
{
	static const gchar *thisfn = "cact_ienvironment_tab_on_desktop_toggled";
	NAIContext *context;
	CactIEnvironmentTab *instance;
	GtkListItem *list_item;
	DesktopRow *row;
	GtkWidget *show_button;
	gboolean editable;
	gboolean active;
	IEnvironData *data;

	list_item = GTK_LIST_ITEM( user_data );
	row = DESKTOP_ROW( gtk_list_item_get_item( list_item ));
	if( !row )
		return;

	instance = CACT_IENVIRONMENT_TAB( g_object_get_data( G_OBJECT( list_item ), "cact-ienvironment-instance" ));
	if( !instance )
		return;

	data = get_ienviron_data( instance );

	g_debug( "%s: check=%p, keyword=%s, active=%s, instance=%p",
			thisfn,
			( void * ) check,
			row->keyword,
			gtk_check_button_get_active( check ) ? "True":"False",
			( void * ) instance );

	if( data->on_selection_change )
		return;

	g_object_get( G_OBJECT( instance ),
			MAIN_PROP_CONTEXT, &context, MAIN_PROP_EDITABLE, &editable,
			NULL );

	if( !context )
		return;

	if( !editable ){
		g_signal_handlers_block_by_func( G_OBJECT( check ), on_desktop_toggled, user_data );
		gtk_check_button_set_active( check, row->active );
		g_signal_handlers_unblock_by_func( G_OBJECT( check ), on_desktop_toggled, user_data );
		return;
	}

	active = gtk_check_button_get_active( check );
	if( active == row->active )
		return;

	g_object_set( G_OBJECT( row ), "active", active, NULL );

	show_button = base_window_get_widget( BASE_WINDOW( instance ), "OnlyShowButton" );
	if( gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( show_button ))){
		na_object_set_only_desktop( context, row->keyword, active );
	} else {
		na_object_set_not_desktop( context, row->keyword, active );
	}

	g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
}

static void
on_try_exec_changed( GtkEntry *entry, CactIEnvironmentTab *instance )
{
	NAIContext *context;
	const gchar *text;

	g_object_get( G_OBJECT( instance ), MAIN_PROP_CONTEXT, &context, NULL );

	if( context ){
		text = gtk_editable_get_text( GTK_EDITABLE( entry ) );
		na_object_set_try_exec( context, text );
		g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
	}
}

static void
on_try_exec_browse( GtkButton *button, CactIEnvironmentTab *instance )
{
	GtkWidget *entry;

	entry = base_window_get_widget( BASE_WINDOW( instance ), "TryExecEntry" );

	base_gtk_utils_select_file(
			BASE_WINDOW( instance ),
			_( "Choosing an executable" ), NA_IPREFS_TRY_EXEC_WSP,
			entry, NA_IPREFS_TRY_EXEC_URI );
}

static void
on_show_if_registered_changed( GtkEntry *entry, CactIEnvironmentTab *instance )
{
	NAIContext *context;
	const gchar *text;

	g_object_get( G_OBJECT( instance ), MAIN_PROP_CONTEXT, &context, NULL );

	if( context ){
		text = gtk_editable_get_text( GTK_EDITABLE( entry ) );
		na_object_set_show_if_registered( context, text );
		g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
	}
}

static void
on_show_if_true_changed( GtkEntry *entry, CactIEnvironmentTab *instance )
{
	NAIContext *context;
	const gchar *text;

	g_object_get( G_OBJECT( instance ), MAIN_PROP_CONTEXT, &context, NULL );

	if( context ){
		text = gtk_editable_get_text( GTK_EDITABLE( entry ) );
		na_object_set_show_if_true( context, text );
		g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
	}
}

static void
on_show_if_running_changed( GtkEntry *entry, CactIEnvironmentTab *instance )
{
	NAIContext *context;
	const gchar *text;

	g_object_get( G_OBJECT( instance ), MAIN_PROP_CONTEXT, &context, NULL );

	if( context ){
		text = gtk_editable_get_text( GTK_EDITABLE( entry ) );
		na_object_set_show_if_running( context, text );
		g_signal_emit_by_name( G_OBJECT( instance ), TAB_UPDATABLE_SIGNAL_ITEM_UPDATED, context, 0 );
	}
}

static void
on_show_if_running_browse( GtkButton *button, CactIEnvironmentTab *instance )
{
	GtkWidget *entry;

	entry = base_window_get_widget( BASE_WINDOW( instance ), "ShowIfRunningEntry" );

	base_gtk_utils_select_file(
			BASE_WINDOW( instance ),
			_( "Choosing an executable" ), NA_IPREFS_SHOW_IF_RUNNING_WSP,
			entry, NA_IPREFS_SHOW_IF_RUNNING_URI );
}

static void
init_selection_count_dropdown( CactIEnvironmentTab *instance )
{
	GtkDropDown *combo;
	GtkStringList *model;
	guint i;

	g_return_if_fail( CACT_IS_IENVIRONMENT_TAB( instance ));

	combo = GTK_DROP_DOWN( base_window_get_widget( BASE_WINDOW( instance ), "SelectionCountSigneCombobox" ));

	model = gtk_string_list_new( NULL );
	for( i = 0 ; st_counts[i].sign ; i++ ){
		gchar *text = g_strdup_printf( "%s %s", st_counts[i].sign, gettext( st_counts[i].label ));
		gtk_string_list_append( model, text );
	}

	gtk_drop_down_set_model( combo, G_LIST_MODEL( model ));
	gtk_drop_down_set_selected( combo, 0 );

	get_ienviron_data( instance )->count_model = model;
}

static gchar *
get_selection_count_selection( CactIEnvironmentTab *instance )
{
	GtkDropDown *combo;
	GtkEntry *entry;
	guint index;
	gchar *uints, *selcount;
	guint uinti;

	combo = GTK_DROP_DOWN( base_window_get_widget( BASE_WINDOW( instance ), "SelectionCountSigneCombobox" ));
	index = gtk_drop_down_get_selected( combo );
	if( index == GTK_INVALID_LIST_POSITION ){
		return( NULL );
	}

	entry = GTK_ENTRY( base_window_get_widget( BASE_WINDOW( instance ), "SelectionCountNumberEntry" ));
	uinti = abs( atoi( gtk_editable_get_text( GTK_EDITABLE( entry ) )));
	uints = g_strdup_printf( "%d", uinti );
	gtk_editable_set_text( GTK_EDITABLE( entry ), uints );
	g_free( uints );

	selcount = g_strdup_printf( "%s%u", st_counts[index].sign, uinti );

	return( selcount );
}

static void
set_selection_count_selection( CactIEnvironmentTab *instance, const gchar *ope, const gchar *uint )
{
	GtkDropDown *combo;
	GtkEntry *entry;
	gint i, index;

	combo = GTK_DROP_DOWN( base_window_get_widget( BASE_WINDOW( instance ), "SelectionCountSigneCombobox" ));

	index = -1;
	for( i=0 ; st_counts[i].sign && index==-1 ; ++i ){
		if( !strcmp( st_counts[i].sign, ope )){
			index = i;
		}
	}
	gtk_drop_down_set_selected( combo, index == -1 ? GTK_INVALID_LIST_POSITION : (guint) index );

	entry = GTK_ENTRY( base_window_get_widget( BASE_WINDOW( instance ), "SelectionCountNumberEntry" ));
	gtk_editable_set_text( GTK_EDITABLE( entry ), uint );
}

static void
dispose_selection_count_dropdown( CactIEnvironmentTab *instance )
{
	IEnvironData *data = get_ienviron_data( instance );

	g_clear_object( &data->count_model );
}

static void
setup_desktop_row( GtkListItemFactory *factory, GtkListItem *list_item, CactIEnvironmentTab *instance )
{
	GtkWidget *box;
	GtkWidget *check;
	GtkWidget *label;

	box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	check = gtk_check_button_new();
	label = gtk_label_new( NULL );
	gtk_label_set_xalign( GTK_LABEL( label ), 0.0 );

	gtk_box_append( GTK_BOX( box ), check );
	gtk_box_append( GTK_BOX( box ), label );

	gtk_list_item_set_child( list_item, box );
	g_object_set_data( G_OBJECT( list_item ), "cact-ienvironment-instance", instance );

	g_signal_connect( check, "toggled", G_CALLBACK( on_desktop_toggled ), list_item );
}

static void
bind_desktop_row( GtkListItemFactory *factory, GtkListItem *list_item, CactIEnvironmentTab *instance )
{
	DesktopRow *row;
	GtkWidget *box;
	GtkWidget *check;
	GtkWidget *label;

	row = DESKTOP_ROW( gtk_list_item_get_item( list_item ));
	if( !row )
		return;

	box = gtk_list_item_get_child( list_item );
	check = gtk_widget_get_first_child( box );
	label = gtk_widget_get_next_sibling( check );

	gtk_check_button_set_active( GTK_CHECK_BUTTON( check ), row->active );
	gtk_label_set_text( GTK_LABEL( label ), row->label );
}

static void
init_desktop_listview( CactIEnvironmentTab *instance )
{
	GtkWidget *widget;
	GtkListView *listview;
	GListStore *store;
	GtkSingleSelection *selection;
	GtkListItemFactory *factory;
	IEnvironData *data;
	const NADesktopEnv *desktops;
	guint i;

	g_return_if_fail( CACT_IS_IENVIRONMENT_TAB( instance ));

	widget = base_window_get_widget( BASE_WINDOW( instance ), "EnvironmentsDesktopTreeView" );
	g_return_if_fail( GTK_IS_LIST_VIEW( widget ));

	listview = GTK_LIST_VIEW( widget );
	data = get_ienviron_data( instance );

	store = g_list_store_new( DESKTOP_ROW_TYPE );
	selection = gtk_single_selection_new( G_LIST_MODEL( store ));
	factory = gtk_signal_list_item_factory_new();
	g_signal_connect( factory, "setup", G_CALLBACK( setup_desktop_row ), instance );
	g_signal_connect( factory, "bind", G_CALLBACK( bind_desktop_row ), instance );

	gtk_list_view_set_model( listview, GTK_SELECTION_MODEL( selection ));
	gtk_list_view_set_factory( listview, GTK_LIST_ITEM_FACTORY( factory ));

	data->desktop_store = store;
	data->desktop_selection = selection;
	data->desktop_factory = factory;

	desktops = na_desktop_environment_get_known_list();
	for( i = 0 ; desktops[i].id ; ++i ){
		DesktopRow *row;

		row = desktop_row_new( FALSE, gettext( desktops[i].label ), desktops[i].id );
		g_list_store_append( store, row );
	}

	if( g_list_model_get_n_items( G_LIST_MODEL( store )) > 0 )
		gtk_single_selection_set_selected( selection, 0 );
}

static void
apply_desktop_listview( CactIEnvironmentTab *instance, GSList *show )
{
	IEnvironData *data = get_ienviron_data( instance );
	const NADesktopEnv *desktops = na_desktop_environment_get_known_list();
	GSList *ic;
	guint i;

	if( !data->desktop_store )
		return;

	g_list_store_remove_all( data->desktop_store );

	for( i = 0 ; desktops[i].id ; ++i ){
		gboolean found = FALSE;
		DesktopRow *row;

		for( ic = show ; ic ; ic = ic->next ){
			if( !strcmp( ic->data, desktops[i].id )){
				found = TRUE;
				break;
			}
		}

		row = desktop_row_new( found, gettext( desktops[i].label ), desktops[i].id );
		g_list_store_append( data->desktop_store, row );
	}

	if( g_list_model_get_n_items( G_LIST_MODEL( data->desktop_store )) > 0 )
		gtk_single_selection_set_selected( data->desktop_selection, 0 );
}

static void
dispose_desktop_listview( CactIEnvironmentTab *instance )
{
	IEnvironData *data = get_ienviron_data( instance );

	g_clear_object( &data->desktop_factory );
	g_clear_object( &data->desktop_selection );
	g_clear_object( &data->desktop_store );
}

static IEnvironData *
get_ienviron_data( CactIEnvironmentTab *instance )
{
	IEnvironData *data;

	data = ( IEnvironData * ) g_object_get_data( G_OBJECT( instance ), IENVIRON_TAB_PROP_DATA );

	if( !data ){
		data = g_new0( IEnvironData, 1 );
		g_object_set_data( G_OBJECT( instance ), IENVIRON_TAB_PROP_DATA, data );
	}

	return( data );
}

static void
on_instance_finalized( gpointer user_data, CactIEnvironmentTab *instance )
{
	static const gchar *thisfn = "cact_ienvironment_tab_on_instance_finalized";
	IEnvironData *data;

	g_debug( "%s: instance=%p, user_data=%p", thisfn, ( void * ) instance, ( void * ) user_data );

	data = get_ienviron_data( instance );
	data->on_selection_change = TRUE;
	dispose_selection_count_dropdown( instance );
	dispose_desktop_listview( instance );

	g_free( data );
}
