/*
 * Caja-Actions
 * ... (porting note: clipboard ported to GdkClipboard/GdkContentProvider)
 */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <gtk/gtk.h>
#include <string.h>

#include <api/na-object-api.h>

#include <core/na-exporter.h>
#include <core/na-export-format.h>

#include "cact-application.h"
#include "cact-export-ask.h"
#include "cact-tree-model.h"
#include "cact-clipboard.h"

struct _CactClipboardClassPrivate {
	void *empty;
};

typedef struct {
	guint    target;
	gchar   *folder;
	GList   *rows;
	gboolean copy;
}
	CactClipboardDndData;

typedef struct {
	GList *items;
	gint   mode;
	guint  nb_actions;
	guint  nb_profiles;
	guint  nb_menus;
}
	PrimaryData;

struct _CactClipboardPrivate {
	gboolean      dispose_has_run;
	BaseWindow   *window;
	GdkClipboard *primary;
	PrimaryData  *primary_data;
	gboolean      primary_got;
	/* in-process dnd data (replaces the old CACT_CLIPBOARD_ATOM clipboard) */
	CactClipboardDndData *dnd_data;
};

static GObjectClass *st_parent_class = NULL;

static GType  register_type( void );
static void   class_init( CactClipboardClass *klass );
static void   instance_init( GTypeInstance *instance, gpointer klass );
static void   instance_dispose( GObject *application );
static void   instance_finalize( GObject *application );

static gchar *export_rows( CactClipboard *clipboard, GList *rows, const gchar *dest_folder );
static gchar *export_objects( CactClipboard *clipboard, GList *objects );
static gchar *export_row_object( CactClipboard *clipboard, NAObject *object, const gchar *dest_folder, GList **exported, gboolean first );

static void   clear_primary_clipboard( CactClipboard *clipboard );
static void   dump_primary_clipboard( CactClipboard *clipboard );

static gchar *clipboard_mode_to_string( gint mode );

GType
cact_clipboard_get_type( void )
{
	static GType type = 0;
	if( !type ){
		type = register_type();
	}
	return( type );
}

static GType
register_type( void )
{
	static const gchar *thisfn = "cact_clipboard_register_type";
	GType type;
	static GTypeInfo info = {
		sizeof( CactClipboardClass ),
		( GBaseInitFunc ) NULL,
		( GBaseFinalizeFunc ) NULL,
		( GClassInitFunc ) class_init,
		NULL,
		NULL,
		sizeof( CactClipboard ),
		0,
		( GInstanceInitFunc ) instance_init
	};
	g_debug( "%s", thisfn );
	type = g_type_register_static( G_TYPE_OBJECT, "CactClipboard", &info, 0 );
	return( type );
}

static void
class_init( CactClipboardClass *klass )
{
	static const gchar *thisfn = "cact_clipboard_class_init";
	GObjectClass *object_class;
	g_debug( "%s: klass=%p", thisfn, ( void * ) klass );
	st_parent_class = g_type_class_peek_parent( klass );
	object_class = G_OBJECT_CLASS( klass );
	object_class->dispose = instance_dispose;
	object_class->finalize = instance_finalize;
	klass->private = g_new0( CactClipboardClassPrivate, 1 );
}

static void
instance_init( GTypeInstance *instance, gpointer klass )
{
	static const gchar *thisfn = "cact_clipboard_instance_init";
	CactClipboard *self;
	GdkDisplay *display;
	g_return_if_fail( CACT_IS_CLIPBOARD( instance ));
	g_debug( "%s: instance=%p (%s), klass=%p",
			thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ), ( void * ) klass );
	self = CACT_CLIPBOARD( instance );
	self->private = g_new0( CactClipboardPrivate, 1 );
	self->private->dispose_has_run = FALSE;
	display = gdk_display_get_default();
	self->private->primary = gdk_display_get_clipboard( display );
	self->private->primary_data = NULL;
	self->private->dnd_data = NULL;
}

static void
instance_dispose( GObject *object )
{
	static const gchar *thisfn = "cact_clipboard_instance_dispose";
	CactClipboard *self;
	g_return_if_fail( CACT_IS_CLIPBOARD( object ));
	self = CACT_CLIPBOARD( object );
	if( !self->private->dispose_has_run ){
		g_debug( "%s: object=%p (%s)", thisfn, ( void * ) object, G_OBJECT_TYPE_NAME( object ));
		self->private->dispose_has_run = TRUE;
		if( self->private->primary ){
			gdk_clipboard_set_content( self->private->primary, NULL );
		}
		if( G_OBJECT_CLASS( st_parent_class )->dispose ){
			G_OBJECT_CLASS( st_parent_class )->dispose( object );
		}
	}
}

static void
instance_finalize( GObject *instance )
{
	static const gchar *thisfn = "cact_clipboard_instance_finalize";
	CactClipboard *self;
	g_return_if_fail( CACT_IS_CLIPBOARD( instance ));
	g_debug( "%s: instance=%p (%s)", thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ));
	self = CACT_CLIPBOARD( instance );
	if( self->private->primary_data ){
		clear_primary_clipboard( self );
		g_free( self->private->primary_data );
	}
	if( self->private->dnd_data ){
		g_free( self->private->dnd_data->folder );
		g_list_foreach( self->private->dnd_data->rows, ( GFunc ) gtk_tree_row_reference_free, NULL );
		g_list_free( self->private->dnd_data->rows );
		g_free( self->private->dnd_data );
	}
	g_free( self->private );
	if( G_OBJECT_CLASS( st_parent_class )->finalize ){
		G_OBJECT_CLASS( st_parent_class )->finalize( instance );
	}
}

CactClipboard *
cact_clipboard_new( BaseWindow *window )
{
	CactClipboard *clipboard;
	g_return_val_if_fail( BASE_IS_WINDOW( window ), NULL );
	clipboard = g_object_new( CACT_TYPE_CLIPBOARD, NULL );
	clipboard->private->window = window;
	return( clipboard );
}

void
cact_clipboard_dnd_set( CactClipboard *clipboard, guint target, GList *rows, const gchar *folder, gboolean copy_data )
{
	static const gchar *thisfn = "cact_clipboard_dnd_set";
	CactClipboardDndData *data;
	GList *it;
	g_return_if_fail( CACT_IS_CLIPBOARD( clipboard ));
	g_return_if_fail( rows && g_list_length( rows ));
	if( !clipboard->private->dispose_has_run ){
		data = g_new0( CactClipboardDndData, 1 );
		data->target = target;
		data->folder = g_strdup( folder );
		data->rows = NULL;
		data->copy = copy_data;
		for( it = rows ; it ; it = it->next ){
			data->rows = g_list_append( data->rows,
					gtk_tree_row_reference_copy(( GtkTreeRowReference * ) it->data ));
		}
		if( clipboard->private->dnd_data ){
			g_free( clipboard->private->dnd_data->folder );
			g_list_foreach( clipboard->private->dnd_data->rows, ( GFunc ) gtk_tree_row_reference_free, NULL );
			g_list_free( clipboard->private->dnd_data->rows );
			g_free( clipboard->private->dnd_data );
		}
		clipboard->private->dnd_data = data;
		g_debug( "%s: clipboard=%p, data=%p", thisfn, ( void * ) clipboard, ( void * ) data );
	}
}

GList *
cact_clipboard_dnd_get_data( CactClipboard *clipboard, gboolean *copy_data )
{
	static const gchar *thisfn = "cact_clipboard_dnd_get_data";
	GList *rows = NULL;
	CactClipboardDndData *data;
	GList *it;
	g_debug( "%s: clipboard=%p", thisfn, ( void * ) clipboard );
	g_return_val_if_fail( CACT_IS_CLIPBOARD( clipboard ), NULL );
	if( copy_data ){
		*copy_data = FALSE;
	}
	if( !clipboard->private->dispose_has_run ){
		data = clipboard->private->dnd_data;
		if( data && data->target == CACT_XCHANGE_FORMAT_CACT ){
			for( it = data->rows ; it ; it = it->next ){
				rows = g_list_append( rows,
						gtk_tree_row_reference_copy(( GtkTreeRowReference * ) it->data ));
			}
			if( copy_data ){
				*copy_data = data->copy;
			}
		}
	}
	return( rows );
}

gchar *
cact_clipboard_dnd_get_text( CactClipboard *clipboard, GList *rows )
{
	static const gchar *thisfn = "cact_clipboard_dnd_get_text";
	gchar *buffer;
	g_return_val_if_fail( CACT_IS_CLIPBOARD( clipboard ), NULL );
	g_debug( "%s: clipboard=%p, rows=%p (count=%u)",
			thisfn, ( void * ) clipboard, ( void * ) rows, g_list_length( rows ));
	buffer = NULL;
	if( !clipboard->private->dispose_has_run ){
		buffer = export_rows( clipboard, rows, NULL );
		g_debug( "%s: returning buffer=%p", thisfn, ( void * ) buffer );
	}
	return( buffer );
}

void
cact_clipboard_dnd_drag_end( CactClipboard *clipboard )
{
	static const gchar *thisfn = "cact_clipboard_dnd_drag_end";
	CactClipboardDndData *data;
	gchar *buffer;
	g_debug( "%s: clipboard=%p", thisfn, ( void * ) clipboard );
	g_return_if_fail( CACT_IS_CLIPBOARD( clipboard ));
	if( !clipboard->private->dispose_has_run ){
		data = clipboard->private->dnd_data;
		g_debug( "%s: data=%p", thisfn, ( void * ) data );
		if( data && data->target == CACT_XCHANGE_FORMAT_XDS ){
			g_debug( "%s: folder=%s", thisfn, data->folder );
			buffer = export_rows( clipboard, data->rows, data->folder );
			g_free( buffer );
		}
	}
}

void
cact_clipboard_dnd_clear( CactClipboard *clipboard )
{
	g_debug( "cact_clipboard_dnd_clear: clipboard=%p", ( void * ) clipboard );
	if( clipboard->private->dnd_data ){
		g_free( clipboard->private->dnd_data->folder );
		g_list_foreach( clipboard->private->dnd_data->rows, ( GFunc ) gtk_tree_row_reference_free, NULL );
		g_list_free( clipboard->private->dnd_data->rows );
		g_free( clipboard->private->dnd_data );
		clipboard->private->dnd_data = NULL;
	}
}

/* export helpers unchanged */
static gchar *
export_rows( CactClipboard *clipboard, GList *rows, const gchar *dest_folder )
{
	static const gchar *thisfn = "cact_clipboard_export_rows";
	GString *data;
	GtkTreeModel *model;
	GList *exported, *irow;
	GtkTreePath *path;
	GtkTreeIter iter;
	NAObject *object;
	gchar *buffer;
	gboolean first;
	g_debug( "%s: clipboard=%p, rows=%p (count=%d), dest_folder=%s",
			thisfn, ( void * ) clipboard, ( void * ) rows, g_list_length( rows ), dest_folder );
	first = TRUE;
	buffer = NULL;
	exported = NULL;
	data = g_string_new( "" );
	model = gtk_tree_row_reference_get_model(( GtkTreeRowReference * ) rows->data );
	for( irow = rows ; irow ; irow = irow->next ){
		path = gtk_tree_row_reference_get_path(( GtkTreeRowReference * ) irow->data );
		if( path ){
			gtk_tree_model_get_iter( model, &iter, path );
			gtk_tree_path_free( path );
			gtk_tree_model_get( model, &iter, 0 /* TREE_COLUMN_NAOBJECT placeholder */, &object, -1 );
			buffer = export_row_object( clipboard, object, dest_folder, &exported, first );
			if( buffer && strlen( buffer )){
				data = g_string_append( data, buffer );
				g_free( buffer );
			}
			g_object_unref( object );
		}
		first = FALSE;
	}
	g_list_free( exported );
	return( g_string_free( data, FALSE ));
}

static gchar *
export_objects( CactClipboard *clipboard, GList *objects )
{
	gchar *buffer;
	GString *data;
	GList *exported;
	GList *iobj;
	NAObject *object;
	gboolean first;
	first = TRUE;
	buffer = NULL;
	exported = NULL;
	data = g_string_new( "" );
	for( iobj = objects ; iobj ; iobj = iobj->next ){
		object = NA_OBJECT( iobj->data );
		buffer = export_row_object( clipboard, object, NULL, &exported, first );
		if( buffer && strlen( buffer )){
			data = g_string_append( data, buffer );
			g_free( buffer );
		}
		g_object_unref( object );
		first = FALSE;
	}
	g_list_free( exported );
	return( g_string_free( data, FALSE ));
}

static gchar *
export_row_object( CactClipboard *clipboard, NAObject *object, const gchar *dest_folder, GList **exported, gboolean first )
{
	static const gchar *thisfn = "cact_clipboard_export_row_object";
	GList *subitems, *isub;
	CactApplication *application;
	NAUpdater *updater;
	NAObjectItem *item;
	gchar *item_label;
	gint index;
	GString *data;
	gchar *buffer;
	gchar *format;
	gchar *fname;
	GSList *msgs;
	data = g_string_new( "" );
	if( NA_IS_OBJECT_MENU( object )){
		subitems = na_object_get_items( object );
		for( isub = subitems ; isub ; isub = isub->next ){
			buffer = export_row_object( clipboard, isub->data, dest_folder, exported, first );
			if( buffer && strlen( buffer )){
				data = g_string_append( data, buffer );
				g_free( buffer );
			}
			first = FALSE;
		}
	}
	msgs = NULL;
	item = ( NAObjectItem * ) object;
	if( NA_IS_OBJECT_PROFILE( object )){
		item = NA_OBJECT_ITEM( na_object_get_parent( object ));
	}
	application = CACT_APPLICATION( base_window_get_application( clipboard->private->window ));
	updater = cact_application_get_updater( application );
	index = g_list_index( *exported, ( gconstpointer ) item );
	if( index == -1 ){
		item_label = na_object_get_label( item );
		g_debug( "%s: exporting %s", thisfn, item_label );
		g_free( item_label );
		*exported = g_list_prepend( *exported, ( gpointer ) item );
		format = na_settings_get_string( NA_IPREFS_EXPORT_PREFERRED_FORMAT, NULL, NULL );
		g_return_val_if_fail( format && strlen( format ), NULL );
		if( !strcmp( format, EXPORTER_FORMAT_ASK )){
			g_free( format );
			format = cact_export_ask_user( clipboard->private->window, item, first );
			g_return_val_if_fail( format && strlen( format ), NULL );
		}
		if( strcmp( format, EXPORTER_FORMAT_NOEXPORT ) != 0 ){
			if( dest_folder ){
				fname = na_exporter_to_file( NA_PIVOT( updater ), item, dest_folder, format, &msgs );
				g_free( fname );
			} else {
				buffer = na_exporter_to_buffer( NA_PIVOT( updater ), item, format, &msgs );
				if( buffer && strlen( buffer )){
					data = g_string_append( data, buffer );
					g_free( buffer );
				}
			}
		}
		g_free( format );
	}
	return( g_string_free( data, FALSE ));
}

void
cact_clipboard_primary_set( CactClipboard *clipboard, GList *items, gint mode )
{
	static const gchar *thisfn = "cact_clipboard_primary_set";
	PrimaryData *user_data;
	GList *it;
	g_debug( "%s: clipboard=%p, items=%p (count=%d), mode=%d",
			thisfn, ( void * ) clipboard, ( void * ) items, g_list_length( items ), mode );
	g_return_if_fail( CACT_IS_CLIPBOARD( clipboard ));
	if( !clipboard->private->dispose_has_run ){
		user_data = clipboard->private->primary_data;
		if( user_data == NULL ){
			user_data = g_new0( PrimaryData, 1 );
			clipboard->private->primary_data = user_data;
			g_debug( "%s: allocating PrimaryData=%p", thisfn, ( void * ) user_data );
		} else {
			clear_primary_clipboard( clipboard );
		}
		na_object_item_count_items( items,
				( gint * ) &user_data->nb_menus,
				( gint * ) &user_data->nb_actions,
				( gint * ) &user_data->nb_profiles,
				FALSE );
		for( it = items ; it ; it = it->next ){
			user_data->items =
					g_list_prepend( user_data->items, na_object_duplicate( it->data, DUPLICATE_REC ));
		}
		user_data->items = g_list_reverse( user_data->items );
		user_data->mode = mode;
		/* advertise text/plain via GdkClipboard */
		if( clipboard->private->primary ){
			gchar *text = export_objects( clipboard, user_data->items );
			GValue val = G_VALUE_INIT;
			g_value_init( &val, G_TYPE_STRING );
			g_value_set_string( &val, text ? text : "" );
			GdkContentProvider *provider = gdk_content_provider_new_for_value( &val );
			gdk_clipboard_set_content( clipboard->private->primary, provider );
			g_value_unset( &val );
			g_free( text );
		}
		clipboard->private->primary_got = FALSE;
	}
}

GList *
cact_clipboard_primary_get( CactClipboard *clipboard, gboolean *relabel )
{
	static const gchar *thisfn = "cact_clipboard_primary_get";
	GList *items = NULL;
	PrimaryData *user_data;
	GList *it;
	NAObject *obj;
	g_debug( "%s: clipboard=%p", thisfn, ( void * ) clipboard );
	g_return_val_if_fail( CACT_IS_CLIPBOARD( clipboard ), NULL );
	g_return_val_if_fail( relabel, NULL );
	if( !clipboard->private->dispose_has_run ){
		user_data = clipboard->private->primary_data;
		if( user_data ){
			for( it = user_data->items ; it ; it = it->next ){
				obj = NA_OBJECT( na_object_duplicate( it->data, DUPLICATE_REC ));
				na_object_set_origin( obj, NULL );
				items = g_list_prepend( items, obj );
			}
			items = g_list_reverse( items );
			*relabel = (( user_data->mode == CLIPBOARD_MODE_CUT && clipboard->private->primary_got ) ||
							user_data->mode == CLIPBOARD_MODE_COPY );
			clipboard->private->primary_got = TRUE;
		}
	}
	return( items );
}

void
cact_clipboard_primary_counts( CactClipboard *clipboard, guint *actions, guint *profiles, guint *menus )
{
	PrimaryData *user_data;
	g_return_if_fail( CACT_IS_CLIPBOARD( clipboard ));
	g_return_if_fail( actions && profiles && menus );
	if( !clipboard->private->dispose_has_run ){
		*actions = 0;
		*profiles = 0;
		*menus = 0;
		user_data = clipboard->private->primary_data;
		if( user_data ){
			*actions = user_data->nb_actions;
			*profiles = user_data->nb_profiles;
			*menus = user_data->nb_menus;
		}
	}
}

void
cact_clipboard_dump( CactClipboard *clipboard )
{
	static const gchar *thisfn = "cact_clipboard_dump";
	g_return_if_fail( CACT_IS_CLIPBOARD( clipboard ));
	if( !clipboard->private->dispose_has_run ){
		g_debug( "%s:       window=%p", thisfn, ( void * ) clipboard->private->window );
		g_debug( "%s:      primary=%p", thisfn, ( void * ) clipboard->private->primary );
		g_debug( "%s: primary_data=%p", thisfn, ( void * ) clipboard->private->primary_data );
		if( clipboard->private->primary_data ){
			dump_primary_clipboard( clipboard );
		}
	}
}

static void
clear_primary_clipboard( CactClipboard *clipboard )
{
	static const gchar *thisfn = "cact_clipboard_clear_primary_clipboard";
	PrimaryData *user_data;
	g_debug( "%s: clipboard=%p", thisfn, ( void * ) clipboard );
	user_data = clipboard->private->primary_data;
	g_return_if_fail( user_data != NULL );
	g_list_foreach( user_data->items, ( GFunc ) g_object_unref, NULL );
	g_list_free( user_data->items );
	user_data->items = NULL;
	user_data->nb_menus = 0;
	user_data->nb_actions = 0;
	user_data->nb_profiles = 0;
	clipboard->private->primary_got = FALSE;
}

static void
dump_primary_clipboard( CactClipboard *clipboard )
{
	static const gchar *thisfn = "cact_clipboard_dump_primary";
	PrimaryData *user_data;
	gchar *mode;
	GList *it;
	g_return_if_fail( CACT_IS_CLIPBOARD( clipboard ));
	if( !clipboard->private->dispose_has_run ){
		user_data = clipboard->private->primary_data;
		if( user_data ){
			g_debug( "%s:           user_data->nb_actions=%d", thisfn, user_data->nb_actions );
			g_debug( "%s:          user_data->nb_profiles=%d", thisfn, user_data->nb_profiles );
			g_debug( "%s:             user_data->nb_menus=%d", thisfn, user_data->nb_menus );
			mode = clipboard_mode_to_string( user_data->mode );
			g_debug( "%s:                 user_data->mode=%d (%s)", thisfn, user_data->mode, mode );
			g_free( mode );
			for( it = user_data->items ; it ; it = it->next ){
				na_object_object_dump( NA_OBJECT( it->data ));
			}
		}
		g_debug( "%s: clipboard->private->primary_got=%s", thisfn, clipboard->private->primary_got ? "True":"False" );
	}
}

static gchar *
clipboard_mode_to_string( gint mode )
{
	gchar *mode_str;
	switch( mode ){
		case CLIPBOARD_MODE_CUT:
			mode_str = g_strdup( "CutMode" );
			break;
		case CLIPBOARD_MODE_COPY:
			mode_str = g_strdup( "CopyMode" );
			break;
		default:
			mode_str = g_strdup( "unknown mode" );
			break;
	}
	return( mode_str );
}
