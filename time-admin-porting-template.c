/* time-admin GTK4 porting template
 * From nexaris-control-center-capplet-porting-plan.md
 * Patterns: nexaris-control-center-capplet-improvements.md
 */

#include <gtk/gtk.h>
#include <glib-object.h>

G_BEGIN_DECLS

#define TIME_ADMIN_TYPE time_admin_get_type()
G_DECLARE_DERIVABLE_TYPE(TimeAdmin, time_admin, TIME, ADMIN, GtkWindow)

struct _TimeAdminPrivate {
    GtkWidget *loc_entry;
    GtkWidget *tz_dropdown;
    gchar *tzid;
    gboolean has_loc;
};
typedef struct _TimeAdminPrivate TimeAdminPrivate;

struct _TimeAdminClass {
    GtkWindowClass parent_class;
};

enum {
    PROP_0,
    PROP_HAS_LOC,
    PROP_TZID
};

static void time_admin_class_init(TimeAdminClass *klass);
static void time_admin_init(TimeAdmin *self);
static void time_admin_finalize(GObject *object);
static void time_admin_get_property(GObject *object, guint prop_id,
                                    GValue *value, GParamSpec *pspec);
static void time_admin_set_property(GObject *object, guint prop_id,
                                    const GValue *value, GParamSpec *pspec);

GtkWidget *time_admin_new(void);

G_DEFINE_TYPE_WITH_PRIVATE(TimeAdmin, time_admin, GTK_TYPE_WINDOW)

static void
time_admin_class_init(TimeAdminClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS(klass);

    object_class->get_property = time_admin_get_property;
    object_class->set_property = time_admin_set_property;
    object_class->finalize = time_admin_finalize;

    g_object_class_install_property(object_class, PROP_HAS_LOC,
        g_param_spec_boolean("has-loc", "Has Location", "", FALSE,
                             G_PARAM_READWRITE | G_PARAM_CONSTRUCT |
                             G_PARAM_STATIC_STRINGS));
    g_object_class_install_property(object_class, PROP_TZID,
        g_param_spec_string("tzid", "Timezone ID", "", NULL,
                            G_PARAM_READWRITE | G_PARAM_CONSTRUCT |
                            G_PARAM_STATIC_STRINGS));
}

static void
time_admin_init(TimeAdmin *self)
{
    TimeAdminPrivate *priv = time_admin_get_instance_private(self);
    GtkWidget *box;

    priv->tzid = NULL;
    priv->has_loc = FALSE;

    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start(box, 12);
    gtk_widget_set_margin_end(box, 12);
    gtk_widget_set_margin_top(box, 12);
    gtk_widget_set_margin_bottom(box, 12);

    priv->loc_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(priv->loc_entry),
                                   "Location");
    gtk_box_append(GTK_BOX(box), priv->loc_entry);

    priv->tz_dropdown = gtk_drop_down_new_from_strings(
        (const char *const[]){ "UTC", NULL });
    gtk_box_append(GTK_BOX(box), priv->tz_dropdown);

    gtk_window_set_child(GTK_WINDOW(self), box);
}

static void
time_admin_finalize(GObject *object)
{
    TimeAdmin *self = TIME_ADMIN(object);
    TimeAdminPrivate *priv = time_admin_get_instance_private(self);

    g_clear_pointer(&priv->tzid, g_free);
    G_OBJECT_CLASS(time_admin_parent_class)->finalize(object);
}

static void
time_admin_get_property(GObject *object, guint prop_id,
                        GValue *value, GParamSpec *pspec)
{
    TimeAdmin *self = TIME_ADMIN(object);
    TimeAdminPrivate *priv = time_admin_get_instance_private(self);

    switch (prop_id) {
    case PROP_HAS_LOC:
        g_value_set_boolean(value, priv->has_loc);
        break;
    case PROP_TZID:
        g_value_set_string(value, priv->tzid);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
        break;
    }
}

static void
time_admin_set_property(GObject *object, guint prop_id,
                        const GValue *value, GParamSpec *pspec)
{
    TimeAdmin *self = TIME_ADMIN(object);
    TimeAdminPrivate *priv = time_admin_get_instance_private(self);

    switch (prop_id) {
    case PROP_HAS_LOC:
        priv->has_loc = g_value_get_boolean(value);
        break;
    case PROP_TZID:
        g_clear_pointer(&priv->tzid, g_free);
        priv->tzid = g_value_dup_string(value);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
        break;
    }
}

GtkWidget *
time_admin_new(void)
{
    return g_object_new(TIME_ADMIN_TYPE,
                        "title", "Time and Date",
                        "default-width", 400,
                        "default-height", 240,
                        NULL);
}

static void
time_admin_activate(GApplication *application, gpointer user_data)
{
    GtkWidget *window;

    (void)application;
    (void)user_data;
    window = time_admin_new();
    gtk_window_present(GTK_WINDOW(window));
}

int
main(int argc, char **argv)
{
    GtkApplication *application;
    int status;

    application = gtk_application_new("org.nexaris.time-admin",
                                      G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(application, "activate",
                     G_CALLBACK(time_admin_activate), NULL);
    status = g_application_run(G_APPLICATION(application), argc, argv);
    g_object_unref(application);
    return status;
}

/* GTK4 migration patterns:
 * - GdkScreen/GdkPixbuf -> GdkDisplay/GdkMonitor/GdkTexture
 * - GtkDialog/GtkContainer -> GtkWindow/GtkBox
 * - GtkComboBoxText -> GtkDropDown/GListStore
 * - GtkFileChooserNative -> GtkFileDialog
 * - GtkEntryCompletion -> GtkPopover with GtkListView/GListStore
 * - GtkTreeView -> GtkListView/GtkListItemFactory
 * - GtkStatusIcon -> StatusNotifierItem/dbusmenu
 * - UI files: remove packing, border_width, window_position,
 *   destroy_with_parent, type_hint, and use_underline
 */

G_END_DECLS
