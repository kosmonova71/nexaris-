#include <config.h>
#include <string.h>

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <graphene.h>

#ifdef HAVE_X11
#include <gdk/x11/gdkx.h>
#endif

#include "button-widget.h"
#include "panel-widget.h"
#include "panel-types.h"
#include "panel-util.h"
#include "panel-config-global.h"
#include "panel-marshal.h"
#include "panel-typebuiltins.h"
#include "panel-globals.h"
#include "panel-enums.h"
#include "panel-enums-gsettings.h"

struct _ButtonWidgetPrivate {
    GtkIconTheme     *icon_theme;
    GdkPaintable     *paintable;
    GtkWidget        *icon_picture;

    char             *filename;

    PanelOrientation  orientation;

    int               size;

    guint             activatable   : 1;
    guint             ignore_leave  : 1;
    guint             arrow         : 1;
    guint             dnd_highlight : 1;

    gulong            scale_changed_handler;
};

static void button_widget_icon_theme_changed (ButtonWidget *button);
static void button_widget_reload_icon (ButtonWidget *button);
static void button_widget_on_scale_changed (GtkWidget *widget, GParamSpec *pspec, gpointer user_data);

enum {
    PROP_0,
    PROP_ACTIVATABLE,
    PROP_IGNORE_LEAVE,
    PROP_HAS_ARROW,
    PROP_DND_HIGHLIGHT,
    PROP_ORIENTATION,
    PROP_ICON_NAME
};

#define BUTTON_WIDGET_DISPLACEMENT 2

G_DEFINE_TYPE_WITH_PRIVATE (ButtonWidget, button_widget, GTK_TYPE_BUTTON)

static void
button_widget_realize(GtkWidget *widget)
{
    ButtonWidget *button = BUTTON_WIDGET (widget);

    GTK_WIDGET_CLASS (button_widget_parent_class)->realize (widget);

    button->priv->icon_theme =
        gtk_icon_theme_get_for_display (gtk_widget_get_display (widget));

    button->priv->scale_changed_handler = g_signal_connect (widget,
                                                            "notify::scale-factor",
                                                            G_CALLBACK (button_widget_on_scale_changed),
                                                            NULL);

    button_widget_reload_icon (button);
}

static void
button_widget_unrealize (GtkWidget *widget)
{
    ButtonWidget *button = BUTTON_WIDGET (widget);

    if (button->priv->scale_changed_handler) {
        g_signal_handler_disconnect (widget, button->priv->scale_changed_handler);
        button->priv->scale_changed_handler = 0;
    }

    GTK_WIDGET_CLASS (button_widget_parent_class)->unrealize (widget);
}

static void
button_widget_reload_icon (ButtonWidget *button)
{
    GtkWidget *widget = GTK_WIDGET (button);
    GdkDisplay *display;
    GtkIconTheme *icon_theme;
    int scale;

    g_clear_object (&button->priv->paintable);

    if (button->priv->size <= 1 || button->priv->filename == NULL ||
        button->priv->filename[0] == '\0')
        return;

    display = gtk_widget_get_display (widget);
    scale = gtk_widget_get_scale_factor (widget);
    icon_theme = gtk_icon_theme_get_for_display (display);

    if (gtk_icon_theme_has_icon (icon_theme, button->priv->filename)) {
        button->priv->paintable =
            GDK_PAINTABLE (gtk_icon_theme_lookup_icon (
                icon_theme, button->priv->filename, NULL,
                button->priv->size, scale,
                gtk_widget_get_direction (widget) == GTK_TEXT_DIR_LTR ?
                    GTK_TEXT_DIR_LTR : GTK_TEXT_DIR_RTL,
                GTK_ICON_LOOKUP_NONE));
    } else {
        /* custom icon: try it as a file path, then fall back to
         * the themed "image-missing" icon */
        GdkPixbuf *pixbuf = NULL;
        int w = -1, h = -1;

        if (button->priv->orientation & PANEL_VERTICAL_MASK)
            w = button->priv->size * scale;
        if (button->priv->orientation & PANEL_HORIZONTAL_MASK)
            h = button->priv->size * scale;

        if (g_path_is_absolute (button->priv->filename) &&
            g_file_test (button->priv->filename, G_FILE_TEST_EXISTS))
            pixbuf = gdk_pixbuf_new_from_file_at_scale (button->priv->filename,
                                                         w, h, TRUE, NULL);

        if (pixbuf)
            button->priv->paintable = GDK_PAINTABLE (gdk_texture_new_for_pixbuf (pixbuf));
        else if (gtk_icon_theme_has_icon (icon_theme, "image-missing"))
            button->priv->paintable =
                GDK_PAINTABLE (gtk_icon_theme_lookup_icon (
                    icon_theme, "image-missing", NULL,
                    button->priv->size, scale,
                    GTK_TEXT_DIR_LTR, GTK_ICON_LOOKUP_NONE));

        g_clear_object (&pixbuf);
    }

    if (button->priv->paintable)
        gtk_picture_set_paintable (GTK_PICTURE (button->priv->icon_picture),
                                   button->priv->paintable);

    gtk_widget_queue_resize (widget);
}

static void
button_widget_icon_theme_changed (ButtonWidget *button)
{
    if (button->priv->filename != NULL)
        button_widget_reload_icon (button);
}

static void
button_widget_on_scale_changed (GtkWidget *widget,
                                GParamSpec *pspec,
                                gpointer user_data)
{
    ButtonWidget *button = BUTTON_WIDGET (widget);

    /* Reload surfaces at the new scale factor */
    button_widget_reload_icon (button);
}

static void
button_widget_finalize (GObject *object)
{
    ButtonWidget *button = (ButtonWidget *) object;

    g_clear_object (&button->priv->paintable);

    g_clear_pointer (&button->priv->filename, g_free);

    G_OBJECT_CLASS (button_widget_parent_class)->finalize (object);
}

static void
button_widget_get_property (GObject    *object,
                            guint       prop_id,
                            GValue     *value,
                            GParamSpec *pspec)
{
    ButtonWidget *button;

    g_return_if_fail (BUTTON_IS_WIDGET (object));

    button = BUTTON_WIDGET (object);

    switch (prop_id) {
    case PROP_ACTIVATABLE:
        g_value_set_boolean (value, button->priv->activatable);
        break;
    case PROP_IGNORE_LEAVE:
        g_value_set_boolean (value, button->priv->ignore_leave);
        break;
    case PROP_HAS_ARROW:
        g_value_set_boolean (value, button->priv->arrow);
        break;
    case PROP_DND_HIGHLIGHT:
        g_value_set_boolean (value, button->priv->dnd_highlight);
        break;
    case PROP_ORIENTATION:
        g_value_set_enum (value, button->priv->orientation);
        break;
    case PROP_ICON_NAME:
        g_value_set_string (value, button->priv->filename);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
        break;
    }
}

static void
button_widget_set_property (GObject      *object,
                            guint         prop_id,
                            const GValue *value,
                            GParamSpec   *pspec)
{
    ButtonWidget *button;

    g_return_if_fail (BUTTON_IS_WIDGET (object));

    button = BUTTON_WIDGET (object);

    switch (prop_id) {
    case PROP_ACTIVATABLE:
        button_widget_set_activatable (button, g_value_get_boolean (value));
        break;
    case PROP_IGNORE_LEAVE:
        button_widget_set_ignore_leave (button, g_value_get_boolean (value));
        break;
    case PROP_HAS_ARROW:
        button_widget_set_has_arrow (button, g_value_get_boolean (value));
        break;
    case PROP_DND_HIGHLIGHT:
        button_widget_set_dnd_highlight (button, g_value_get_boolean (value));
        break;
    case PROP_ORIENTATION:
        button_widget_set_orientation (button, g_value_get_enum (value));
        break;
    case PROP_ICON_NAME:
        button_widget_set_icon_name (button, g_value_get_string (value));
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
        break;
    }
}

static GtkArrowType
calc_arrow (PanelOrientation  orientation,
            int               button_width,
            int               button_height,
            int              *x,
            int              *y,
            gdouble          *angle,
            gdouble          *size)
{
    GtkArrowType retval = GTK_ARROW_UP;

    if (orientation & PANEL_HORIZONTAL_MASK) {
        if (button_width > 50)
            button_width = 50;
    } else {
        if (button_height > 50)
            button_height = 50;
    }

    *size = ((orientation & PANEL_HORIZONTAL_MASK) ? button_width : button_height) / 2;
    *angle = 0;

    switch (orientation) {
    case PANEL_ORIENTATION_TOP:
        *x     = (button_width - (*size)) / 2;
        *y     = button_height * .99 - (*size) / (3/2);    /* 3/2 is the approximate ratio of GTK arrows */
        *angle = G_PI;
        retval = GTK_ARROW_DOWN;
        break;
    case PANEL_ORIENTATION_BOTTOM:
        *x     = (button_width - (*size)) / 2;
        *y     = button_height * .01;
        *angle = 0;
        retval = GTK_ARROW_UP;
        break;
    case PANEL_ORIENTATION_LEFT:
        *x     = button_width * .99 - (*size) / (3/2);    /* 3/2 is the approximate ratio of GTK arrows */
        *y     = (button_height - (*size)) / 2;
        *angle = G_PI / 2;
        retval = GTK_ARROW_RIGHT;
        break;
    case PANEL_ORIENTATION_RIGHT:
        *x     = button_width * .01;
        *y     = (button_height - (*size)) / 2;
        *angle = 3 * (G_PI / 2);
        retval = GTK_ARROW_LEFT;
        break;
    }

    return retval;
}

static void
button_widget_snapshot (GtkWidget    *widget,
                        GtkSnapshot *snapshot)
{
    ButtonWidget    *button_widget;
    GtkStateFlags    state_flags;
    GtkStyleContext *context;
    int              width;
    int              height;
    gboolean         highlight;
    gboolean         disabled;
    graphene_matrix_t brighten;
    graphene_matrix_t dim;
    graphene_vec4_t brighten_offset;
    graphene_vec4_t dim_offset;

    g_return_if_fail (BUTTON_IS_WIDGET (widget));

    button_widget = BUTTON_WIDGET (widget);

    state_flags = gtk_widget_get_state_flags (widget);
    width = gtk_widget_get_width (widget);
    height = gtk_widget_get_height (widget);

    highlight = button_widget->priv->activatable &&
        panel_global_config_get_highlight_when_over () &&
        ((state_flags & GTK_STATE_FLAG_PRELIGHT) || gtk_widget_has_focus (widget));
    disabled = !button_widget->priv->activatable;

    graphene_matrix_init_identity (&brighten);
    graphene_vec4_init (&brighten_offset, 0.12f, 0.12f, 0.12f, 0.0f);
    graphene_matrix_init_from_float (&dim,
        (const float[]){ 0.6f, 0, 0, 0,
                         0, 0.6f, 0, 0,
                         0, 0, 0.6f, 0,
                         0, 0, 0, 1 });
    graphene_vec4_init (&dim_offset, 0.0f, 0.0f, 0.0f, 0.0f);

    gtk_snapshot_save (snapshot);
    if (highlight)
        gtk_snapshot_push_color_matrix (snapshot, &brighten, &brighten_offset);
    else if (disabled)
        gtk_snapshot_push_color_matrix (snapshot, &dim, &dim_offset);

    GTK_WIDGET_CLASS (button_widget_parent_class)->snapshot (widget, snapshot);

    if (highlight || disabled)
        gtk_snapshot_pop (snapshot);

    context = gtk_widget_get_style_context (widget);

    if (button_widget->priv->arrow) {
        int x, y;
        gdouble angle, size;
        GtkArrowType arrow_type;
        cairo_t *cr;
        GdkRGBA rgba;
        gdouble cx, cy;

        arrow_type = calc_arrow (button_widget->priv->orientation,
                                 width, height, &x, &y, &angle, &size);
        cx = x + size / 2.0;
        cy = y + size / 2.0;

        gtk_style_context_save (context);
        gtk_style_context_set_state (context, state_flags);
        gtk_style_context_get_color (context, &rgba);
        gtk_style_context_restore (context);

        cr = gtk_snapshot_append_cairo (snapshot, NULL);
        cairo_set_source_rgba (cr, rgba.red, rgba.green, rgba.blue, rgba.alpha);

        cairo_move_to (cr, cx - size/2, cy - size/2);
        switch (arrow_type) {
        case GTK_ARROW_UP:
            cairo_line_to (cr, cx + size/2, cy - size/2);
            cairo_line_to (cr, cx, cy + size/2);
            break;
        case GTK_ARROW_DOWN:
            cairo_line_to (cr, cx - size/2, cy + size/2);
            cairo_line_to (cr, cx + size/2, cy + size/2);
            cairo_line_to (cr, cx, cy - size/2);
            break;
        case GTK_ARROW_LEFT:
            cairo_line_to (cr, cx - size/2, cy + size/2);
            cairo_line_to (cr, cx + size/2, cy);
            cairo_line_to (cr, cx - size/2, cy - size/2);
            break;
        case GTK_ARROW_RIGHT:
            cairo_line_to (cr, cx + size/2, cy - size/2);
            cairo_line_to (cr, cx - size/2, cy);
            cairo_line_to (cr, cx + size/2, cy + size/2);
            break;
        }
        cairo_close_path (cr);
        cairo_fill (cr);
        cairo_destroy (cr);
    }

    if (button_widget->priv->dnd_highlight) {
        cairo_t *cr = gtk_snapshot_append_cairo (snapshot, NULL);

        cairo_set_line_width (cr, 1);
        cairo_set_source_rgb (cr, 0., 0., 0.);
        cairo_rectangle (cr, 0.5, 0.5, width - 1, height - 1);
        cairo_stroke (cr);

        cairo_destroy (cr);
    }

    gtk_snapshot_restore (snapshot);
}

static int
button_widget_cross_size (ButtonWidget *button_widget)
{
    GtkWidget *parent = gtk_widget_get_parent (GTK_WIDGET (button_widget));
    int size;

    if (button_widget->priv->orientation & PANEL_HORIZONTAL_MASK)
        size = parent ? gtk_widget_get_height (parent) : 0;
    else
        size = parent ? gtk_widget_get_width (parent) : 0;

    /* should get this value (50) from gsettings, user defined value
     * in properties of the panel (max_icon_size) OR use 48 */
    if ((button_widget->priv->orientation & PANEL_VERTICAL_MASK) && size > 50)
        size = 50;
    if (size < 0)
        size = 0;

    return size;
}

static void
button_widget_measure (GtkWidget        *widget,
                       GtkOrientation   orientation,
                       int              for_size,
                       int             *minimum,
                       int             *natural,
                       int             *minimum_baseline,
                       int             *natural_baseline)
{
    ButtonWidget *button_widget = BUTTON_WIDGET (widget);
    GtkWidget *parent;
    int size;

    parent = gtk_widget_get_parent (widget);

    if (orientation == GTK_ORIENTATION_HORIZONTAL) {
        if (button_widget->priv->orientation & PANEL_HORIZONTAL_MASK)
            size = parent ? MIN (gtk_widget_get_height (parent), 50) : 0;
        else
            size = parent ? gtk_widget_get_width (parent) : 0;
    } else {
        if (button_widget->priv->orientation & PANEL_HORIZONTAL_MASK)
            size = parent ? gtk_widget_get_height (parent) : 0;
        else
            size = parent ? MIN (gtk_widget_get_width (parent), 50) : 0;
    }

    *minimum = *natural = size;
    if (minimum_baseline) *minimum_baseline = -1;
    if (natural_baseline) *natural_baseline = -1;
}

static void
button_widget_size_allocate (GtkWidget *widget,
                             int        width,
                             int        height,
                             int        baseline)
{
    ButtonWidget *button_widget = BUTTON_WIDGET (widget);
    int           size;
    int           new_width = width;
    int           new_height = height;

    /* should get this value (50) from gsettings, user defined value in properties of the panel (max_icon_size) OR use 48?*/
    if (button_widget->priv->orientation & PANEL_HORIZONTAL_MASK) {
        if (height > 50)
            new_width = 50;
    }
    else {
        if (width > 50)
            new_height = 50;
    }

    GTK_WIDGET_CLASS (button_widget_parent_class)->size_allocate (widget,
                                                                   new_width,
                                                                   new_height,
                                                                   baseline);

    width = gtk_widget_get_width (widget);
    height = gtk_widget_get_height (widget);

    if (button_widget->priv->orientation & PANEL_HORIZONTAL_MASK)
        size = height;
    else
        size = width;

    if (size < 22)
        size = 16;
    else if (size < 24)
        size = 22;
    else if (size < 32)
        size = 24;
    else if (size < 48)
        size = 32;
    else
        size = 48;

    if (button_widget->priv->size != size) {
        button_widget->priv->size = size;

        button_widget_reload_icon (button_widget);
    }
}

static void
button_widget_activate (GtkButton *button)
{
    ButtonWidget *button_widget = BUTTON_WIDGET (button);

    if (!button_widget->priv->activatable)
        return;

    if (GTK_BUTTON_CLASS (button_widget_parent_class)->activate)
        GTK_BUTTON_CLASS (button_widget_parent_class)->activate (button);
}

static void
button_widget_pointer_enter (GtkEventControllerMotion *controller,
                             gdouble                   x,
                             gdouble                   y,
                             gpointer                  user_data)
{
    if (panel_global_config_get_highlight_when_over ())
        gtk_widget_queue_draw (GTK_WIDGET (user_data));
}

static void
button_widget_pointer_leave (GtkEventControllerMotion *controller,
                             gdouble                   x,
                             gdouble                   y,
                             gpointer                  user_data)
{
    if (panel_global_config_get_highlight_when_over ())
        gtk_widget_queue_draw (GTK_WIDGET (user_data));
}

static void
button_widget_init (ButtonWidget *button)
{
    button->priv = button_widget_get_instance_private (button);

    button->priv->icon_theme = NULL;
    button->priv->paintable  = NULL;

    button->priv->filename   = NULL;

    button->priv->orientation = PANEL_ORIENTATION_TOP;

    button->priv->size = 0;

    button->priv->activatable   = FALSE;
    button->priv->ignore_leave  = FALSE;
    button->priv->arrow         = FALSE;
    button->priv->dnd_highlight = FALSE;

    button->priv->scale_changed_handler = 0;

    button->priv->icon_picture = gtk_picture_new ();
    gtk_picture_set_content_fit (GTK_PICTURE (button->priv->icon_picture),
                                 GTK_CONTENT_FIT_CONTAIN);
    gtk_picture_set_can_shrink (GTK_PICTURE (button->priv->icon_picture), TRUE);
    gtk_button_set_child (GTK_BUTTON (button), button->priv->icon_picture);

    {
        GtkEventController *motion = gtk_event_controller_motion_new ();

        g_signal_connect (motion, "enter",
                          G_CALLBACK (button_widget_pointer_enter), button);
        g_signal_connect (motion, "leave",
                          G_CALLBACK (button_widget_pointer_leave), button);
        gtk_widget_add_controller (GTK_WIDGET (button), motion);
    }
}

static void
button_widget_class_init (ButtonWidgetClass *klass)
{
    GObjectClass *gobject_class   = (GObjectClass   *) klass;
    GtkWidgetClass *widget_class  = (GtkWidgetClass *) klass;
    GtkButtonClass *button_class  = (GtkButtonClass *) klass;

    gobject_class->finalize     = button_widget_finalize;
    gobject_class->get_property = button_widget_get_property;
    gobject_class->set_property = button_widget_set_property;

    widget_class->realize              = button_widget_realize;
    widget_class->unrealize            = button_widget_unrealize;
    widget_class->measure              = button_widget_measure;
    widget_class->size_allocate        = button_widget_size_allocate;
    widget_class->snapshot             = button_widget_snapshot;

    button_class->activate = button_widget_activate;

    g_object_class_install_property (
        gobject_class,
        PROP_ACTIVATABLE,
        g_param_spec_boolean ("activatable",
                              "Activatable",
                              "Whether the button is activatable",
                              TRUE,
                              G_PARAM_READWRITE | G_PARAM_CONSTRUCT));

    g_object_class_install_property (
        gobject_class,
        PROP_IGNORE_LEAVE,
        g_param_spec_boolean ("ignore-leave",
                              "Ignore leaving to not unhighlight the icon",
                              "Whether or not to unhighlight the icon when the cursor leaves it",
                              FALSE,
                              G_PARAM_READWRITE));

    g_object_class_install_property (
        gobject_class,
        PROP_HAS_ARROW,
        g_param_spec_boolean ("has-arrow",
                              "Has Arrow",
                              "Whether or not to draw an arrow indicator",
                              FALSE,
                              G_PARAM_READWRITE));

    g_object_class_install_property (
        gobject_class,
        PROP_DND_HIGHLIGHT,
        g_param_spec_boolean ("dnd-highlight",
                              "Drag and drop Highlight",
                              "Whether or not to highlight the icon during drag and drop",
                              FALSE,
                              G_PARAM_READWRITE));

    g_object_class_install_property (
        gobject_class,
        PROP_ORIENTATION,
        g_param_spec_enum ("orientation",
                           "Orientation",
                           "The ButtonWidget orientation",
                           PANEL_TYPE_ORIENTATION,
                           PANEL_ORIENTATION_TOP,
                           G_PARAM_READWRITE));

    g_object_class_install_property (
        gobject_class,
        PROP_ICON_NAME,
        g_param_spec_string ("icon-name",
                             "Icon Name",
                             "The desired icon for the ButtonWidget",
                             NULL,
                             G_PARAM_READWRITE));
}

GtkWidget *
button_widget_new (const char       *filename,
                   gboolean          arrow,
                   PanelOrientation  orientation)
{
    GtkWidget *retval;

    retval = g_object_new (BUTTON_TYPE_WIDGET,
                           "has-arrow", arrow,
                           "orientation", orientation,
                           "icon-name", filename,
                            NULL);

    return retval;
}

void
button_widget_set_activatable (ButtonWidget *button,
                               gboolean      activatable)
{
    g_return_if_fail (BUTTON_IS_WIDGET (button));

    activatable = activatable != FALSE;

    if (button->priv->activatable != activatable) {
        button->priv->activatable = (activatable != FALSE);

        if (gtk_widget_is_drawable (GTK_WIDGET (button)))
            gtk_widget_queue_draw (GTK_WIDGET (button));

        g_object_notify (G_OBJECT (button), "activatable");
    }
}

gboolean
button_widget_get_activatable (ButtonWidget *button)
{
    g_return_val_if_fail (BUTTON_IS_WIDGET (button), FALSE);

    return button->priv->activatable;
}

void
button_widget_set_icon_name (ButtonWidget *button,
                             const char   *icon_name)
{
    g_return_if_fail (BUTTON_IS_WIDGET (button));

    if (button->priv->filename && icon_name &&
        !strcmp (button->priv->filename, icon_name))
        return;

    if (button->priv->filename)
        g_free (button->priv->filename);

    button->priv->filename = g_strdup (icon_name);

    button_widget_reload_icon (button);

    g_object_notify (G_OBJECT (button), "icon-name");
}

const char *
button_widget_get_icon_name (ButtonWidget *button)
{
    g_return_val_if_fail (BUTTON_IS_WIDGET (button), NULL);

    return button->priv->filename;
}

void
button_widget_set_orientation (ButtonWidget     *button,
                               PanelOrientation  orientation)
{
    g_return_if_fail (BUTTON_IS_WIDGET (button));

    if (button->priv->orientation == orientation)
        return;

    button->priv->orientation = orientation;

    /* Force a re-scale */
    button->priv->size = -1;

    gtk_widget_queue_resize (GTK_WIDGET (button));

    g_object_notify (G_OBJECT (button), "orientation");
}

PanelOrientation
button_widget_get_orientation (ButtonWidget *button)
{
    g_return_val_if_fail (BUTTON_IS_WIDGET (button), 0);

    return button->priv->orientation;
}

void
button_widget_set_has_arrow (ButtonWidget *button,
                             gboolean      has_arrow)
{
    g_return_if_fail (BUTTON_IS_WIDGET (button));

    has_arrow = has_arrow != FALSE;

    if (button->priv->arrow == has_arrow)
        return;

    button->priv->arrow = (has_arrow != FALSE);

    gtk_widget_queue_draw (GTK_WIDGET (button));

    g_object_notify (G_OBJECT (button), "has-arrow");
}

gboolean
button_widget_get_has_arrow (ButtonWidget *button)
{
    g_return_val_if_fail (BUTTON_IS_WIDGET (button), FALSE);

    return button->priv->arrow;
}

void
button_widget_set_dnd_highlight (ButtonWidget *button,
                                 gboolean      dnd_highlight)
{
    g_return_if_fail (BUTTON_IS_WIDGET (button));

    dnd_highlight = dnd_highlight != FALSE;

    if (button->priv->dnd_highlight == dnd_highlight)
        return;

    button->priv->dnd_highlight = (dnd_highlight != FALSE);

    gtk_widget_queue_draw (GTK_WIDGET (button));

    g_object_notify (G_OBJECT (button), "dnd-highlight");
}

gboolean
button_widget_get_dnd_highlight (ButtonWidget *button)
{
    g_return_val_if_fail (BUTTON_IS_WIDGET (button), FALSE);

    return button->priv->dnd_highlight;
}

void
button_widget_set_ignore_leave (ButtonWidget *button,
                                gboolean      ignore_leave)
{
    g_return_if_fail (BUTTON_IS_WIDGET (button));

    ignore_leave = ignore_leave != FALSE;

    if (button->priv->ignore_leave == ignore_leave)
        return;

    button->priv->ignore_leave = (ignore_leave != FALSE);

    gtk_widget_queue_draw (GTK_WIDGET (button));

    g_object_notify (G_OBJECT (button), "ignore-leave");
}

gboolean
button_widget_get_ignore_leave (ButtonWidget *button)
{
    g_return_val_if_fail (BUTTON_IS_WIDGET (button), FALSE);

    return button->priv->ignore_leave;
}

GtkIconTheme *
button_widget_get_icon_theme (ButtonWidget *button)
{
    g_return_val_if_fail (BUTTON_IS_WIDGET (button), NULL);

    return button->priv->icon_theme;
}

GdkPaintable *
button_widget_get_paintable (ButtonWidget *button)
{
    g_return_val_if_fail (BUTTON_IS_WIDGET (button), NULL);

    return button->priv->paintable;
}
