/* time-admin GTK4 porting template
 * From mate-control-center-capplet-porting-plan.md
 * Patterns: mate-control-center-capplet-improvements.md
 */

#include <gtk/gtk.h>
#include <libmateweather/mateweather.h>

G_BEGIN_DECLS

#define TIME_ADMIN_TYPE time_admin_get_type()
G_DECLARE_DERIVABLE_TYPE(TimeAdmin,time_admin,TIME,ADMIN,GtkWindow)

struct _TimeAdminPrivate {
  GtkWidget *loc_entry;
  GtkWidget *tz_dropdown;
  gchar *tzid;
  gboolean has_loc;
};
enum {PROP_0,PROP_HAS_LOC,PROP_TZID};

static void time_admin_class_init(TimeAdminClass *c);
static void time_admin_init(TimeAdmin s);
static void time_admin_finalize(GObject *o);
static void time_admin_dispose(GObject *o);
static void time_admin_get_property(GObject *o,guint p,GValue *v,GParamSpec *s);
static void time_admin_set_property(GObject *o,guint p,const GValue *v,GParamSpec *s);

GType time_admin_get_type(void){return TIME_ADMIN_TYPE;}

static void time_admin_class_init(TimeAdminClass *c){
  GObjectClass *o=G_OBJECT_CLASS(c);
  GTKWindowClass *w=GTK_WINDOW_CLASS(c);
  g_type_class_add_private(c,sizeof(struct _TimeAdminPrivate));
  o->get_property=time_admin_get_property;
  o->set_property=time_admin_set_property;
  o->dispose=time_admin_dispose;
  o->finalize=time_admin_finalize;
  g_object_class_install_property(o,PROP_HAS_LOC,
      g_param_spec_boolean("has-loc","Has Location","",FALSE,
                           G_PARAM_READWRITE|G_PARAM_CONSTRUCT|
                           G_PARAM_STATIC_STRINGS));
  g_object_class_install_property(o,PROP_TZID,
      g_param_spec_string("tzid","TZID","",NULL,
                          G_PARAM_READWRITE|G_PARAM_CONSTRUCT|
                          G_PARAM_STATIC_STRINGS));
}

static void time_admin_init(TimeAdmin s){
  s->priv=G_TYPE_INSTANCE_GET_PRIVATE(s,TIME_ADMIN_TYPE,
      struct _TimeAdminPrivate);
}

static void time_admin_finalize(GObject *o){
  TimeAdmin s=TIME_ADMIN(o);
  if(s->priv){g_free(s->priv->tzid);g_slice_free1(0,s->priv);}
  G_OBJECT_CLASS(time_admin_parent_class)->finalize(o);
}

static void time_admin_dispose(GObject *o){
  G_OBJECT_CLASS(time_admin_parent_class)->dispose(o);
}

static void time_admin_get_property(GObject *o,guint p,GValue *v,GParamSpec *s){
  TimeAdmin s=TIME_ADMIN(o);
  switch(p){
  case PROP_HAS_LOC:g_value_set_boolean(v,s->priv->has_loc);break;
  case PROP_TZID:g_value_set_string(v,s->priv->tzid);break;
  default:G_OBJECT_WARN_INVALID_PROPERTY_ID(o,p,s);break;
  }
}

static void time_admin_set_property(GObject *o,guint p,const GValue *v,GParamSpec *s){
  TimeAdmin s=TIME_ADMIN(o);
  switch(p){
  case PROP_HAS_LOC:s->priv->has_loc=g_value_get_boolean(v);break;
  case PROP_TZID:g_free(s->priv->tzid);
      s->priv->tzid=g_strdup(g_value_get_string(v));break;
  default:G_OBJECT_WARN_INVALID_PROPERTY_ID(o,p,v,s);break;
  }
}

// UI file migration: remove <packing>,border_width,window_position,
// destroy_with_parent,type_hint,use_underline from .ui
// GtkFontDialogButton->GtkFontChooser, GtkColorDialogButton->GtkColorChooser
// GtkButtonBox->GtkBox; grid children attach in code

// GdkPixbuf->GdkTexture: t=gdk_texture_new_from_file("file.png",nil);
// gtk_image_set_from_gdk_texture(GTK_IMAGE(img),t)

// GdkScreen->GdkDisplay+GdkMonitor: d=gdk_display_get_default();
// m=gdk_display_get_primary_monitor(d); gdk_monitor_get_geometry(m,&x,&y,&w,&h)

// GtkStatusIcon->MsdStatusIcon (msd-status-icon.c): StatusNotifierItem+dbusmenu

// GtkDialog->PanelDialog/PanelMessageDialog: gtk_widget_destroy->gtk_window_destroy
// gtk_container_add->gtk_box_append; gtk_widget_show_all->gtk_window_present

// GtkComboBoxText->GtkDropDown+GListStore: d=gtk_drop_down_new(G_LIST_STORE(items),factory)

// GtkFileChooserNative->GtkFileDialog: f=gtk_file_dialog_new()

// GtkEntryCompletion->inline: GtkPopover+GtkScrolledWindow+GtkListView+GListStore+GtkCustomFilter

int main(int argc,char **argv){
  TimeAdmin a=TIME_ADMIN(gtk_application_new("org.mate.time-admin",
      G_APPLICATION_DEFAULT));
  g_signal_connect(a,"activate",G_CALLBACK(&time_admin_activate),NULL);
  return g_application_run(G_APPLICATION(a),argc,argv);
}

static void time_admin_activate(GApplication *a,gpointer u){
  TimeAdmin s=TIME_ADMIN(time_admin_new());
  time_admin_window_setup(s);
}

/* Loc entry activate: libmateweather lookup */
static void time_admin_loc_activate(GtkEntry *e,TimeAdmin s){
  const gchar *t=gtk_entry_get_text(e);
  /* MateWeatherInfo *i=mate_weather_info_new(t,&e); */
}

/* GtkSignalListItemFactory setup */
static void time_admin_factory_setup(GtkSignalListItemFactory *f,
    GtkListItem *i,gpointer u){
  GtkWidget *b=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,6);
  gtk_widget_set_margin_start(b,6);gtk_widget_set_margin_end(b,6);
  gtk_widget_set_margin_top(b,3);gtk_widget_set_margin_bottom(b,3);
  GtkWidget *l=gtk_label_new();gtk_widget_set_hexpand(l,TRUE);
  gtk_box_append(GTK_BOX(b),l);gtk_list_item_set_child(GTK_LIST_ITEM(i),b);
}

/* GtkSignalListItemFactory bind */
static void time_admin_factory_bind(GtkSignalListItemFactory *f,
    GtkListItem *i,gpointer u){
  GtkTreeModel *m=gtk_list_item_get_model(i);GtkTreeIter it;
  gchar *n,*t;if(gtk_model_get_iter_first(m,&it)){
      gtk_list_store_get(GTK_LIST_STORE(m),&it,0,&n,1,&t,-1);
      gtk_label_set_text(GTK_LABEL(gtk_box_get_child_at(GTK_BOX(gtk_list_item_get_child(i)),0)),n);
      g_free(n);g_free(t);
  }
}

/* Deprecation wrappers: -Denable-deprecation-flags=true -> zero warnings */
#ifdef G_ENABLE_DEPRECATION_WARNINGS
#define IGNORE_DEPRECATION G_GNUC_BEGIN_IGNORE_DEPRECATIONS
#define END_IGNORE_DEPRECATION G_GNUC_END_IGNORE_DEPRECATIONS
#else
#define IGNORE_DEPRECATION
#define END_IGNORE_DEPRECATION
#endif

/* Example: IGNORE_DEPRECATION { gchar *s=gdk_screen_get_default(); } END_IGNORE_DEPRECATION */

G_END_DECLS