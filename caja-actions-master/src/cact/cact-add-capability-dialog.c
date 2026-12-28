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
#include <gdk/gdk.h>
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>

#include <api/na-core-utils.h>

#include <core/na-settings.h>

#include "cact-add-capability-dialog.h"

/* private class data
 */
struct _CactAddCapabilityDialogClassPrivate {
	void *empty;						/* so that gcc -pedantic is happy */
};

/* private instance data
 */
struct _CactAddCapabilityDialogPrivate {
	gboolean             dispose_has_run;
	GSList              *already_used;
	gchar               *capability;
	GListStore          *store;
	GtkSingleSelection  *selection;
};

/* column ordering in the model
 */
enum {
	CAPABILITY_KEYWORD_COLUMN = 0,
	CAPABILITY_DESC_COLUMN,
	CAPABILITY_ALREADY_USED_COLUMN,
	CAPABILITY_N_COLUMN
};

typedef struct {
	gchar *keyword;
	gchar *desc;
}
	CapabilityTextStruct;

static CapabilityTextStruct st_caps[] = {
		{ "Owner",      N_( "User is the owner of the item" ) },
		{ "Readable",   N_( "Item is readable by the user" ) },
		{ "Writable",   N_( "Item is writable by the user" ) },
		{ "Executable", N_( "Item is executable by the user" ) },
		{ "Local",      N_( "Item is local" ) },
		{ NULL },
};

static const gchar  *st_xmlui_filename = PKGUIDIR "/cact-add-capability.ui";
static const gchar  *st_toplevel_name  = "AddCapabilityDialog";
static const gchar  *st_wsp_name       = NA_IPREFS_CAPABILITY_ADD_CAPABILITY_WSP;

static GObjectClass *st_parent_class   = NULL;

/* ----------------------------------------------------------------------- */
/* CactCapabilityRow: a simple GObject holding one capability row's data   */
/* ----------------------------------------------------------------------- */

typedef struct _CactCapabilityRow        CactCapabilityRow;
typedef struct _CactCapabilityRowClass   CactCapabilityRowClass;

struct _CactCapabilityRow {
	GObject   parent;
	gchar    *keyword;
	gchar    *desc;
	gboolean  already_used;
};

struct _CactCapabilityRowClass {
	GObjectClass parent_class;
};

G_DEFINE_TYPE( CactCapabilityRow, cact_capability_row, G_TYPE_OBJECT )

#define CACT_TYPE_CAPABILITY_ROW             ( cact_capability_row_get_type() )
#define CACT_CAPABILITY_ROW( obj )           ( G_TYPE_CHECK_INSTANCE_CAST( ( obj ), CACT_TYPE_CAPABILITY_ROW, CactCapabilityRow ))
#define CACT_IS_CAPABILITY_ROW( obj )        ( G_TYPE_CHECK_INSTANCE_TYPE( ( obj ), CACT_TYPE_CAPABILITY_ROW ))

const gchar *cact_capability_row_get_keyword( CactCapabilityRow *row );
const gchar *cact_capability_row_get_desc( CactCapabilityRow *row );
gboolean     cact_capability_row_get_already_used( CactCapabilityRow *row );
void         cact_capability_row_set_already_used( CactCapabilityRow *row, gboolean used );

static GType    register_type( void );
static void     class_init( CactAddCapabilityDialogClass *klass );
static void     instance_init( GTypeInstance *instance, gpointer klass );
static void     instance_constructed( GObject *dialog );
static void     instance_dispose( GObject *dialog );
static void     instance_finalize( GObject *dialog );

static void     on_base_initialize_gtk( CactAddCapabilityDialog *editor, GtkDialog *toplevel, gpointer user_data );
static void     on_base_initialize_window( CactAddCapabilityDialog *editor, gpointer user_data );
static void     on_base_show_widgets( CactAddCapabilityDialog *editor, gpointer user_data );
static gboolean on_button_press_event( GtkWidget *widget, gpointer event, CactAddCapabilityDialog *editor );
static void     on_cancel_clicked( GtkButton *button, CactAddCapabilityDialog *editor );
static void     on_ok_clicked( GtkButton *button, CactAddCapabilityDialog *editor );
static void     on_selection_changed( GtkSelectionModel *selection, BaseWindow *window );
static void     setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, CactAddCapabilityDialog *dialog );
static void     bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, CactAddCapabilityDialog *dialog );
static void     send_ok( CactAddCapabilityDialog *dialog );
static void     on_dialog_ok( BaseDialog *dialog );

GType
cact_add_capability_dialog_get_type( void )
{
	static GType dialog_type = 0;

	if( !dialog_type ){
		dialog_type = register_type();
	}

	return( dialog_type );
}

static GType
register_type( void )
{
	static const gchar *thisfn = "cact_add_capability_dialog_register_type";
	GType type;

	static GTypeInfo info = {
		sizeof( CactAddCapabilityDialogClass ),
		( GBaseInitFunc ) NULL,
		( GBaseFinalizeFunc ) NULL,
		( GClassInitFunc ) class_init,
		NULL,
		NULL,
		sizeof( CactAddCapabilityDialog ),
		0,
		( GInstanceInitFunc ) instance_init
	};

	g_debug( "%s", thisfn );

	type = g_type_register_static( BASE_TYPE_DIALOG, "CactAddCapabilityDialog", &info, 0 );

	return( type );
}

static void
class_init( CactAddCapabilityDialogClass *klass )
{
	static const gchar *thisfn = "cact_add_capability_dialog_class_init";
	GObjectClass *object_class;
	BaseDialogClass *dialog_class;

	g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

	st_parent_class = g_type_class_peek_parent( klass );

	object_class = G_OBJECT_CLASS( klass );
	object_class->constructed = instance_constructed;
	object_class->dispose = instance_dispose;
	object_class->finalize = instance_finalize;

	klass->private = g_new0( CactAddCapabilityDialogClassPrivate, 1 );

	dialog_class = BASE_DIALOG_CLASS( klass );
	dialog_class->ok = on_dialog_ok;
}

static void
instance_init( GTypeInstance *instance, gpointer klass )
{
	static const gchar *thisfn = "cact_add_capability_dialog_instance_init";
	CactAddCapabilityDialog *self;

	g_return_if_fail( CACT_IS_ADD_CAPABILITY_DIALOG( instance ));

	g_debug( "%s: instance=%p, klass=%p", thisfn, ( void * ) instance, ( void * ) klass );

	self = CACT_ADD_CAPABILITY_DIALOG( instance );

	self->private = g_new0( CactAddCapabilityDialogPrivate, 1 );

	self->private->dispose_has_run = FALSE;
	self->private->capability = NULL;
}

static void
instance_constructed( GObject *dialog )
{
	static const gchar *thisfn = "cact_add_capability_dialog_instance_constructed";
	CactAddCapabilityDialogPrivate *priv;

	g_return_if_fail( CACT_IS_ADD_CAPABILITY_DIALOG( dialog ));

	priv = CACT_ADD_CAPABILITY_DIALOG( dialog )->private;

	if( !priv->dispose_has_run ){

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->constructed ){
			G_OBJECT_CLASS( st_parent_class )->constructed( dialog );
		}

		g_debug( "%s: dialog=%p (%s)", thisfn, ( void * ) dialog, G_OBJECT_TYPE_NAME( dialog ));

		base_window_signal_connect(
				BASE_WINDOW( dialog ),
				G_OBJECT( dialog ),
				BASE_SIGNAL_INITIALIZE_GTK,
				G_CALLBACK( on_base_initialize_gtk ));

		base_window_signal_connect(
				BASE_WINDOW( dialog ),
				G_OBJECT( dialog ),
				BASE_SIGNAL_INITIALIZE_WINDOW,
				G_CALLBACK( on_base_initialize_window ));

		base_window_signal_connect(
				BASE_WINDOW( dialog ),
				G_OBJECT( dialog ),
				BASE_SIGNAL_SHOW_WIDGETS,
				G_CALLBACK( on_base_show_widgets ));
	}
}

static void
instance_dispose( GObject *dialog )
{
	static const gchar *thisfn = "cact_add_capability_dialog_instance_dispose";
	CactAddCapabilityDialog *self;

	g_return_if_fail( CACT_IS_ADD_CAPABILITY_DIALOG( dialog ));

	self = CACT_ADD_CAPABILITY_DIALOG( dialog );

	if( !self->private->dispose_has_run ){
		g_debug( "%s: dialog=%p (%s)", thisfn, ( void * ) dialog, G_OBJECT_TYPE_NAME( dialog ));

		self->private->dispose_has_run = TRUE;

		/* GTK4: no GtkTreeView/GtkListStore to clear;
		 * the GListStore and GtkListView manage their own lifetime
		 */

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->dispose ){
			G_OBJECT_CLASS( st_parent_class )->dispose( dialog );
		}
	}
}

static void
instance_finalize( GObject *dialog )
{
	static const gchar *thisfn = "cact_add_capability_dialog_instance_finalize";
	CactAddCapabilityDialog *self;

	g_return_if_fail( CACT_IS_ADD_CAPABILITY_DIALOG( dialog ));

	g_debug( "%s: dialog=%p (%s)", thisfn, ( void * ) dialog, G_OBJECT_TYPE_NAME( dialog ));

	self = CACT_ADD_CAPABILITY_DIALOG( dialog );

	na_core_utils_slist_free( self->private->already_used );
	g_free( self->private->capability );

	g_free( self->private );

	/* chain call to parent class */
	if( G_OBJECT_CLASS( st_parent_class )->finalize ){
		G_OBJECT_CLASS( st_parent_class )->finalize( dialog );
	}
}

/**
 * cact_add_capability_dialog_run:
 * @parent: the BaseWindow parent of this dialog
 *  (usually the CactMainWindow).
 * @capabilities: list of already used capabilities.
 *
 * Initializes and runs the dialog.
 *
 * Returns: the selected capability, as a newly allocated string which should
 * be g_free() by the caller, or NULL.
 */
gchar *
cact_add_capability_dialog_run( BaseWindow *parent, GSList *capabilities )
{
	static const gchar *thisfn = "cact_add_capability_dialog_run";
	CactAddCapabilityDialog *dialog;
	gchar *capability;

	g_debug( "%s: parent=%p", thisfn, ( void * ) parent );

	g_return_val_if_fail( BASE_IS_WINDOW( parent ), NULL );

	dialog = g_object_new( CACT_TYPE_ADD_CAPABILITY_DIALOG,
					BASE_PROP_PARENT,         parent,
					BASE_PROP_XMLUI_FILENAME, st_xmlui_filename,
					BASE_PROP_TOPLEVEL_NAME,  st_toplevel_name,
					BASE_PROP_WSP_NAME,       st_wsp_name,
					NULL );

	dialog->private->already_used = na_core_utils_slist_duplicate( capabilities );
	capability = NULL;

	if( base_window_run( BASE_WINDOW( dialog )) == GTK_RESPONSE_OK ){
		capability = g_strdup( dialog->private->capability );
	}

	g_object_unref( dialog );

	return( capability );
}

static void
on_base_initialize_gtk( CactAddCapabilityDialog *dialog, GtkDialog *toplevel, gpointer user_data )
{
	static const gchar *thisfn = "cact_add_capability_dialog_on_base_initialize_gtk";
	GtkListView *listview;
	GListStore *store;
	GtkSingleSelection *selection;
	GtkListItemFactory *factory;

	g_return_if_fail( CACT_IS_ADD_CAPABILITY_DIALOG( dialog ));

	if( !dialog->private->dispose_has_run ){

		g_debug( "%s: dialog=%p, toplevel=%p, user_data=%p",
				thisfn, ( void * ) dialog, ( void * ) toplevel, ( void * ) user_data );

		listview = GTK_LIST_VIEW( base_window_get_widget( BASE_WINDOW( dialog ), "CapabilitiesTreeView" ));

		/* the data store: a flat GListStore of CactCapabilityRow objects
		 */
		store = g_list_store_new( CACT_TYPE_CAPABILITY_ROW );
		dialog->private->store = store;

		/* single selection (browse mode)
		 */
		selection = gtk_single_selection_new( G_LIST_MODEL( store ));
		dialog->private->selection = selection;
		gtk_list_view_set_model( GTK_LIST_VIEW( listview ), (GtkSelectionModel *) selection );
		g_object_unref( store );
		g_object_unref( selection );

		/* create the list item factory for rendering each row
		 */
		factory = gtk_signal_list_item_factory_new();
		g_signal_connect( factory, "setup", G_CALLBACK( setup_list_item ), dialog );
		g_signal_connect( factory, "bind", G_CALLBACK( bind_list_item ), dialog );
		gtk_list_view_set_factory( GTK_LIST_VIEW( listview ), GTK_LIST_ITEM_FACTORY( factory ));

		g_debug( "%s: model created", thisfn );
	}
}

static void
on_base_initialize_window( CactAddCapabilityDialog *dialog, gpointer user_data )
{
	static const gchar *thisfn = "cact_add_capability_dialog_on_base_initialize_window";
	GtkListView *listview;
	GListStore *store;
	guint i;

	g_return_if_fail( CACT_IS_ADD_CAPABILITY_DIALOG( dialog ));

	if( !dialog->private->dispose_has_run ){

		g_debug( "%s: dialog=%p, user_data=%p", thisfn, ( void * ) dialog, ( void * ) user_data );

		listview = GTK_LIST_VIEW( base_window_get_widget( BASE_WINDOW( dialog ), "CapabilitiesTreeView" ));
		store = dialog->private->store;

		for( i = 0 ; st_caps[i].keyword ; i = i+1 ){
			CactCapabilityRow *row;
			gboolean used;

			used = na_core_utils_slist_find_negated( dialog->private->already_used, st_caps[i].keyword ) != NULL;

			row = g_object_new( CACT_TYPE_CAPABILITY_ROW,
						"keyword",         st_caps[i].keyword,
						"description",     gettext( st_caps[i].desc ),
						"already-used",    used,
						NULL );
			g_list_store_append( store, row );
			g_object_unref( row );
		}

		/* catch double-click */
		base_window_signal_connect( BASE_WINDOW( dialog ),
				G_OBJECT( listview ), "button-press-event", G_CALLBACK( on_button_press_event ));

		base_window_signal_connect( BASE_WINDOW( dialog ),
				G_OBJECT( (GtkSelectionModel *) dialog->private->selection ), "changed", G_CALLBACK( on_selection_changed ));

		base_window_signal_connect_by_name( BASE_WINDOW( dialog ),
				"CancelButton", "clicked", G_CALLBACK( on_cancel_clicked ));

		base_window_signal_connect_by_name( BASE_WINDOW( dialog ),
				"OKButton", "clicked", G_CALLBACK( on_ok_clicked ));
	}
}

static void
on_base_show_widgets( CactAddCapabilityDialog *dialog, gpointer user_data )
{
	static const gchar *thisfn = "cact_add_capability_dialog_on_base_show_widgets";
	GtkListView *listview;
	GtkSingleSelection *selection;
	GListStore *store;

	g_return_if_fail( CACT_IS_ADD_CAPABILITY_DIALOG( dialog ));

	if( !dialog->private->dispose_has_run ){

		g_debug( "%s: dialog=%p, user_data=%p", thisfn, ( void * ) dialog, ( void * ) user_data );

		listview = GTK_LIST_VIEW( base_window_get_widget( BASE_WINDOW( dialog ), "CapabilitiesTreeView" ));
		selection = dialog->private->selection;
		store = dialog->private->store;

		if( g_list_model_get_n_items( G_LIST_MODEL( store )) > 0 )
			gtk_single_selection_set_selected( selection, 0 );
	}
}

static gboolean
on_button_press_event( GtkWidget *widget, gpointer event, CactAddCapabilityDialog *dialog )
{
	return FALSE; /* stubbed: GdkEventButton removed in GTK4 */
}

static void
on_cancel_clicked( GtkButton *button, CactAddCapabilityDialog *dialog )
{
	GtkWindow *toplevel = base_window_get_gtk_toplevel( BASE_WINDOW( dialog ));

	g_signal_emit_by_name( GTK_DIALOG( toplevel ), "response", GTK_RESPONSE_CLOSE );
}

static void
on_ok_clicked( GtkButton *button, CactAddCapabilityDialog *dialog )
{
	send_ok( dialog );
}

static void
on_selection_changed( GtkSelectionModel *selection, BaseWindow *window )
{
	GtkWidget *button;
	CactAddCapabilityDialog *dialog;
	CactCapabilityRow *row;
	guint pos;
	gboolean used;

	dialog = CACT_ADD_CAPABILITY_DIALOG( window );

	button = base_window_get_widget( window, "OKButton" );

	used = FALSE;
	pos = gtk_single_selection_get_selected( GTK_SINGLE_SELECTION( selection ) );
	if( pos != G_MAXUINT ){
		row = CACT_CAPABILITY_ROW( g_list_model_get_item( G_LIST_MODEL( dialog->private->store ), pos ));
		if( row ){
			used = cact_capability_row_get_already_used( row );
			g_object_unref( row );
		}
	}

	gtk_widget_set_sensitive( button, !used );
}

enum {
	PROP_CAPABILITY_ROW_0,
	PROP_CAPABILITY_ROW_KEYWORD,
	PROP_CAPABILITY_ROW_DESC,
	PROP_CAPABILITY_ROW_ALREADY_USED,
	N_PROP_CAPABILITY_ROW
};

static GParamSpec *st_capability_row_properties[ N_PROP_CAPABILITY_ROW ];

static void
cact_capability_row_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec )
{
	CactCapabilityRow *row = CACT_CAPABILITY_ROW( object );

	switch( property_id ){
		case PROP_CAPABILITY_ROW_KEYWORD:
			g_free( row->keyword );
			row->keyword = g_value_dup_string( value );
			break;
		case PROP_CAPABILITY_ROW_DESC:
			g_free( row->desc );
			row->desc = g_value_dup_string( value );
			break;
		case PROP_CAPABILITY_ROW_ALREADY_USED:
			row->already_used = g_value_get_boolean( value );
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
			break;
	}
}

static void
cact_capability_row_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec )
{
	CactCapabilityRow *row = CACT_CAPABILITY_ROW( object );

	switch( property_id ){
		case PROP_CAPABILITY_ROW_KEYWORD:
			g_value_set_string( value, row->keyword );
			break;
		case PROP_CAPABILITY_ROW_DESC:
			g_value_set_string( value, row->desc );
			break;
		case PROP_CAPABILITY_ROW_ALREADY_USED:
			g_value_set_boolean( value, row->already_used );
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
			break;
	}
}

static void
cact_capability_row_dispose( GObject *object )
{
	CactCapabilityRow *row = CACT_CAPABILITY_ROW( object );

	g_free( row->keyword );
	row->keyword = NULL;
	g_free( row->desc );
	row->desc = NULL;

	G_OBJECT_CLASS( cact_capability_row_parent_class )->dispose( object );
}

static void
cact_capability_row_class_init( CactCapabilityRowClass *klass )
{
	GObjectClass *object_class = G_OBJECT_CLASS( klass );

	object_class->set_property = cact_capability_row_set_property;
	object_class->get_property = cact_capability_row_get_property;
	object_class->dispose = cact_capability_row_dispose;

	st_capability_row_properties[ PROP_CAPABILITY_ROW_KEYWORD ] =
		g_param_spec_string( "keyword", "Keyword", "Capability keyword", NULL,
			G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_capability_row_properties[ PROP_CAPABILITY_ROW_DESC ] =
		g_param_spec_string( "description", "Description", "Capability description", NULL,
			G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );
	st_capability_row_properties[ PROP_CAPABILITY_ROW_ALREADY_USED ] =
		g_param_spec_boolean( "already-used", "Already used", "Whether the capability is already used",
			FALSE, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS );

	g_object_class_install_properties( object_class, N_PROP_CAPABILITY_ROW, st_capability_row_properties );
}

static void
cact_capability_row_init( CactCapabilityRow *row )
{
}

const gchar *
cact_capability_row_get_keyword( CactCapabilityRow *row )
{
	return( row->keyword );
}

const gchar *
cact_capability_row_get_desc( CactCapabilityRow *row )
{
	return( row->desc );
}

gboolean
cact_capability_row_get_already_used( CactCapabilityRow *row )
{
	return( row->already_used );
}

void
cact_capability_row_set_already_used( CactCapabilityRow *row, gboolean used )
{
	row->already_used = used;
}

/* list item factory callbacks
 */
static void
setup_list_item( GtkListItemFactory *factory, GtkListItem *list_item, CactAddCapabilityDialog *dialog )
{
	GtkWidget *box;
	GtkWidget *keyword_label;
	GtkWidget *desc_label;

	( void ) factory;
	( void ) dialog;

	box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	gtk_widget_set_hexpand( box, TRUE );

	keyword_label = gtk_label_new( NULL );
	gtk_widget_set_hexpand( keyword_label, TRUE );
	gtk_label_set_xalign( GTK_LABEL( keyword_label ), 0.0 );
	gtk_widget_set_halign( keyword_label, GTK_ALIGN_START );

	desc_label = gtk_label_new( NULL );
	gtk_widget_set_hexpand( desc_label, TRUE );
	gtk_label_set_xalign( GTK_LABEL( desc_label ), 0.0 );
	gtk_widget_set_halign( desc_label, GTK_ALIGN_START );

	gtk_box_append( GTK_BOX( box ), keyword_label );
	gtk_box_append( GTK_BOX( box ), desc_label );

	gtk_list_item_set_child( list_item, box );
	g_object_set_data_full( G_OBJECT( list_item ), "capability-keyword-label", keyword_label, NULL );
	g_object_set_data_full( G_OBJECT( list_item ), "capability-desc-label", desc_label, NULL );
}

static void
bind_list_item( GtkListItemFactory *factory, GtkListItem *list_item, CactAddCapabilityDialog *dialog )
{
	CactCapabilityRow *row;
	GtkWidget *box;
	GtkWidget *keyword_label;
	GtkWidget *desc_label;
	gchar *desc_text;

	( void ) factory;
	( void ) dialog;

	row = CACT_CAPABILITY_ROW( gtk_list_item_get_item( list_item ));
	if( !row ){
		return;
	}

	box = gtk_list_item_get_child( list_item );
	if( !box ){
		g_object_unref( row );
		return;
	}

	keyword_label = gtk_widget_get_first_child( box );
	desc_label = gtk_widget_get_next_sibling( keyword_label );

	gtk_label_set_text( GTK_LABEL( keyword_label ), cact_capability_row_get_keyword( row ));

	desc_text = g_strdup( cact_capability_row_get_desc( row ));
	if( cact_capability_row_get_already_used( row )){
		gchar *tmp = g_strdup_printf( "%s (already inserted)", desc_text );
		g_free( desc_text );
		desc_text = tmp;
		gtk_widget_add_css_class( keyword_label, "cact-capability-used" );
		gtk_widget_add_css_class( desc_label, "cact-capability-used" );
	} else {
		gtk_widget_remove_css_class( keyword_label, "cact-capability-used" );
		gtk_widget_remove_css_class( desc_label, "cact-capability-used" );
	}

	gtk_label_set_text( GTK_LABEL( desc_label ), desc_text );
	g_free( desc_text );

	g_object_unref( row );
}

static void
send_ok( CactAddCapabilityDialog *dialog )
{
	GtkWindow *toplevel = base_window_get_gtk_toplevel( BASE_WINDOW( dialog ));

	g_signal_emit_by_name( GTK_DIALOG( toplevel ), "response", GTK_RESPONSE_OK );
}

static void
on_dialog_ok( BaseDialog *dialog )
{
	CactAddCapabilityDialog *editor;
	CactCapabilityRow *row;
	guint pos;

	editor = CACT_ADD_CAPABILITY_DIALOG( dialog );

	pos = gtk_single_selection_get_selected( GTK_SINGLE_SELECTION( editor->private->selection ));
	if( pos != G_MAXUINT ){
		row = CACT_CAPABILITY_ROW( g_list_model_get_item( G_LIST_MODEL( editor->private->store ), pos ));
		if( row ){
			editor->private->capability = g_strdup( cact_capability_row_get_keyword( row ));
			g_object_unref( row );
		}
	}
}
