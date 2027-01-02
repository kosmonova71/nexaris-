/*
 * nexarisapplets-gtk4-compat.h
 *
 * Mechanical GTK3 -> GTK4 compatibility helpers for the Caja GTK4 port.
 *
 * This header provides drop-in replacements for GTK3 APIs that have a
 * close GTK4 equivalent.  APIs with no equivalent (GtkUIManager,
 * GtkAction, GtkClipboard, GtkMenu, GdkWindow, drag & drop, ...)
 * are intentionally NOT shimmed here; they must be ported by hand.
 *
 * Include this AFTER <gtk/gtk.h> (it needs the GTK4 types).
 */

#ifndef NexarisAPPLETS_GTK4_COMPAT_H
#define NexarisAPPLETS_GTK4_COMPAT_H

#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <cairo-gobject.h>
#include <stdarg.h>

/* Caja is built without X11 support.  GTK4 defines GDK_WINDOWING_X11
 * when it has the X11 backend; undef it here so none of the
 * #ifdef GDK_WINDOWING_X11 code paths compile and this port never
 * references any libX11 symbol. */
#ifdef GDK_WINDOWING_X11
#undef GDK_WINDOWING_X11
#endif

G_BEGIN_DECLS

static inline gulong
nexarisapplets_compat_connect_draw (gpointer widget, GCallback callback, gpointer data);

/* ------------------------------------------------------------------ */
/* Guarded signal connection                                            */
/*                                                                      */
/* Several GTK3 signals still referenced by the port (drag_*,          */
/* selection_*, *_event leftovers) were removed in GTK4.  Connecting   */
/* them only produces "invalid signal" criticals, so route every       */
/* g_signal_connect* through a lookup: dead signals are skipped with a */
/* one-time warning instead of spamming the log.                        */
/* ------------------------------------------------------------------ */

static inline gboolean
nexarisapplets_compat_signal_exists (gpointer     instance,
                           const gchar *detailed_signal)
{
    char       name_buf[128];
    const char *sep;
    GType       type;

    if (instance == NULL)
        return FALSE;

    g_strlcpy (name_buf, detailed_signal, sizeof name_buf);
    sep = strstr (name_buf, "::");
    if (sep != NULL)
        * (char *) sep = '\0';

    type = G_OBJECT_TYPE (instance);
    return g_signal_lookup (name_buf, type) != 0;
}

static inline gulong
nexarisapplets_compat_signal_connect (gpointer     instance,
                            const gchar *detailed_signal,
                            GCallback    c_handler,
                            gpointer     data)
{
    if (strcmp (detailed_signal, "draw") == 0)
        return nexarisapplets_compat_connect_draw (instance, c_handler, data);
    if (!nexarisapplets_compat_signal_exists (instance, detailed_signal))
    {
        static GHashTable *warned;

        if (warned == NULL)
            warned = g_hash_table_new (g_str_hash, g_str_equal);
        if (g_hash_table_add (warned, (gpointer) detailed_signal))
            g_debug ("nexarisapplets-gtk4-compat: skipping connect of GTK3-only "
                     "signal '%s' (not present on GTK4 widgets)",
                     detailed_signal);
        return 0;
    }
    return g_signal_connect_data (instance, detailed_signal, c_handler,
                                  data, NULL, 0);
}
#undef g_signal_connect
#define g_signal_connect nexarisapplets_compat_signal_connect

static inline gulong
nexarisapplets_compat_signal_connect_after (gpointer     instance,
                                  const gchar *detailed_signal,
                                  GCallback    c_handler,
                                  gpointer     data)
{
    if (strcmp (detailed_signal, "draw") == 0)
        return nexarisapplets_compat_connect_draw (instance, c_handler, data);
    if (!nexarisapplets_compat_signal_exists (instance, detailed_signal))
        return 0;
    return g_signal_connect_data (instance, detailed_signal, c_handler,
                                  data, NULL, G_CONNECT_AFTER);
}
#undef g_signal_connect_after
#define g_signal_connect_after nexarisapplets_compat_signal_connect_after

static inline gulong
nexarisapplets_compat_signal_connect_swapped (gpointer     instance,
                                    const gchar *detailed_signal,
                                    GCallback    c_handler,
                                    gpointer     data)
{
    if (strcmp (detailed_signal, "draw") == 0)
        return nexarisapplets_compat_connect_draw (instance, c_handler, data);
    if (!nexarisapplets_compat_signal_exists (instance, detailed_signal))
        return 0;
    return g_signal_connect_data (instance, detailed_signal, c_handler,
                                  data, NULL, G_CONNECT_SWAPPED);
}
#undef g_signal_connect_swapped
#define g_signal_connect_swapped nexarisapplets_compat_signal_connect_swapped

static inline gulong
nexarisapplets_compat_signal_connect_object (gpointer      instance,
                                   const gchar  *detailed_signal,
                                   GCallback     c_handler,
                                   gpointer      gobject,
                                   GConnectFlags connect_flags)
{
    if (!nexarisapplets_compat_signal_exists (instance, detailed_signal))
        return 0;
    return (g_signal_connect_object) (instance, detailed_signal,
                                      c_handler, gobject, connect_flags);
}
#define g_signal_connect_object nexarisapplets_compat_signal_connect_object

static inline gulong
nexarisapplets_compat_signal_connect_data (gpointer      instance,
                                 const gchar  *detailed_signal,
                                 GCallback     c_handler,
                                 gpointer      data,
                                 GClosureNotify destroy_data,
                                 GConnectFlags connect_flags)
{
    if (strcmp (detailed_signal, "draw") == 0)
        return nexarisapplets_compat_connect_draw (instance, c_handler, data);
    if (!nexarisapplets_compat_signal_exists (instance, detailed_signal))
        return 0;
    return (g_signal_connect_data) (instance, detailed_signal, c_handler,
                                    data, destroy_data, connect_flags);
}
#define g_signal_connect_data nexarisapplets_compat_signal_connect_data

/* ------------------------------------------------------------------ */
/* GTK3 types removed in GTK4 - minimal stand-ins                       */
/* ------------------------------------------------------------------ */

/* GdkPoint was removed in GTK4 (GdkRectangle remains). */
#ifndef CAJA_GTK4_GDKPOINT
#define CAJA_GTK4_GDKPOINT
typedef struct {
    gint x;
    gint y;
} GdkPoint;
#endif

/* GdkScreen was removed; GdkDisplay is the closest equivalent. */
#ifndef CAJA_GTK4_GDKSCREEN
#define CAJA_GTK4_GDKSCREEN
typedef GdkDisplay GdkScreen;
#endif

/* GdkAtom was removed; content types are plain strings in GTK4. */
#ifndef CAJA_GTK4_GDKATOM
#define CAJA_GTK4_GDKATOM
typedef guint GdkAtom;
#endif

/* GdkWindow was removed; GdkSurface is the equivalent.  libnexaris-desktop
 * already provides the same alias; C11 allows the duplicate typedef. */
#ifndef CAJA_GTK4_GDKWINDOW
#define CAJA_GTK4_GDKWINDOW
typedef GdkSurface GdkWindow;
#endif

/* GTK3 widgets removed with no equivalent are kept as opaque types so
 * declarations still compile.  Functions taking them must be ported. */
#ifndef CAJA_GTK4_REMOVED_TYPES
typedef struct _GtkUIManager GtkUIManager;
typedef struct _GtkActionGroup GtkActionGroup;
typedef GtkWidget GtkMenu;
typedef GtkWidget GtkMenuShell;
typedef GtkWidget GtkMenuItem;
typedef GtkWidget GtkMenuBar;
typedef struct _GtkToolbar GtkToolbar;
typedef struct _GtkToolItem GtkToolItem;
typedef struct _GtkToolButton GtkToolButton;
typedef struct _GtkToggleToolButton GtkToggleToolButton;
typedef struct _GtkRadioToolButton GtkRadioToolButton;
typedef struct _GtkSeparatorToolItem GtkSeparatorToolItem;
typedef struct _GtkLayout GtkLayout;
typedef struct _GtkAlignment GtkAlignment;
typedef struct _GtkMisc GtkMisc;
typedef struct _GtkVPaned GtkVPaned;
typedef struct _GtkHPaned GtkHPaned;
typedef struct _GtkHandleBox GtkHandleBox;
typedef struct _GtkTable GtkTable;
typedef struct _GtkArrow GtkArrow;
typedef struct _GtkClipboard GtkClipboard;
typedef struct _GtkSocket GtkSocket;
typedef struct _GtkPlug GtkPlug;
typedef struct _GtkRuler GtkRuler;
typedef struct _GtkPreview GtkPreview;
typedef struct _GtkCurve GtkCurve;
typedef struct _GtkList GtkList;
typedef struct _GtkCList GtkCList;
#endif

/* GdkEvent subtypes were removed in GTK4 (GdkEvent is opaque with
 * accessor functions).  Minimal struct stand-ins keep event-handler
 * code compiling; they must be replaced by GdkEvent accessors or
 * GtkEventController ports before runtime use. */
#ifndef CAJA_GTK4_EVENT_TYPES
#define CAJA_GTK4_EVENT_TYPES

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    GdkDevice   *device;
    guint16      x_root;
    guint16      y_root;
} GdkEventAny;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    guint8       button;
    gdouble      x;
    gdouble      y;
    gdouble      x_root;
    gdouble      y_root;
    GdkDevice   *device;
    GdkDevice   *source_device;
    guint32      time_msec;
    /* GTK4: GtkGestureClick::n_press replaces GDK_2/3BUTTON_PRESS. */
    guint        n_press;
} GdkEventButton;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    guint        keyval;
    guint16      length;
    gchar        string[16];
    guint8       hardware_keycode;
    guint        group;
    GdkDevice   *device;
    guint32      time_msec;
} GdkEventKey;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    gdouble      x;
    gdouble      y;
    gdouble      x_root;
    gdouble      y_root;
    gdouble      pressure;
    gint16       axes[2];
    guint8       is_hint;
    GdkDevice   *device;
    guint32      time_msec;
} GdkEventMotion;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    GdkScrollDirection direction;
    gdouble      x;
    gdouble      y;
    gdouble      x_root;
    gdouble      y_root;
    GdkDevice   *device;
    guint32      time_msec;
    gdouble      delta_x;
    gdouble      delta_y;
} GdkEventScroll;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    GdkRectangle area;
    gint16       count;
} GdkEventExpose;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    gboolean     in;
} GdkEventFocus;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    gint16       x;
    gint16       y;
    gint16       width;
    gint16       height;
} GdkEventConfigure;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    GdkCrossingMode mode;
    GdkNotifyType detail;
    gint         subwindow_mode;
    guint16      x;
    guint16      y;
    guint16      x_root;
    guint16      y_root;
    GdkWindow   *focus;
    GdkDevice   *device;
} GdkEventCrossing;

typedef struct {
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    guint        state;
    gint         proximity;
    GdkDevice   *device;
} GdkEventProximity;
#endif /* CAJA_GTK4_EVENT_TYPES */

/* Recorded "current event" for gtk_get_current_event().  GTK3 let
 * activate-style handlers inspect the input event that triggered them
 * (e.g. middle-click on a menu item meaning "open in new tab").  The
 * menu compat layer records a synthetic button event here while it
 * emits "activate"; readers get a heap copy they must release with
 * gdk_event_free() (mapped to g_free() for compat events below). */
typedef struct {
    GdkEventButton event;
    gboolean       valid;
} CajaCompatActivationEvent;

/* Weak definition on purpose: the writer (gtk4-compat/
 * nexarisapplets-menu-compat.c) and the readers (src objects) are different
 * translation units, and a plain static would give each TU its own
 * copy.  The linker coalesces the per-TU weak definitions into one
 * shared instance. */
__attribute__ ((weak)) CajaCompatActivationEvent nexarisapplets_compat_activation_event =
    { { 0 }, FALSE };

static inline void
nexarisapplets_compat_set_activation_event (guint           button,
                                  GdkModifierType state)
{
    memset (&nexarisapplets_compat_activation_event.event, 0,
            sizeof (nexarisapplets_compat_activation_event.event));
    nexarisapplets_compat_activation_event.event.type = GDK_BUTTON_RELEASE;
    nexarisapplets_compat_activation_event.event.button = (guint8) button;
    nexarisapplets_compat_activation_event.event.state = state;
    nexarisapplets_compat_activation_event.event.time =
        (guint32) (g_get_monotonic_time () / 1000);
    nexarisapplets_compat_activation_event.event.time_msec =
        nexarisapplets_compat_activation_event.event.time;
    nexarisapplets_compat_activation_event.valid = TRUE;
}

static inline void
nexarisapplets_compat_clear_activation_event (void)
{
    nexarisapplets_compat_activation_event.valid = FALSE;
}

/* ------------------------------------------------------------------ */
/* Removed GDK types                                                    */
/* ------------------------------------------------------------------ */

/* GdkPoint and GdkScreen are provided by the guarded typedefs near the
 * top of this header (CAJA_GTK4_GDKPOINT / CAJA_GTK4_GDKSCREEN). */

/* GtkShadowType was removed in GTK4 (widget shadows are gone).  Keep the
 * enum so GTK3-style call sites still compile; values are ignored. */
typedef enum
{
    GTK_SHADOW_NONE,
    GTK_SHADOW_IN,
    GTK_SHADOW_OUT,
    GTK_SHADOW_ETCHED_IN,
    GTK_SHADOW_ETCHED_OUT
} GtkShadowType;

/* GTK4 removed the GtkContainer type and GTK_CONTAINER()/GTK_IS_CONTAINER()
 * macros; containers are plain GtkWidgets with their own child API.
 * These macros keep GTK3-style casts compiling: the cast is a no-op and
 * the type check accepts anything (per-type dispatch happens inside
 * nexarisapplets_compat_container_add). */
#ifndef GTK_CONTAINER
#define GTK_CONTAINER(widget) ((widget))
#define GTK_IS_CONTAINER(widget) (TRUE)
/* GtkContainer the *type* is gone too; alias it to GtkWidget so GTK3
 * declarations like `GtkContainer *c` still compile. */
typedef GtkWidget GtkContainer;
#endif

/* ------------------------------------------------------------------ */
/* Visibility                                                           */
/* ------------------------------------------------------------------ */

/* GTK4 widgets are visible by default; gtk_widget_show()/show_all() are
 * gone.  gtk_widget_set_visible() covers all cases. */
#define gtk_widget_show(w)          gtk_widget_set_visible ((w), TRUE)
#define gtk_widget_show_all(w)      gtk_widget_set_visible ((w), TRUE)
#define gtk_widget_show_now(w)      gtk_widget_set_visible ((w), TRUE)
#define gtk_widget_hide(w)          gtk_widget_set_visible ((w), FALSE)

/* ------------------------------------------------------------------ */
/* Widget destruction                                                   */
/* ------------------------------------------------------------------ */

/* gtk_widget_destroy() is gone.  For toplevels use gtk_window_destroy(),
 * for ordinary widgets gtk_widget_unparent() (which also drops the
 * parent-held reference, matching destroy semantics for child widgets). */
static inline void
nexarisapplets_compat_widget_destroy (GtkWidget *widget)
{
    if (widget == NULL)
        return;

    if (GTK_IS_WINDOW (widget))
        gtk_window_destroy (GTK_WINDOW (widget));
    else
        gtk_widget_unparent (widget);
}

#define gtk_widget_destroy nexarisapplets_compat_widget_destroy

/* ------------------------------------------------------------------ */
/* Containers                                                           */
/* ------------------------------------------------------------------ */

/* gtk_container_add() is gone; every GTK4 container has its own setter.
 * Dispatch on the runtime type for the common cases.  Containers that
 * need an argument we cannot infer (GtkPaned side, GtkGrid coordinates,
 * GtkFixed position) emit a warning so they can be fixed by hand. */
static inline void
nexarisapplets_compat_container_add (gpointer container, gpointer child)
{
    g_return_if_fail (container != NULL);
    g_return_if_fail (child != NULL);

    GtkWidget *cwidget = GTK_WIDGET (container);
    GtkWidget *cchild = GTK_WIDGET (child);

    if (GTK_IS_WINDOW (container))
        gtk_window_set_child (GTK_WINDOW (container), cchild);
    else if (GTK_IS_BOX (container))
        gtk_box_append (GTK_BOX (container), cchild);
    else if (GTK_IS_BUTTON (container))
        gtk_button_set_child (GTK_BUTTON (container), cchild);
    else if (GTK_IS_CHECK_BUTTON (container))
        gtk_check_button_set_child (GTK_CHECK_BUTTON (container), cchild);
    else if (GTK_IS_TOGGLE_BUTTON (container))
        g_object_set (container, "child", cchild, NULL);
    else if (GTK_IS_SCROLLED_WINDOW (container))
        gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (container), cchild);
    else if (GTK_IS_VIEWPORT (container))
        gtk_viewport_set_child (GTK_VIEWPORT (container), cchild);
    else if (GTK_IS_OVERLAY (container))
        gtk_overlay_set_child (GTK_OVERLAY (container), cchild);
    else if (GTK_IS_NOTEBOOK (container))
        gtk_notebook_append_page (GTK_NOTEBOOK (container), cchild, NULL);
    else if (GTK_IS_REVEALER (container))
        gtk_revealer_set_child (GTK_REVEALER (container), cchild);
    else if (GTK_IS_CENTER_BOX (container))
        gtk_center_box_set_center_widget (GTK_CENTER_BOX (container), cchild);
    else if (GTK_IS_ASPECT_FRAME (container))
        gtk_aspect_frame_set_child (GTK_ASPECT_FRAME (container), cchild);
    else if (GTK_IS_FRAME (container))
        gtk_frame_set_child (GTK_FRAME (container), cchild);
    else if (GTK_IS_EXPANDER (container))
        gtk_expander_set_child (GTK_EXPANDER (container), cchild);
    else if (GTK_IS_FIXED (container))
        gtk_fixed_put (GTK_FIXED (container), cchild, 0, 0);
    else if (GTK_IS_GRID (container))
        gtk_grid_attach (GTK_GRID (container), cchild, 0, 0, 1, 1);
    else if (GTK_IS_PANED (container))
        g_critical ("nexarisapplets-gtk4-compat: gtk_container_add on GtkPaned needs "
                    "gtk_paned_set_{start,end}_child - fix by hand");
    else
        gtk_widget_set_parent (cchild, cwidget);
}

#define gtk_container_add nexarisapplets_compat_container_add

/* gtk_container_remove() -> unparent */
#define gtk_container_remove(container, child) gtk_widget_unparent (child)

/* ------------------------------------------------------------------ */
/* GtkTreeView CSS workaround                                            */
/* ------------------------------------------------------------------ */

/* GTK <= 4.24 GtkTreeView bug: column header buttons are widget children
 * of the tree view, but their CSS nodes are deliberately reparented under
 * the internal "header" CSS node (gtk_tree_view_update_button_position).
 * When GTK later parents another widget to the tree view — the
 * interactive-search popover in gtk_tree_view_ensure_interactive_directory
 * or a cell-editing widget via gtk_tree_view_put — gtk_widget_set_parent()
 * inserts the new widget's CSS node after the last widget child's CSS node
 * and asserts previous_sibling->parent == parent.  That fails for the
 * column buttons, producing a Gtk-CRITICAL (and an abort under
 * G_DEBUG=fatal-criticals).
 *
 * Workaround: parent a hidden, non-focusable widget to the tree view BEFORE
 * any columns are added.  Column buttons are prepended via
 * gtk_widget_insert_after (..., NULL), so this widget remains the last
 * widget child; its CSS node stays a direct child of the tree view's CSS
 * node, satisfying the assertion.  Must be called before the first
 * gtk_tree_view_append/insert_column(). */
static inline void
nexarisapplets_compat_tree_view_avoid_css_assert (GtkWidget *tree_view)
{
    GtkWidget *dummy = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);

    gtk_widget_set_visible (dummy, FALSE);
    gtk_widget_set_focusable (dummy, FALSE);
    gtk_widget_set_parent (dummy, tree_view);
}

/* ------------------------------------------------------------------ */
/* GtkBox packing                                                       */
/* ------------------------------------------------------------------ */

/* gtk_box_pack_start()/gtk_box_pack_end() are gone.  Map onto
 * gtk_box_append() + expand/alignment approximations.
 *
 * NOTE: gtk_box_pack_end() loses its end-anchoring; sites that rely on
 * right/bottom packing must be reviewed individually (there are only a
 * handful). */
static inline void
nexarisapplets_compat_box_pack (GtkBox       *box,
                      GtkWidget    *child,
                      gboolean      expand,
                      gboolean      fill,
                      guint         padding)
{
    GtkOrientation orient = gtk_orientable_get_orientation (GTK_ORIENTABLE (box));

    gtk_box_append (box, child);

    if (padding > 0)
    {
        if (orient == GTK_ORIENTATION_HORIZONTAL)
        {
            gtk_widget_set_margin_start (child, padding);
            gtk_widget_set_margin_end   (child, padding);
        }
        else
        {
            gtk_widget_set_margin_top    (child, padding);
            gtk_widget_set_margin_bottom (child, padding);
        }
    }

    if (orient == GTK_ORIENTATION_HORIZONTAL)
    {
        gtk_widget_set_hexpand (child, expand);
        gtk_widget_set_halign (child, fill ? GTK_ALIGN_FILL : GTK_ALIGN_CENTER);
    }
    else
    {
        gtk_widget_set_vexpand (child, expand);
        gtk_widget_set_valign (child, fill ? GTK_ALIGN_FILL : GTK_ALIGN_CENTER);
    }
}

#define gtk_box_pack_start(box, child, expand, fill, padding) \
    nexarisapplets_compat_box_pack ((box), (child), (expand), (fill), (padding))
#define gtk_box_pack_end(box, child, expand, fill, padding) \
    nexarisapplets_compat_box_pack ((box), (child), (expand), (fill), (padding))

/* ------------------------------------------------------------------ */
/* GtkPaned                                                             */
/* ------------------------------------------------------------------ */

/* gtk_paned_pack1()/pack2() had resize/shrink args that no longer map.
 * The child position must be inferred at the call site; this default
 * puts the child on the start side. */
#define gtk_paned_pack1(paned, child, resize, shrink) \
    gtk_paned_set_start_child ((paned), (child))
#define gtk_paned_pack2(paned, child, resize, shrink) \
    gtk_paned_set_end_child ((paned), (child))
#define gtk_paned_get_child1(paned) gtk_paned_get_start_child (paned)
#define gtk_paned_get_child2(paned) gtk_paned_get_end_child (paned)

/* ------------------------------------------------------------------ */
/* Misc                                                                 */
/* ------------------------------------------------------------------ */

/* gtk_misc_set_alignment() -> halign/valign */
static inline GtkAlign
nexarisapplets_compat_align (gfloat alignment)
{
    if (alignment <= 0.0f)
        return GTK_ALIGN_START;
    if (alignment >= 1.0f)
        return GTK_ALIGN_END;
    return GTK_ALIGN_CENTER;
}

static inline void
nexarisapplets_compat_misc_set_alignment (GtkWidget *widget,
                                gfloat     xalign,
                                gfloat     yalign)
{
    gtk_widget_set_halign (widget, nexarisapplets_compat_align (xalign));
    gtk_widget_set_valign (widget, nexarisapplets_compat_align (yalign));
}

#define gtk_misc_set_alignment nexarisapplets_compat_misc_set_alignment

/* ------------------------------------------------------------------ */
/* GtkLabel                                                             */
/* ------------------------------------------------------------------ */

#define gtk_label_set_line_wrap(label, wrap) \
    gtk_label_set_wrap ((label), (wrap))
#define gtk_label_set_line_wrap_mode(label, wrap_mode) \
    gtk_label_set_wrap_mode ((label), (wrap_mode))

/* ------------------------------------------------------------------ */
/* GtkEntry / GtkEditable                                               */
/* ------------------------------------------------------------------ */

#define gtk_entry_set_text(entry, text) \
    gtk_editable_set_text (GTK_EDITABLE (entry), (text))
#define gtk_entry_get_text(entry) \
    gtk_editable_get_text (GTK_EDITABLE (entry))
#define gtk_entry_set_width_chars(entry, nchars) \
    gtk_editable_set_width_chars (GTK_EDITABLE (entry), (nchars))

/* ------------------------------------------------------------------ */
/* GtkIconTheme                                                          */
/* ------------------------------------------------------------------ */

/* gtk_icon_theme_get_default() -> per-display icon theme */
#define gtk_icon_theme_get_default() \
    gtk_icon_theme_get_for_display (gdk_display_get_default ())

/* ------------------------------------------------------------------ */
/* GtkWindow helpers                                                     */
/* ------------------------------------------------------------------ */

/* gtk_window_get_screen()/gtk_widget_get_screen() -> default display */
#define gtk_window_get_screen(window) \
    gdk_display_get_default ()
#define gtk_widget_get_screen(widget) \
    gdk_display_get_default ()

/* gtk_widget_get_toplevel() -> nearest GtkWindow ancestor */
static inline GtkWidget *
nexarisapplets_compat_widget_get_toplevel (GtkWidget *widget)
{
    GtkWidget *toplevel = gtk_widget_get_ancestor (widget, GTK_TYPE_WINDOW);
    GtkRoot *root;

    if (toplevel != NULL)
        return toplevel;

    root = gtk_widget_get_root (widget);
    /* GtkRoot is implemented by GtkWindow (a GtkWidget) in practice */
    return root != NULL ? (GtkWidget *) root : widget;
}
#define gtk_widget_get_toplevel nexarisapplets_compat_widget_get_toplevel

/* gtk_widget_queue_draw_area() -> whole-widget redraw (approximation) */
#define gtk_widget_queue_draw_area(widget, x, y, width, height) \
    gtk_widget_queue_draw (widget)

/* gtk_main_iteration*() were removed; g_main_iteration() is the
 * equivalent. */
#define gtk_main_iteration()          g_main_iteration (FALSE)
#define gtk_main_iteration_do(block)  do { if (block) g_main_iteration (TRUE); else g_main_iteration (FALSE); } while (0)

/* ------------------------------------------------------------------ */
/* GtkSettings                                                           */
/* ------------------------------------------------------------------ */

#define gtk_settings_get_for_screen(screen) gtk_settings_get_default ()

/* ------------------------------------------------------------------ */
/* GtkDialog::run replacement                                            */
/* ------------------------------------------------------------------ */

/* gtk_dialog_run() is gone.  GTK4 dialogs are asynchronous; emulate the
 * old synchronous behaviour with a nested main loop.  The dialog is made
 * modal and presented, then a GMainLoop runs until "response" is emitted.
 * DELETE_EVENT cannot occur in GTK4 (windows are closed via
 * "close-request" instead), so callers checking for it will simply never
 * see it. */
typedef struct
{
    int       response;
    GMainLoop *loop;
} CajaDialogRunData;

static inline void
nexarisapplets_compat_dialog_run_response_cb (GtkDialog *dialog,
                                    int        response_id,
                                    gpointer   user_data)
{
    CajaDialogRunData *data = user_data;

    data->response = response_id;
    g_main_loop_quit (data->loop);
}

static inline int
nexarisapplets_gtk4_dialog_run (GtkDialog *dialog)
{
    CajaDialogRunData data;
    gulong handler_id;

    g_return_val_if_fail (GTK_IS_DIALOG (dialog), GTK_RESPONSE_NONE);

    data.response = GTK_RESPONSE_NONE;
    data.loop = g_main_loop_new (NULL, FALSE);

    gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
    gtk_window_present (GTK_WINDOW (dialog));

    handler_id = g_signal_connect (dialog, "response",
                                   G_CALLBACK (nexarisapplets_compat_dialog_run_response_cb),
                                   &data);
    g_main_loop_run (data.loop);
    g_signal_handler_disconnect (dialog, handler_id);
    g_main_loop_unref (data.loop);

    return data.response;
}

#define gtk_dialog_run nexarisapplets_gtk4_dialog_run

/* GtkColorChooser's get_rgba/set_rgba convenience wrappers were
 * deprecated in GTK 4.10.  Call the vfuncs on the interface directly so
 * the port stays warning-free. */
static inline void
nexarisapplets_color_chooser_set_rgba (GtkColorChooser *chooser,
                                      const GdkRGBA   *color)
{
    GtkColorChooserInterface *iface = GTK_COLOR_CHOOSER_GET_IFACE (chooser);

    iface->set_rgba (chooser, color);
}

static inline void
nexarisapplets_color_chooser_get_rgba (GtkColorChooser *chooser,
                                      GdkRGBA         *color)
{
    GtkColorChooserInterface *iface = GTK_COLOR_CHOOSER_GET_IFACE (chooser);

    iface->get_rgba (chooser, color);
}

/* GtkDialog is deprecated in GTK 4.10.  These wrappers keep the call
 * sites warning-free while preserving the GTK3 button/behavior. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

static inline GtkWidget *
nexarisapplets_dialog_new_with_buttons (const char  *title,
                                       GtkWindow   *parent,
                                       GtkDialogFlags flags,
                                       const char  *first_text,
                                       int          first_response,
                                       ...)
{
    va_list ap;
    GtkWidget *dialog = gtk_dialog_new ();
    const char *text;
    int response;
    int last_response = first_response;

    gtk_window_set_title (GTK_WINDOW (dialog), title);
    gtk_window_set_modal (GTK_WINDOW (dialog), !!(flags & GTK_DIALOG_MODAL));
    gtk_window_set_destroy_with_parent (GTK_WINDOW (dialog),
                                       !!(flags & GTK_DIALOG_DESTROY_WITH_PARENT));
    if (parent != NULL)
        gtk_window_set_transient_for (GTK_WINDOW (dialog), parent);

    gtk_dialog_add_button (GTK_DIALOG (dialog), first_text, first_response);

    va_start (ap, first_response);
    while ((text = va_arg (ap, const char *)) != NULL) {
        response = va_arg (ap, int);
        gtk_dialog_add_button (GTK_DIALOG (dialog), text, response);
        last_response = response;
    }
    va_end (ap);

    gtk_dialog_set_default_response (GTK_DIALOG (dialog), last_response);
    return dialog;
}

static inline void
nexarisapplets_dialog_set_default_response (GtkDialog *dialog, int response)
{
    gtk_dialog_set_default_response (dialog, response);
}

static inline void
nexarisapplets_dialog_response (GtkDialog *dialog, int response)
{
    gtk_dialog_response (dialog, response);
}

#pragma GCC diagnostic pop

/* GtkComboBox/GtkMessageDialog are deprecated in GTK 4.10.  The widgets
 * are still used (including from .ui files), so keep the deprecated
 * call sites warning-free with thin wrappers. */
static inline gboolean
nexarisapplets_combo_box_get_active (GtkComboBox *combo)
{
    gboolean active;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    active = gtk_combo_box_get_active (combo);
#pragma GCC diagnostic pop

    return active;
}

static inline void
nexarisapplets_combo_box_set_active (GtkComboBox *combo, int index)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    gtk_combo_box_set_active (combo, index);
#pragma GCC diagnostic pop
}

static inline GtkWidget *
nexarisapplets_message_dialog_error (const char *message)
{
    GtkWidget *dialog;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    dialog = gtk_message_dialog_new (NULL, 0, GTK_MESSAGE_ERROR,
                                     GTK_BUTTONS_OK, "%s", message);
#pragma GCC diagnostic pop

    return dialog;
}

/* Show a non-blocking error/information dialog using GtkAlertDialog. */
static inline void
nexarisapplets_show_error (GtkWindow *parent, const char *summary, const char *detail)
{
    GtkAlertDialog *dialog = gtk_alert_dialog_new (summary);

    if (detail != NULL)
        gtk_alert_dialog_set_detail (dialog, detail);

    gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);

    if (parent != NULL)
        gtk_window_set_transient_for (GTK_WINDOW (dialog), parent);

    gtk_alert_dialog_show (dialog, parent);
}

/* ------------------------------------------------------------------ */
/* GTK main loop                                                        */
/* ------------------------------------------------------------------ */

/* GTK4 removed gtk_init(argc, argv), gtk_main(), gtk_main_quit() and
 * gtk_main_level().  gtk_init() takes no arguments in GTK4.  For the
 * remaining gtk_main()/gtk_main_quit() users (mostly tests and small
 * tools) provide a minimal GMainLoop-backed equivalent. */
#undef gtk_init
#define gtk_init(...) gtk_init ()

static GMainLoop *nexarisapplets_compat_main_loop;

static inline void
nexarisapplets_compat_gtk_main (void)
{
    nexarisapplets_compat_main_loop = g_main_loop_new (NULL, FALSE);
    g_main_loop_run (nexarisapplets_compat_main_loop);
    g_main_loop_unref (nexarisapplets_compat_main_loop);
    nexarisapplets_compat_main_loop = NULL;
}
#define gtk_main nexarisapplets_compat_gtk_main

static inline void
nexarisapplets_compat_gtk_main_quit (void)
{
    if (nexarisapplets_compat_main_loop != NULL)
        g_main_loop_quit (nexarisapplets_compat_main_loop);
}
#define gtk_main_quit nexarisapplets_compat_gtk_main_quit

static inline guint
nexarisapplets_compat_gtk_main_level (void)
{
    return (nexarisapplets_compat_main_loop != NULL &&
            g_main_loop_is_running (nexarisapplets_compat_main_loop)) ? 1 : 0;
}
#define gtk_main_level nexarisapplets_compat_gtk_main_level

/* GtkWindow "destroy" signal was removed; "close-request" is emitted
 * when the user (or gtk_window_close()) asks to close the window.
 * Handlers connected with g_signal_connect() to "destroy" should be
 * re-connected to "close-request" by hand; the handler must return
 * FALSE so the close proceeds. */
#define GTK_WINDOW_DESTROY_SIGNAL "close-request"

/* ------------------------------------------------------------------ */
/* More mechanical GTK3 -> GTK4 shims                                   */
/* ------------------------------------------------------------------ */

/* gtk_widget_new() -> g_object_new(); identical varargs convention. */
#define gtk_widget_new g_object_new

/* gtk_container_set_border_width() has no GTK4 equivalent (no container
 * borders).  ApproxiNexaris by adding the border width as margins on the
 * container's children.  TODO: review call sites for exact padding. */
static inline void
nexarisapplets_compat_container_set_border_width (GtkWidget *container,
                                        gint       border_width)
{
    GtkWidget *child;

    g_return_if_fail (container != NULL);

    for (child = gtk_widget_get_first_child (container);
         child != NULL;
         child = gtk_widget_get_next_sibling (child))
    {
        gtk_widget_set_margin_top    (child, gtk_widget_get_margin_top (child) + border_width);
        gtk_widget_set_margin_bottom (child, gtk_widget_get_margin_bottom (child) + border_width);
        gtk_widget_set_margin_start  (child, gtk_widget_get_margin_start (child) + border_width);
        gtk_widget_set_margin_end    (child, gtk_widget_get_margin_end (child) + border_width);
    }
}

#define gtk_container_set_border_width(container, border_width) \
    nexarisapplets_compat_container_set_border_width (GTK_WIDGET (container), (border_width))

/* gtk_container_foreach() -> iterate children manually. */
typedef void (*GtkCallbackShim) (GtkWidget *widget, gpointer user_data);
typedef GtkCallbackShim GtkCallback; /* GTK3 name used by callers */

/* gtk_container_get_children() -> build a GList manually (widgets are
 * not reffed, matching GTK3 semantics: free with g_list_free()). */
static inline GList *
nexarisapplets_compat_container_get_children (GtkWidget *container)
{
    GList    *children = NULL;
    GtkWidget *child;

    g_return_val_if_fail (container != NULL, NULL);

    for (child = gtk_widget_get_first_child (container);
         child != NULL;
         child = gtk_widget_get_next_sibling (child))
        children = g_list_prepend (children, child);

    return g_list_reverse (children);
}

#define gtk_container_get_children(container) \
    nexarisapplets_compat_container_get_children (GTK_WIDGET (container))

/* gtk_box_reorder_child() -> unparent then re-insert at the desired
 * position (index counts from the start, -1 = append). */
static inline void
nexarisapplets_compat_box_reorder_child (GtkBox    *box,
                               GtkWidget *child,
                               gint       position)
{
    GtkWidget *sibling = NULL;
    GtkWidget *iter;
    gint       i;

    g_return_if_fail (GTK_IS_BOX (box));
    g_return_if_fail (child != NULL);

    /* gtk_widget_unparent() drops the parent's reference; if that was
     * the last one the widget is finalized on the spot.  Hold a
     * temporary reference across the move. */
    g_object_ref (child);

    if (position < 0)
    {
        gtk_widget_unparent (child);
        gtk_box_append (box, child);
        g_object_unref (child);
        return;
    }

    /* Find the widget currently at @position; insert before it. */
    i = 0;
    for (iter = gtk_widget_get_first_child (GTK_WIDGET (box));
         iter != NULL;
         iter = gtk_widget_get_next_sibling (iter))
    {
        if (iter == child)
            continue;
        if (i == position)
        {
            sibling = iter;
            break;
        }
        i++;
    }

    gtk_widget_unparent (child);
    if (sibling != NULL)
    {
        /* No insert-before in GTK4; insert after the previous sibling,
         * or prepend when there is none. */
        GtkWidget *prev = gtk_widget_get_prev_sibling (sibling);
        if (prev != NULL)
            gtk_box_insert_child_after (box, child, prev);
        else
            gtk_box_prepend (box, child);
    }
    else
        gtk_box_append (box, child);

    g_object_unref (child);
}

#define gtk_box_reorder_child(box, child, position) \
    nexarisapplets_compat_box_reorder_child ((box), (child), (position))

static inline void
nexarisapplets_compat_container_foreach (GtkWidget *container,
                               GtkCallbackShim func,
                               gpointer    user_data)
{
    GtkWidget *child;

    g_return_if_fail (container != NULL);

    for (child = gtk_widget_get_first_child (container);
         child != NULL;
         child = gtk_widget_get_next_sibling (child))
        func (child, user_data);
}

#define gtk_container_foreach(container, func, user_data) \
    nexarisapplets_compat_container_foreach (GTK_WIDGET (container), (func), (user_data))

/* GtkBin was removed in GTK4; most bins were replaced by
 * *_set_child()/get_child() on the concrete widget. */
#ifndef GTK_BIN
#define GTK_BIN(widget) ((widget))
#endif

/* GTK4: GtkToggleButton and GtkCheckButton are NOT GtkButton
 * subclasses — the gtk_button_* setters reject them.  All three
 * button families expose a "child" property; GtkButton/GtkCheckButton
 * additionally have dedicated setters. */
static inline void
nexarisapplets_compat_button_set_child (gpointer button, gpointer child)
{
    GtkWidget *bw = GTK_WIDGET (button);
    GtkWidget *cw = GTK_WIDGET (child);

    if (GTK_IS_BUTTON (bw))
        gtk_button_set_child (GTK_BUTTON (bw), cw);
    else if (GTK_IS_CHECK_BUTTON (bw))
        gtk_check_button_set_child (GTK_CHECK_BUTTON (bw), cw);
    else if (GTK_IS_TOGGLE_BUTTON (bw))
        g_object_set (bw, "child", cw, NULL);
    else
        gtk_widget_set_parent (cw, bw);
}

static inline GtkWidget *
nexarisapplets_compat_button_get_child (gpointer button)
{
    GtkWidget *bw = GTK_WIDGET (button);

    if (GTK_IS_BUTTON (bw))
        return gtk_button_get_child (GTK_BUTTON (bw));
    if (GTK_IS_CHECK_BUTTON (bw))
        return gtk_check_button_get_child (GTK_CHECK_BUTTON (bw));
    if (GTK_IS_TOGGLE_BUTTON (bw))
    {
        GtkWidget *child = NULL;
        g_object_get (bw, "child", &child, NULL);
        return child;
    }
    return gtk_widget_get_first_child (bw);
}

static inline GtkWidget *
nexarisapplets_compat_bin_get_child (gpointer bin)
{
    GtkWidget *widget = GTK_WIDGET (bin);
    if (widget == NULL)
        return NULL;

    /* GtkToggleButton is a GtkButton subclass in GTK4; GtkCheckButton is
     * a sibling — cover both. */
    if (GTK_IS_BUTTON (widget) || GTK_IS_CHECK_BUTTON (widget))
        return nexarisapplets_compat_button_get_child (widget);
    if (GTK_IS_FRAME (widget))
        return gtk_frame_get_child (GTK_FRAME (widget));
    if (GTK_IS_EXPANDER (widget))
        return gtk_expander_get_child (GTK_EXPANDER (widget));
    if (GTK_IS_CENTER_BOX (widget))
        return gtk_center_box_get_center_widget (GTK_CENTER_BOX (widget));
    if (GTK_IS_OVERLAY (widget))
        return gtk_overlay_get_child (GTK_OVERLAY (widget));
    if (GTK_IS_VIEWPORT (widget))
        return gtk_viewport_get_child (GTK_VIEWPORT (widget));
    if (GTK_IS_SCROLLED_WINDOW (widget))
        return gtk_scrolled_window_get_child (GTK_SCROLLED_WINDOW (widget));

    return gtk_widget_get_first_child (widget);
}

#define gtk_bin_get_child nexarisapplets_compat_bin_get_child

/* GtkEventBox was removed in GTK4 (use GtkGesture* or plain widgets).
 * Return a plain vertical box; event handling must be ported. */
#define gtk_event_box_new() gtk_box_new (GTK_ORIENTATION_VERTICAL, 0)

/* Widget shadows were removed in GTK4; ignore the shadow type. */
#define gtk_frame_set_shadow_type(frame, shadow_type) ((void) 0)
#define gtk_frame_get_shadow_type(frame) GTK_SHADOW_NONE

/* GtkWindow icons are now a single icon name; keep the GTK3 entry
 * points compiling. */
#define gtk_window_get_icon(window) NULL
static inline void
nexarisapplets_compat_window_set_icon_list (GtkWindow *window,
                                  GList    *icon_list)
{
    (void) window;
    (void) icon_list;
    /* TODO: GTK4 - set via gtk_window_set_icon_name() if needed */
}
static inline void
nexarisapplets_compat_window_set_icon (GtkWindow  *window,
                             GdkPixbuf  *pixbuf)
{
    (void) window;
    (void) pixbuf;
    /* TODO: GTK4 - icons are icon names, not pixbufs */
}
#define gtk_window_set_icon_list nexarisapplets_compat_window_set_icon_list
#define gtk_window_set_icon      nexarisapplets_compat_window_set_icon

/* GtkWindow "screen" -> "display" (GdkScreen is already aliased to
 * GdkDisplay in this header). */
#define gtk_window_set_screen(window, screen) \
    gtk_window_set_display ((window), (GdkDisplay *) (screen))

/* gtk_show_uri_on_window() -> gtk_show_uri() (GTK4 dropped the
 * _on_window variant; the parent argument is already a GtkWindow). */
/* gtk_show_uri_on_window() accepted an optional trailing GError** in
 * GTK3-style callers; GTK4's gtk_show_uri() has no error out-param.
 * Variadic shim accepts both arities and always reports success —
 * TODO: propagate launch errors properly. */
static inline gboolean
nexarisapplets_compat_show_uri_on_window (GtkWindow  *parent,
                                const char *uri,
                                guint32     timestamp,
                                ...)
{
    GtkUriLauncher *launcher = gtk_uri_launcher_new (uri);
    gtk_uri_launcher_launch (launcher, parent, NULL, NULL, NULL);
    g_object_unref (launcher);
    return TRUE;
}

#define gtk_show_uri_on_window nexarisapplets_compat_show_uri_on_window

/* gtk_get_current_event_time() has no GTK4 equivalent; GDK_CURRENT_TIME
 * (0) means "no timestamp". */
#define gtk_get_current_event_time() GDK_CURRENT_TIME

/* GtkReliefStyle/gtk_button_set_relief() were removed in GTK4
 * (buttons are flat by default). */
typedef enum
{
    GTK_RELIEF_NONE,
    GTK_RELIEF_NORMAL,
    GTK_RELIEF_START,
    GTK_RELIEF_END,
    GTK_RELIEF_CENTER
} GtkReliefStyle;

static inline void
nexarisapplets_button_set_relief (GtkButton  *button,
                                 GtkReliefStyle relief)
{
    g_return_if_fail (GTK_IS_BUTTON (button));
    g_return_if_fail (relief == GTK_RELIEF_NONE ||
                      relief == GTK_RELIEF_NORMAL);
}
#define gtk_button_set_relief(button, relief) \
    nexarisapplets_button_set_relief ((GtkButton *) (button), (GtkReliefStyle) (relief))

/* gdk_gdk_atom / gtk_icon_size enums removed in GTK4 */
#ifndef GTK_ICON_SIZE_SMALL
#define GTK_ICON_SIZE_SMALL            GTK_ICON_SIZE_NORMAL
#endif
#ifndef GTK_ICON_SIZE_LARGE_TOOLBAR
#define GTK_ICON_SIZE_LARGE_TOOLBAR  GTK_ICON_SIZE_LARGE
#endif
#ifndef GTK_ICON_SIZE_SMALL_TOOLBAR
#define GTK_ICON_SIZE_SMALL_TOOLBAR  GTK_ICON_SIZE_NORMAL
#endif
#ifndef GTK_ICON_SIZE_MENU
#define GTK_ICON_SIZE_MENU           GTK_ICON_SIZE_NORMAL
#endif
#ifndef GTK_ICON_SIZE_DND
#define GTK_ICON_SIZE_DND            GTK_ICON_SIZE_NORMAL
#endif
#ifndef GTK_ICON_SIZE_DIALOG
#define GTK_ICON_SIZE_DIALOG         GTK_ICON_SIZE_NORMAL
#endif
#ifndef GTK_ICON_SIZE_BUTTON
#define GTK_ICON_SIZE_BUTTON         GTK_ICON_SIZE_NORMAL
#endif

/* gtk_window_new() takes no arguments in GTK4; GTK_WINDOW_TOPLEVEL and
 * friends are gone. */
#ifndef GTK_WINDOW_TOPLEVEL
#define GTK_WINDOW_TOPLEVEL 0
#define GTK_WINDOW_POPUP    1
#endif
#define gtk_window_new(...) gtk_window_new ()

/* Window positioning and taskbar hints were removed in GTK4 (the
 * compositor decides). */
#ifndef GTK_WIN_POS_NONE
#define GTK_WIN_POS_NONE          0
#define GTK_WIN_POS_CENTER        1
#define GTK_WIN_POS_WM_SPECIFIED  2
#define GTK_WIN_POS_CENTER_ALWAYS 3
#define GTK_WIN_POS_MOUSE         4
#endif
#define gtk_window_set_position(window, pos) ((void) 0)
#define gtk_window_set_skip_taskbar_hint(window, hint) ((void) 0)
#define gtk_window_set_skip_pager_hint(window, hint) ((void) 0)
#define gtk_window_set_keep_above(window, setting) ((void) 0)

/* GtkStatusIcon was removed in GTK4 (replaced by StatusNotifierItem
 * via libayatana-appindicator or similar).  Keep the API compiling as
 * no-ops; the tray icon will simply not appear until this is ported. */
#ifndef CAJA_GTK4_STATUS_ICON
typedef struct _GtkStatusIcon GtkStatusIcon;
static inline GtkStatusIcon *
nexarisapplets_compat_status_icon_new_from_icon_name (const char *icon_name)
{
    (void) icon_name;
    return NULL;
}
static inline void nexarisapplets_compat_status_icon_set_tooltip_text (GtkStatusIcon *icon, const char *tooltip) { (void) icon; (void) tooltip; }
static inline void nexarisapplets_compat_status_icon_set_visible (GtkStatusIcon *icon, gboolean visible) { (void) icon; (void) visible; }
#define gtk_status_icon_new_from_icon_name nexarisapplets_compat_status_icon_new_from_icon_name
#define gtk_status_icon_set_tooltip_text    nexarisapplets_compat_status_icon_set_tooltip_text
#define gtk_status_icon_set_visible         nexarisapplets_compat_status_icon_set_visible
#endif

/* ATK was removed in GTK4; GtkAccessible replaces it.  Map the small
 * set of atk_object_* calls used in the port onto GtkAccessible
 * properties. */
#ifndef CAJA_GTK4_ATK_SHIMS
#define CAJA_GTK4_ATK_SHIMS
typedef GtkAccessible AtkObject;
static inline void
nexarisapplets_compat_atk_set_name (AtkObject *object, const char *name)
{
    gtk_accessible_update_property (object, GTK_ACCESSIBLE_PROPERTY_LABEL, name, -1);
}
static inline void
nexarisapplets_compat_atk_set_role (AtkObject *object, int role)
{
    /* GTK4 has no accessible "role" property (roles come from the
     * widget type / GtkAccessible interfaces); ignore. */
    (void) object;
    (void) role;
}
static inline void
nexarisapplets_compat_atk_set_description (AtkObject *object, const char *description)
{
    gtk_accessible_update_property (object, GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
                                    description, -1);
}
#define atk_object_set_name        nexarisapplets_compat_atk_set_name
#define atk_object_set_role        nexarisapplets_compat_atk_set_role
#define atk_object_set_description nexarisapplets_compat_atk_set_description
#define gtk_widget_get_accessible(widget) GTK_ACCESSIBLE (widget)

/* gtk_image_new_from_icon_name() in GTK4 takes only the icon name.
 * GTK3-style two-argument call sites must drop the GtkIconSize arg. */

/* gtk_image_new_from_surface() is gone; go through a pixbuf. */

/* --- Non-deprecated pixbuf/cairo/texture conversions ------------------ */
/* Replacements for the deprecated gdk_pixbuf_get_from_surface() /
 * gdk_cairo_set_source_pixbuf() / gtk_image_*_from_pixbuf() trio:
 * cairo ARGB32 pixels are converted by hand (unpremultiplying on the
 * way into a pixbuf, premultiplying on the way back into a surface),
 * and pixbufs become paintable textures via gdk_memory_texture_new(). */

static inline GdkPixbuf *
nexarisapplets_pixbuf_from_cairo_surface (cairo_surface_t *surface,
                                 gint             x,
                                 gint             y,
                                 gint             width,
                                 gint             height)
{
    gint             stride, sw, sh, row, col;
    const guchar    *src;
    GdkPixbuf       *pixbuf;
    guchar          *dst;
    gint             dst_stride;

    if (surface == NULL ||
        cairo_surface_get_type (surface) != CAIRO_SURFACE_TYPE_IMAGE ||
        (cairo_image_surface_get_format (surface) != CAIRO_FORMAT_ARGB32 &&
         cairo_image_surface_get_format (surface) != CAIRO_FORMAT_RGB24))
        return NULL;

    sw = cairo_image_surface_get_width (surface);
    sh = cairo_image_surface_get_height (surface);
    if (x < 0 || y < 0 || width <= 0 || height <= 0 ||
        x + width > sw || y + height > sh)
        return NULL;

    stride = cairo_image_surface_get_stride (surface);
    src = cairo_image_surface_get_data (surface) + y * stride + x * 4;
    pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, width, height);
    dst = gdk_pixbuf_get_pixels (pixbuf);
    dst_stride = gdk_pixbuf_get_rowstride (pixbuf);
    for (row = 0; row < height; row++)
    {
        const guint32 *sp = (const guint32 *) (src + row * stride);
        guchar *dp = dst + row * dst_stride;

        for (col = 0; col < width; col++)
        {
            guint32 v = sp[col];
            guint   a = v >> 24;
            guint   r = (v >> 16) & 0xff;
            guint   g = (v >> 8) & 0xff;
            guint   b = v & 0xff;

            if (a == 0)
                r = g = b = 0;
            else if (a != 0xff)
            {
                r = MIN ((r * 255 + a / 2) / a, 255);
                g = MIN ((g * 255 + a / 2) / a, 255);
                b = MIN ((b * 255 + a / 2) / a, 255);
            }
            dp[col * 4 + 0] = r;
            dp[col * 4 + 1] = g;
            dp[col * 4 + 2] = b;
            dp[col * 4 + 3] = a;
        }
    }
    return pixbuf;
}

static inline GdkTexture *
nexarisapplets_texture_from_pixbuf (GdkPixbuf *pixbuf)
{
    GdkMemoryFormat  format;
    gsize            rowstride, size;
    guchar          *copy;
    GBytes          *bytes;
    GdkTexture      *texture;

    if (pixbuf == NULL)
        return NULL;

    format = gdk_pixbuf_get_has_alpha (pixbuf) ? GDK_MEMORY_R8G8B8A8
                                                : GDK_MEMORY_R8G8B8;
    rowstride = gdk_pixbuf_get_rowstride (pixbuf);
    size = rowstride * gdk_pixbuf_get_height (pixbuf);
    copy = g_memdup2 (gdk_pixbuf_get_pixels (pixbuf), size);
    bytes = g_bytes_new_take (copy, size);
    texture = gdk_memory_texture_new (gdk_pixbuf_get_width (pixbuf),
                                      gdk_pixbuf_get_height (pixbuf),
                                      format, bytes, rowstride);
    g_bytes_unref (bytes);
    return texture;
}

static inline GtkWidget *
nexarisapplets_compat_image_new_from_pixbuf (GdkPixbuf *pixbuf)
{
    GdkTexture *texture = nexarisapplets_texture_from_pixbuf (pixbuf);
    GtkWidget *image = texture ? gtk_image_new_from_paintable (GDK_PAINTABLE (texture))
                               : gtk_image_new ();

    g_clear_pointer (&texture, g_object_unref);
    return image;
}
#define gtk_image_new_from_pixbuf nexarisapplets_compat_image_new_from_pixbuf

static inline void
nexarisapplets_compat_image_set_from_pixbuf (GtkImage  *image,
                                   GdkPixbuf *pixbuf)
{
    GdkTexture *texture = nexarisapplets_texture_from_pixbuf (pixbuf);

    gtk_image_set_from_paintable (image,
                                  texture ? GDK_PAINTABLE (texture) : NULL);
    g_clear_pointer (&texture, g_object_unref);
}
#define gtk_image_set_from_pixbuf nexarisapplets_compat_image_set_from_pixbuf
#define gdk_texture_new_for_pixbuf nexarisapplets_texture_from_pixbuf

/* gtk_widget_get_allocation() is deprecated in GTK4; the allocation
 * origin is always (0,0) and the size comes from width/height. */
static inline void
nexarisapplets_widget_get_allocation (GtkWidget    *widget,
                                   GtkAllocation *allocation)
{
    allocation->x = 0;
    allocation->y = 0;
    allocation->width = gtk_widget_get_width (widget);
    allocation->height = gtk_widget_get_height (widget);
}
#define gtk_widget_get_allocation nexarisapplets_widget_get_allocation

/* GtkStyleContext state handling has no GTK4 replacement; the calls
 * are still needed for custom drawing, so wrap the deprecated APIs
 * once here instead of at every call site. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
static inline GtkStyleContext *
nexarisapplets_widget_get_style_context (GtkWidget *widget)
{
    return gtk_widget_get_style_context (widget);
}

static inline void
nexarisapplets_style_context_save (GtkStyleContext *context)
{
    gtk_style_context_save (context);
}

static inline void
nexarisapplets_style_context_restore (GtkStyleContext *context)
{
    gtk_style_context_restore (context);
}

static inline void
nexarisapplets_style_context_set_state (GtkStyleContext *context,
                                   GtkStateFlags    flags)
{
    gtk_style_context_set_state (context, flags);
}
#pragma GCC diagnostic pop
#define gtk_widget_get_style_context nexarisapplets_widget_get_style_context
#define gtk_style_context_save nexarisapplets_style_context_save
#define gtk_style_context_restore nexarisapplets_style_context_restore
#define gtk_style_context_set_state nexarisapplets_style_context_set_state

static inline GtkWidget *
nexarisapplets_compat_image_new_from_surface (cairo_surface_t *surface)
{
    GdkPixbuf *pixbuf;
    GdkTexture *texture;
    GtkWidget *image;

    if (surface == NULL ||
        cairo_surface_get_type (surface) != CAIRO_SURFACE_TYPE_IMAGE)
        return gtk_image_new ();

    pixbuf = nexarisapplets_pixbuf_from_cairo_surface (surface, 0, 0,
                                             cairo_image_surface_get_width (surface),
                                             cairo_image_surface_get_height (surface));
    if (pixbuf == NULL)
        return gtk_image_new ();
    texture = nexarisapplets_texture_from_pixbuf (pixbuf);
    image = texture ? gtk_image_new_from_paintable (GDK_PAINTABLE (texture))
                    : gtk_image_new ();
    g_clear_pointer (&texture, g_object_unref);
    g_clear_object (&pixbuf);
    return image;
}

#define gtk_image_new_from_surface nexarisapplets_compat_image_new_from_surface

/* gtk_button_set_image() -> child setter (dispatched: GtkCheckButton/
 * GtkToggleButton are not GtkButtons in GTK4). */
#define gtk_button_set_image(button, image) \
    nexarisapplets_compat_button_set_child ((button), (image))

/* gtk_button_set_child()/get_child() on GtkToggleButton/GtkCheckButton
 * fail GTK_IS_BUTTON checks; route through the dispatcher. */
#define gtk_button_set_child(button, child) \
    nexarisapplets_compat_button_set_child ((button), (child))
#define gtk_button_get_child(button) \
    nexarisapplets_compat_button_get_child ((button))

/* gtk_button_set_label()/get_label()/set_use_underline() are GtkButton
 * APIs that reject toggle/check buttons; all three families expose the
 * same-named properties, so set them generically. */
static inline void
nexarisapplets_compat_button_set_label (gpointer button, const gchar *label)
{
    g_object_set (button, "label", label, NULL);
}

static inline gchar *
nexarisapplets_compat_button_get_label (gpointer button)
{
    gchar *label = NULL;
    g_object_get (button, "label", &label, NULL);
    return label;
}

static inline void
nexarisapplets_compat_button_set_use_underline (gpointer button, gboolean use_underline)
{
    g_object_set (button, "use-underline", use_underline, NULL);
}

#define gtk_button_set_label(button, label) \
    nexarisapplets_compat_button_set_label ((button), (label))
#define gtk_button_get_label(button) \
    nexarisapplets_compat_button_get_label ((button))
#define gtk_button_set_use_underline(button, use_underline) \
    nexarisapplets_compat_button_set_use_underline ((button), (use_underline))

/* GtkButtonBox was removed; treat as a plain widget and ignore the
 * secondary-child flag. */
#define GTK_BUTTON_BOX(widget) ((widget))
#define gtk_button_box_set_child_secondary(box, child, secondary) ((void) 0)
#define gtk_button_box_new(orientation) gtk_box_new ((orientation), 0)

/* ATK role constants -> GtkAccessibleRole (only the ones seen in the
 * codebase are mapped; extend as needed). */
#ifndef ATK_ROLE_ALERT
#define ATK_ROLE_ALERT        GTK_ACCESSIBLE_ROLE_ALERT
#define ATK_ROLE_BUTTON       GTK_ACCESSIBLE_ROLE_BUTTON
#define ATK_ROLE_CHECK_BOX    GTK_ACCESSIBLE_ROLE_CHECK_BOX
#define ATK_ROLE_ENTRY        GTK_ACCESSIBLE_ROLE_ENTRY
#define ATK_ROLE_IMAGE        GTK_ACCESSIBLE_ROLE_IMAGE
#define ATK_ROLE_LABEL        GTK_ACCESSIBLE_ROLE_LABEL
#define ATK_ROLE_LINK         GTK_ACCESSIBLE_ROLE_LINK
#define ATK_ROLE_LIST         GTK_ACCESSIBLE_ROLE_LIST
#define ATK_ROLE_LIST_ITEM    GTK_ACCESSIBLE_ROLE_LIST_ITEM
#define ATK_ROLE_MENU_ITEM    GTK_ACCESSIBLE_ROLE_MENU_ITEM
#define ATK_ROLE_PANEL        GTK_ACCESSIBLE_ROLE_PANEL
#define ATK_ROLE_PROGRESS_BAR GTK_ACCESSIBLE_ROLE_PROGRESS_BAR
#define ATK_ROLE_PUSH_BUTTON  GTK_ACCESSIBLE_ROLE_BUTTON
#define ATK_ROLE_TEXT         GTK_ACCESSIBLE_ROLE_TEXT
#define ATK_ROLE_WINDOW       GTK_ACCESSIBLE_ROLE_WINDOW
#endif
#endif

/* ------------------------------------------------------------------ */
/* gdk_cairo_surface_create_from_pixbuf() was removed in GTK4.          */
/* ------------------------------------------------------------------ */

static inline cairo_surface_t *
nexarisapplets_compat_pixbuf_to_surface (GdkPixbuf *pixbuf,
                               gdouble    scale,
                               GError   **error)
{
    cairo_surface_t *surface;
    int              w, h;

    int              row, col;
    int              src_stride, dst_stride;
    const guchar    *src;
    guchar          *dst;
    gboolean         has_alpha;
    int              sw, sh;

    (void) error;
    if (pixbuf == NULL)
        return NULL;
    if (scale <= 0)
        scale = 1.0;

    sw = gdk_pixbuf_get_width (pixbuf);
    sh = gdk_pixbuf_get_height (pixbuf);
    w = (int) ceil (sw * scale);
    h = (int) ceil (sh * scale);
    if (w <= 0 || h <= 0)
        return NULL;

    surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, w, h);
    dst = cairo_image_surface_get_data (surface);
    dst_stride = cairo_image_surface_get_stride (surface);
    src = gdk_pixbuf_get_pixels (pixbuf);
    src_stride = gdk_pixbuf_get_rowstride (pixbuf);
    has_alpha = gdk_pixbuf_get_has_alpha (pixbuf);

    for (row = 0; row < h; row++)
    {
        int sy = MIN ((int) (row / scale), sh - 1);
        const guchar *sp = src + sy * src_stride;
        guint32 *dp = (guint32 *) (dst + row * dst_stride);

        for (col = 0; col < w; col++)
        {
            int sx = MIN ((int) (col / scale), sw - 1);
            const guchar *px = sp + sx * gdk_pixbuf_get_n_channels (pixbuf);
            guint a = has_alpha ? px[3] : 255;
            guint r = px[0], g = px[1], b = px[2];

            dp[col] = (a << 24) | ((r * a / 255) << 16) |
                      ((g * a / 255) << 8) | (b * a / 255);
        }
    }
    cairo_surface_mark_dirty (surface);
    return surface;
}

#define gdk_cairo_surface_create_from_pixbuf nexarisapplets_compat_pixbuf_to_surface

/* gtk_icon_size_lookup() was removed; GtkIconSize now only has
 * INHERIT/NORMAL/LARGE. */
static inline gboolean
nexarisapplets_compat_icon_size_lookup (GtkIconSize  size,
                              int         *width,
                              int         *height)
{
    switch (size)
    {
    case GTK_ICON_SIZE_NORMAL:
        *width = 16;
        *height = 16;
        return TRUE;
    case GTK_ICON_SIZE_LARGE:
        *width = 24;
        *height = 24;
        return TRUE;
    default:
        return FALSE;
    }
}

#define gtk_icon_size_lookup nexarisapplets_compat_icon_size_lookup

/* gtk_image_new_from_icon_name() lost its GtkIconSize argument in
 * GTK4.  Accept both arities; the size maps onto pixel size. */
static inline GtkWidget *
nexarisapplets_compat_image_new_from_icon_name_sized (const gchar     *icon_name,
                                                   GtkIconSize      size)
{
    GtkWidget *image = gtk_image_new_from_icon_name (icon_name);
    int        width = 0;
    int        height = 0;

    if (nexarisapplets_compat_icon_size_lookup (size, &width, &height) && width > 0)
        gtk_image_set_pixel_size (GTK_IMAGE (image), MAX (width, height));
    return image;
}

#define nexarisapplets_gtk_image_new_from_icon_name_1(name) \
    gtk_image_new_from_icon_name (name)
#define nexarisapplets_gtk_image_new_from_icon_name_2(name, size) \
    nexarisapplets_compat_image_new_from_icon_name_sized (name, size)
#define nexarisapplets_gtk_image_new_from_icon_name_choose(_1, _2, NAME, ...) NAME
#define gtk_image_new_from_icon_name(...) \
    nexarisapplets_gtk_image_new_from_icon_name_choose (__VA_ARGS__, \
        nexarisapplets_gtk_image_new_from_icon_name_2, \
        nexarisapplets_gtk_image_new_from_icon_name_1) (__VA_ARGS__)

/* ================================================================== */
/* Removed GTK3 subsystems - compile stubs                              */
/*                                                                     */
/* GtkUIManager/GtkAction, GtkMenu widgets, GtkBindingSet, drag &      */
/* drop target lists, GtkColorSelection, GtkRadioButton, etc. were     */
/* removed in GTK4.  The declarations below let GTK3-style code        */
/* compile; the corresponding runtime behaviour is NOT implemented     */
/* and must be ported to GMenu/GAction/GtkEventController/GdkDrop      */
/* etc. by hand.  Everything here is a TODO.                           */
/* ================================================================== */

/* ---- GtkAction / GtkActionGroup / GtkUIManager -------------------- */

#ifndef CAJA_GTK4_ACTION_TYPES
#define CAJA_GTK4_ACTION_TYPES

typedef struct _GtkActionGroupClass GtkActionGroupClass;
typedef struct _GtkUIManagerClass GtkUIManagerClass;
typedef struct _GtkAction GtkToggleAction;
typedef struct _GtkToggleActionClass GtkToggleActionClass;
typedef struct _GtkAction GtkRadioAction;
typedef struct _GtkToggleActionClass GtkRadioActionClass;
typedef GtkWidget GtkCheckMenuItem;
typedef struct _GtkCheckMenuItemClass GtkCheckMenuItemClass;
typedef GtkWidget GtkRadioMenuItem;
typedef struct _GtkRadioMenuItemClass GtkRadioMenuItemClass;
typedef GtkWidget GtkToggleMenuItem;
typedef struct _GtkToggleMenuItemClass GtkToggleMenuItemClass;
typedef GtkWidget GtkMenuToolButton;
typedef struct _GtkMenuToolButtonClass GtkMenuToolButtonClass;
typedef GtkWidget GtkSeparatorMenuItem;
typedef struct _GtkSeparatorMenuItemClass GtkSeparatorMenuItemClass;
typedef GtkWidget GtkImageMenuItem;
typedef struct _GtkImageMenuItemClass GtkImageMenuItemClass;
typedef struct _GtkRecentMenu GtkRecentMenu;
typedef struct _GtkRecentMenuClass GtkRecentMenuClass;
typedef struct _GtkBindingSet GtkBindingSet;
typedef struct _GtkBindingSetClass GtkBindingSetClass;
typedef struct _GtkColorSelectionDialog GtkColorSelectionDialog;
typedef struct _GtkColorSelectionDialogClass GtkColorSelectionDialogClass;
typedef struct _GtkColorSelection GtkColorSelection;
typedef struct _GtkColorSelectionClass GtkColorSelectionClass;
typedef struct _GtkColorButton GtkColorButton;
typedef struct _GtkColorButtonClass GtkColorButtonClass;
typedef struct _GtkFileSelection GtkFileSelection;
typedef struct _GtkFileSelectionClass GtkFileSelectionClass;
typedef struct _GtkInputDialog GtkInputDialog;
typedef struct _GtkInputDialogClass GtkInputDialogClass;
typedef struct _GtkFontSelection GtkFontSelection;
typedef struct _GtkFontSelectionClass GtkFontSelectionClass;
typedef struct _GtkFontSelectionDialog GtkFontSelectionDialog;
typedef struct _GtkFontSelectionDialogClass GtkFontSelectionDialogClass;
typedef struct _GtkHBox GtkHBox;
typedef struct _GtkHBoxClass GtkHBoxClass;
typedef struct _GtkVBox GtkVBox;
typedef struct _GtkVBoxClass GtkVBoxClass;
typedef struct _GtkVSeparator GtkVSeparator;
typedef struct _GtkVSeparatorClass GtkVSeparatorClass;
typedef struct _GtkHSeparator GtkHSeparator;
typedef struct _GtkHSeparatorClass GtkHSeparatorClass;
/* GtkHBox/GtkVBox are subclassed by ported widgets; give them real
 * layouts on top of GtkBox. */
struct _GtkHBox { GtkBox parent_instance; };
struct _GtkHBoxClass { GtkBoxClass parent_class; };
struct _GtkVBox { GtkBox parent_instance; };
struct _GtkVBoxClass { GtkBoxClass parent_class; };
typedef struct _GtkStatusbar GtkStatusbar;
typedef struct _GtkStatusbarClass GtkStatusbarClass;

/* GtkRadioButton was merged into GtkCheckButton in GTK4 */
typedef GtkCheckButton GtkRadioButton;
typedef GtkCheckButtonClass GtkRadioButtonClass;

/* GtkAction/GtkActionClass need real struct layouts: GTK3 code
 * subclasses them (CajaZoomAction, CajaNavigationAction).  Only the
 * members used by the ported code are provided; the rest of the
 * GTK3 layout is approxiNexarisd.  The action machinery itself is NOT
 * implemented - all gtk_action_* and gtk_ui_manager_* calls are stubs. */
typedef struct _GtkAction GtkAction;
struct _GtkAction
{
    GObject parent_instance;
    gchar  *name;
    gchar  *label;
    gchar  *tooltip;
    gchar  *stock_id;
    gboolean sensitive;
    gboolean visible;
    /* GTK4 port fields (nexarisapplets-ui-manager-gtk4.c) */
    GCallback    callback;
    gpointer     user_data;
    gchar       *icon_name;
    gchar       *accel;
    gchar       *accel_path;
    gboolean     is_active;
    gboolean     is_toggle;
    guint        radio_value;
    GSList      *radio_group;
    guint        blocked;
    GtkActionGroup *group;
    gchar       *gaction_name;
    GList       *proxies;
    gpointer     ui_manager;
    gpointer     priv_pad[4];
};

typedef struct _GtkActionClass GtkActionClass;
struct _GtkActionClass
{
    GObjectClass parent_class;
    GType        toolbar_item_type;
    void       (*connect_proxy)     (GtkAction *action, GtkWidget *proxy);
    void       (*disconnect_proxy)  (GtkAction *action, GtkWidget *proxy);
    GType        menu_item_type;
    GtkWidget  *(*proxy_menu_item)   (GtkAction *action, gboolean hide_if_empty);
    GtkWidget  *(*create_menu)       (GtkAction *action);
    void       (*activate)           (GtkAction *action);
    gpointer     priv_pad[8];
};

/* GdkColor was replaced by GdkRGBA */
typedef struct
{
    guint16 red;
    guint16 green;
    guint16 blue;
    guint16 pixel;
} GdkColor;

/* GdkWindowState bitmask + GdkEventWindowState event struct */
typedef enum
{
    GDK_WINDOW_STATE_WITHDRAWN         = 1 << 0,
    GDK_WINDOW_STATE_ICONIFIED         = 1 << 1,
    GDK_WINDOW_STATE_MAXIMIZED         = 1 << 2,
    GDK_WINDOW_STATE_STICKY            = 1 << 3,
    GDK_WINDOW_STATE_FULLSCREEN        = 1 << 4,
    GDK_WINDOW_STATE_ABOVE             = 1 << 5,
    GDK_WINDOW_STATE_BELOW             = 1 << 6,
    GDK_WINDOW_STATE_FOCUSED           = 1 << 7,
    GDK_WINDOW_STATE_TILED             = 1 << 8,
    GDK_WINDOW_STATE_TOP_TILED         = 1 << 9,
    GDK_WINDOW_STATE_RIGHT_TILED       = 1 << 10,
    GDK_WINDOW_STATE_LEFT_TILED        = 1 << 11,
    GDK_WINDOW_STATE_BOTTOM_TILED      = 1 << 12,
    GDK_WINDOW_STATE_HIDDEN            = 1 << 13
} GdkWindowState;

typedef struct
{
    GdkEventType type;
    GdkWindow   *window;
    gint8        send_event;
    guint32      time;
    GdkWindowState changed;
} GdkEventWindowState;

/* GtkActionEntry kept as a real struct so initializers compile */
typedef struct
{
    const gchar *name;
    const gchar *stock_id;
    const gchar *label;
    const gchar *accelerator;
    const gchar *tooltip;
    GCallback    callback;
    gboolean     is_active;
} GtkActionEntry;

/* GtkTargetEntry / GtkTargetList (drag & drop targets were removed) */
typedef struct
{
    gchar  *target;
    guint   flags;
    guint   info;
} GtkTargetEntry;

typedef struct _GtkTargetList GtkTargetList;
typedef struct _GtkTargetEntryCompat GtkTargetEntryCompat;

/* GtkSelectionData (drag & drop payload) */
typedef struct
{
    GdkAtom   type;
    gint      format;
    guchar   *data;
    gint      length;
} GtkSelectionData;

/* GdkDragContext (drag & drop context was removed) */
typedef struct _GdkDragContext GdkDragContext;

/* GtkWindowTypeHint (window type hints removed in GTK4) */
typedef enum
{
    GDK_WINDOW_TYPE_HINT_NORMAL,
    GDK_WINDOW_TYPE_HINT_DIALOG,
    GDK_WINDOW_TYPE_HINT_MODAL_DIALOG,
    GDK_WINDOW_TYPE_HINT_MENU,
    GDK_WINDOW_TYPE_HINT_UTILITY,
    GDK_WINDOW_TYPE_HINT_DOCK,
    GDK_WINDOW_TYPE_HINT_TOOLBAR,
    GDK_WINDOW_TYPE_HINT_TOOLTIP,
    GDK_WINDOW_TYPE_HINT_NOTIFICATION,
    GDK_WINDOW_TYPE_HINT_COMBO,
    GDK_WINDOW_TYPE_HINT_DND,
    GDK_WINDOW_TYPE_HINT_SPLASHSCREEN
} GdkWindowTypeHint;

#define GTK_TARGET_SAME_APP      1 << 0
#define GTK_TARGET_OTHER_APP     1 << 1
#define GTK_TARGET_OTHER_WIDGET  1 << 2
#define GTK_TARGET_SAME_WIDGET   1 << 3

/* GtkUIManagerItemType / GtkMenuDirection / GtkDestDefaults were
 * removed in GTK4; kept as plain enums so declarations compile. */
typedef enum
{
    GTK_UI_MANAGER_AUTO,
    GTK_UI_MANAGER_MENU,
    GTK_UI_MANAGER_TOOLBAR,
    GTK_UI_MANAGER_POPUP,
    GTK_UI_MANAGER_MENUITEM,
    GTK_UI_MANAGER_SEPARATOR,
    GTK_UI_MANAGER_ACCELERATOR
} GtkUIManagerItemType;

typedef enum
{
    GTK_MENU_DIRECTION_LEFT,
    GTK_MENU_DIRECTION_RIGHT,
    GTK_MENU_DIRECTION_UP,
    GTK_MENU_DIRECTION_DOWN
} GtkMenuDirection;

typedef enum
{
    GTK_DEST_DEFAULT_ALL       = 1 << 0,
    GTK_DEST_DEFAULT_HIGHLIGHT = 1 << 1,
    GTK_DEST_DEFAULT_DROP      = 1 << 2,
    GTK_DEST_DEFAULT_MOTION    = 1 << 3
} GtkDestDefaults;

/* GtkTooltipSetFunc was removed */
typedef void (*GtkTooltipSetFunc) (GtkWidget  *widget,
                                   GtkTooltip *tooltip,
                                   gpointer    user_data);

/* GtkStylePropertyFlags was removed in GTK4 */
typedef enum
{
    GTK_STYLE_PROPERTY_READONLY = 1 << 0
} GtkStylePropertyFlags;

/* Cast/type-check macros for the removed widget types: identity */
#define GTK_ACTION(obj)                ((GtkAction *) (obj))
#define GTK_IS_ACTION(obj)             (TRUE)
#define GTK_ACTION_CLASS(klass)        ((GtkActionClass *) (klass))
#define GTK_IS_ACTION_CLASS(klass)     (TRUE)
#define GTK_ACTION_GROUP(obj)          ((GtkActionGroup *) (obj))
#define GTK_IS_ACTION_GROUP(obj)       (TRUE)
#define GTK_UI_MANAGER(obj)            ((GtkUIManager *) (obj))
#define GTK_IS_UI_MANAGER(obj)         (TRUE)
#define GTK_MENU(obj)                  ((GtkWidget *) (obj))
#define GTK_IS_MENU(obj)               (TRUE)
#define GTK_MENU_SHELL(obj)            ((GtkWidget *) (obj))
#define GTK_IS_MENU_SHELL(obj)         (TRUE)
#define GTK_MENU_ITEM(obj)             ((GtkWidget *) (obj))
#define GTK_IS_MENU_ITEM(obj)          (TRUE)
#define GTK_MENU_BAR(obj)              ((GtkWidget *) (obj))
#define GTK_IS_MENU_BAR(obj)           (TRUE)
#define GTK_CHECK_MENU_ITEM(obj)       ((GtkWidget *) (obj))
#define GTK_IS_CHECK_MENU_ITEM(obj)    (TRUE)
#define GTK_RADIO_MENU_ITEM(obj)       ((GtkWidget *) (obj))
#define GTK_IS_RADIO_MENU_ITEM(obj)    (TRUE)
#define GTK_TOGGLE_MENU_ITEM(obj)      ((GtkWidget *) (obj))
#define GTK_IS_TOGGLE_MENU_ITEM(obj)   (TRUE)
#define GTK_SEPARATOR_MENU_ITEM(obj)   ((GtkWidget *) (obj))
#define GTK_IS_SEPARATOR_MENU_ITEM(obj) (TRUE)
#define GTK_IMAGE_MENU_ITEM(obj)       ((GtkWidget *) (obj))
#define GTK_IS_IMAGE_MENU_ITEM(obj)    (TRUE)
#define GTK_MENU_TOOL_BUTTON(obj)      ((GtkWidget *) (obj))
#define GTK_IS_MENU_TOOL_BUTTON(obj)   (TRUE)
#define GTK_TOOL_ITEM(obj)             ((GtkToolItem *) (obj))
#define GTK_IS_TOOL_ITEM(obj)          (TRUE)
#define GTK_TOOLBAR(obj)               ((GtkWidget *) (obj))
#define GTK_IS_TOOLBAR(obj)            (TRUE)
#define GTK_TOOL_BUTTON(obj)           ((GtkWidget *) (obj))
#define GTK_IS_TOOL_BUTTON(obj)        (TRUE)
#define GTK_TOGGLE_TOOL_BUTTON(obj)    ((GtkWidget *) (obj))
#define GTK_IS_TOGGLE_TOOL_BUTTON(obj) (TRUE)
#define GTK_RADIO_TOOL_BUTTON(obj)     ((GtkWidget *) (obj))
#define GTK_IS_RADIO_TOOL_BUTTON(obj)  (TRUE)
#define GTK_SEPARATOR_TOOL_ITEM(obj)   ((GtkWidget *) (obj))
#define GTK_IS_SEPARATOR_TOOL_ITEM(obj) (TRUE)
#define GTK_RECENT_MENU(obj)           ((GtkWidget *) (obj))
#define GTK_IS_RECENT_MENU(obj)        (TRUE)
#define GTK_EVENT_BOX(obj)             ((GtkWidget *) (obj))
#define GTK_IS_EVENT_BOX(obj)          (TRUE)
#define GTK_HBOX(obj)                  ((GtkBox *) (obj))
#define GTK_IS_HBOX(obj)               (TRUE)
#define GTK_VBOX(obj)                  ((GtkBox *) (obj))
#define GTK_IS_VBOX(obj)               (TRUE)
#define GTK_HSEPARATOR(obj)            ((GtkWidget *) (obj))
#define GTK_VSEPARATOR(obj)            ((GtkWidget *) (obj))
#define GTK_COLOR_SELECTION(obj)       ((GtkWidget *) (obj))
#define GTK_IS_COLOR_SELECTION(obj)    (TRUE)
#define GTK_COLOR_SELECTION_DIALOG(obj) ((GtkWidget *) (obj))
#define GTK_IS_COLOR_SELECTION_DIALOG(obj) (TRUE)
#undef GTK_COLOR_BUTTON
#define GTK_COLOR_BUTTON(obj)          ((GtkWidget *) (obj))
#undef GTK_IS_COLOR_BUTTON
#define GTK_IS_COLOR_BUTTON(obj)       (TRUE)
#define GTK_RADIO_BUTTON(obj)          GTK_CHECK_BUTTON (obj)
#define GTK_IS_RADIO_BUTTON(obj)       GTK_IS_CHECK_BUTTON (obj)
/* GtkStatusbar still exists in GTK4 (deprecated); use the real macros. */
#define GTK_BINDING_SET(obj)           ((GtkBindingSet *) (obj))

#define GTK_ICON_SIZE_TOOLBAR         GTK_ICON_SIZE_NORMAL

/* GTypes for removed types; mapped onto close GTK4 equivalents so
 * G_DEFINE_TYPE parent types still resolve. */
#define GTK_TYPE_ACTION               (gtk_action_get_type ())
#define GTK_TYPE_ACTION_GROUP         (gtk_action_group_get_type ())
#define GTK_TYPE_UI_MANAGER           (gtk_ui_manager_get_type ())
#define GTK_TYPE_TOGGLE_ACTION        (gtk_action_get_type ())
#define GTK_TYPE_RADIO_ACTION         (gtk_action_get_type ())
GType gtk_action_get_type (void);
GType gtk_action_group_get_type (void);
GType gtk_ui_manager_get_type (void);
#define GTK_TYPE_TOOL_ITEM            GTK_TYPE_WIDGET
#define GTK_TYPE_TOOLBAR              GTK_TYPE_WIDGET
#define GTK_TYPE_TOOL_BUTTON          GTK_TYPE_WIDGET
#define GTK_TYPE_MENU                 GTK_TYPE_WIDGET
#define GTK_TYPE_MENU_SHELL           GTK_TYPE_WIDGET
#define GTK_TYPE_MENU_ITEM            GTK_TYPE_WIDGET
#define GTK_TYPE_MENU_BAR             GTK_TYPE_WIDGET
#define GTK_TYPE_CHECK_MENU_ITEM      GTK_TYPE_WIDGET
#define GTK_TYPE_RADIO_MENU_ITEM      GTK_TYPE_WIDGET
#define GTK_TYPE_MENU_TOOL_BUTTON     GTK_TYPE_WIDGET
#define GTK_TYPE_SEPARATOR_MENU_ITEM  GTK_TYPE_WIDGET
#define GTK_TYPE_COLOR_SELECTION      GTK_TYPE_WIDGET
#undef GTK_TYPE_COLOR_BUTTON
#define GTK_TYPE_COLOR_BUTTON         GTK_TYPE_WIDGET
#ifndef GTK_TYPE_STATUSBAR
/* GTK4 still provides GtkStatusbar (deprecated); don't shadow it. */
#define GTK_TYPE_STATUSBAR            GTK_TYPE_WIDGET
#endif
#define GTK_TYPE_EVENT_BOX            GTK_TYPE_WIDGET
#define GTK_TYPE_HBOX                 GTK_TYPE_BOX
#define GTK_TYPE_VBOX                 GTK_TYPE_BOX
#define GTK_TYPE_BINDING_SET          G_TYPE_OBJECT

/* ---- stub functions ------------------------------------------------ */

static inline GtkUIManager *
nexarisapplets_compat_ui_manager_new (void)
{
    return NULL; /* TODO: port to GMenu/GAction */
}
GtkUIManager *gtk_ui_manager_new (void);

static inline GtkActionGroup *
nexarisapplets_compat_action_group_new (const gchar *name)
{
    (void) name;
    return NULL; /* TODO */
}
GtkActionGroup *gtk_action_group_new (const gchar *name);

static inline void
nexarisapplets_compat_action_group_add_actions (GtkActionGroup     *group,
                                      const GtkActionEntry *entries,
                                      guint                n_entries,
                                      gpointer             user_data)
{
    (void) group; (void) entries; (void) n_entries; (void) user_data;
}
void gtk_action_group_add_actions (GtkActionGroup *group,
                                   const GtkActionEntry *entries,
                                   guint n_entries,
                                   gpointer user_data);

static inline void
nexarisapplets_compat_action_group_add_action (GtkActionGroup *group,
                                     GtkAction      *action)
{
    (void) group; (void) action;
}
void gtk_action_group_add_action (GtkActionGroup *group,
                                  GtkAction *action);

static inline GtkAction *
nexarisapplets_compat_action_group_get_action (GtkActionGroup *group,
                                     const gchar    *action_name)
{
    (void) group; (void) action_name;
    return NULL;
}
GtkAction *gtk_action_group_get_action (GtkActionGroup *group,
                                        const gchar *action_name);

static inline void
nexarisapplets_compat_action_set_sensitive (GtkAction *action, gboolean sensitive)
{
    (void) action; (void) sensitive;
}
void gtk_action_set_sensitive (GtkAction *action, gboolean sensitive);

static inline gboolean
nexarisapplets_compat_action_get_sensitive (GtkAction *action)
{
    (void) action;
    return TRUE;
}
gboolean gtk_action_get_sensitive (GtkAction *action);

static inline gboolean
nexarisapplets_compat_action_is_sensitive (GtkAction *action)
{
    (void) action;
    return TRUE;
}
gboolean gtk_action_is_sensitive (GtkAction *action);

static inline void
nexarisapplets_compat_action_activate (GtkAction *action)
{
    (void) action;
}
void gtk_action_activate (GtkAction *action);

static inline void
nexarisapplets_compat_action_set_accel_path (GtkAction *action, const gchar *accel_path)
{
    (void) action; (void) accel_path;
}
void gtk_action_set_accel_path (GtkAction *action, const gchar *accel_path);

static inline void
nexarisapplets_compat_action_block_activate (GtkAction *action)
{
    (void) action;
}
void gtk_action_block_activate (GtkAction *action);

static inline void
nexarisapplets_compat_action_unblock_activate (GtkAction *action)
{
    (void) action;
}
void gtk_action_unblock_activate (GtkAction *action);

static inline GtkAction *
nexarisapplets_compat_action_new (const gchar *name,
                        const gchar *label,
                        const gchar *tooltip,
                        const gchar *stock_id,
                        GCallback    callback,
                        gpointer     user_data)
{
    (void) name; (void) label; (void) tooltip; (void) stock_id;
    (void) callback; (void) user_data;
    return NULL;
}
GtkAction *gtk_action_new (const gchar *name,
                           const gchar *label,
                           const gchar *tooltip,
                           const gchar *stock_id,
                           GCallback    callback,
                           gpointer     user_data);

static inline GtkToggleAction *
nexarisapplets_compat_toggle_action_new (const gchar *name,
                               const gchar *label,
                               const gchar *tooltip,
                               const gchar *stock_id,
                               GCallback    callback,
                               gpointer     user_data,
                               gboolean     active)
{
    (void) name; (void) label; (void) tooltip; (void) stock_id;
    (void) callback; (void) user_data; (void) active;
    return NULL;
}
GtkToggleAction *gtk_toggle_action_new (const gchar *name,
                                        const gchar *label,
                                        const gchar *tooltip,
                                        const gchar *stock_id,
                                        GCallback    callback,
                                        gpointer     user_data,
                                        gboolean     active);

static inline void
nexarisapplets_compat_toggle_action_set_active (GtkToggleAction *action, gboolean active)
{
    (void) action; (void) active;
}
void gtk_toggle_action_set_active (GtkToggleAction *action, gboolean active);

static inline gboolean
nexarisapplets_compat_toggle_action_get_active (GtkToggleAction *action)
{
    (void) action;
    return FALSE;
}
gboolean gtk_toggle_action_get_active (GtkToggleAction *action);

static inline GtkRadioAction *
nexarisapplets_compat_radio_action_new (...)
{
    return NULL;
}
GtkRadioAction *gtk_radio_action_new (const gchar *name,
                                      const gchar *label,
                                      const gchar *tooltip,
                                      const gchar *stock_id,
                                      GCallback    callback,
                                      gpointer     user_data,
                                      guint        value);

static inline void
nexarisapplets_compat_radio_action_set_group (GtkRadioAction *action, GSList *group)
{
    (void) action; (void) group;
}
void gtk_radio_action_set_group (GtkRadioAction *action, GSList *group);

static inline GSList *
nexarisapplets_compat_radio_action_get_group (GtkRadioAction *action)
{
    (void) action;
    return NULL;
}
GSList *gtk_radio_action_get_group (GtkRadioAction *action);

static inline guint
nexarisapplets_compat_ui_manager_new_merge_id (GtkUIManager *manager)
{
    (void) manager;
    return 0;
}
guint gtk_ui_manager_new_merge_id (GtkUIManager *manager);

/* GTK3 signature:
 * gtk_ui_manager_add_ui_from_string (manager, ui_description, merge_id,
 *                                    action_group, GError **error)
 * Variadic to accept callers that omit trailing args. */
static inline guint
nexarisapplets_compat_ui_manager_add_ui_from_string (GtkUIManager *manager, ...)
{
    (void) manager;
    return 0;
}
guint gtk_ui_manager_add_ui_from_string (GtkUIManager *manager,
                                         const gchar  *ui_description,
                                         gint           length,
                                         GtkActionGroup *action_group,
                                         GError       **error);

static inline guint
nexarisapplets_compat_ui_manager_add_ui (GtkUIManager *manager,
                               guint         merge_id,
                               const gchar  *path,
                               const gchar  *name,
                               const gchar  *action,
                               GtkUIManagerItemType type,
                               gboolean      top)
{
    (void) manager; (void) merge_id; (void) path; (void) name;
    (void) action; (void) type; (void) top;
    return 0;
}
guint gtk_ui_manager_add_ui (GtkUIManager *manager,
                             guint         merge_id,
                             const gchar  *path,
                             const gchar  *name,
                             const gchar  *action,
                             GtkUIManagerItemType type,
                             gboolean      top);

static inline void
nexarisapplets_compat_ui_manager_insert_action_group (GtkUIManager   *manager,
                                            GtkActionGroup *action_group,
                                            gint             pos)
{
    (void) manager; (void) action_group; (void) pos;
}
void gtk_ui_manager_insert_action_group (GtkUIManager   *manager,
                                         GtkActionGroup *action_group,
                                         gint             pos);

static inline void
nexarisapplets_compat_ui_manager_remove_ui (GtkUIManager *manager, guint merge_id)
{
    (void) manager; (void) merge_id;
}
void gtk_ui_manager_remove_ui (GtkUIManager *manager, guint merge_id);

static inline void
nexarisapplets_compat_ui_manager_remove_action_group (GtkUIManager   *manager,
                                            GtkActionGroup *action_group)
{
    (void) manager; (void) action_group;
}
void gtk_ui_manager_remove_action_group (GtkUIManager *manager,
                                         GtkActionGroup *action_group);

static inline void
nexarisapplets_compat_ui_manager_ensure_update (GtkUIManager *manager)
{
    (void) manager;
}
void gtk_ui_manager_ensure_update (GtkUIManager *manager);

static inline GtkWidget *
nexarisapplets_compat_ui_manager_get_widget (GtkUIManager *manager, const gchar *path)
{
    (void) manager; (void) path;
    return NULL;
}
GtkWidget *gtk_ui_manager_get_widget (GtkUIManager *manager,
                                      const gchar  *path);

static inline const GList *
nexarisapplets_compat_ui_manager_get_action_groups (GtkUIManager *manager)
{
    (void) manager;
    return NULL;
}
const GList *gtk_ui_manager_get_action_groups (GtkUIManager *manager);
gpointer gtk_ui_manager_get_accel_group (GtkUIManager *manager);
void gtk_window_add_accel_group (GtkWindow *window, gpointer accel_group);

/* Implemented in nexarisapplets-ui-manager-gtk4.c; used by the
 * panel-applet menu shim in nexarisapplets-panel-menu.c. */
GMenuModel   *nexarisapplets_ui_manager_root_menu_model (GtkUIManager *manager);
GActionGroup *nexarisapplets_ui_manager_win_actions (GtkUIManager *manager);

/* GTK3-style panel applet menu setup (gtk4-compat/nexarisapplets-panel-menu.c).
 * Applet call sites are rewritten to these names; they accept the
 * GTK3 (ui_xml, GtkActionGroup) arguments and bridge to the GTK4
 * GMenuModel-based nexaris_panel_applet_setup_menu(). */
typedef struct _NexarisPanelApplet NexarisPanelApplet;

/* GTK3 libnexaris-panel-applet's PANEL_APPLET_FACTORY() covered both
 * in-process and out-of-process applets.  GTK4 cannot embed
 * out-of-process applets (no GtkPlug/GtkSocket on Wayland), so the
 * -DENABLE_IN_PROCESS build produces an in-process shared module;
 * the default stays the out-of-process executable factory. */
#ifdef ENABLE_IN_PROCESS
#define PANEL_APPLET_FACTORY Nexaris_PANEL_APPLET_IN_PROCESS_FACTORY
#else
#define PANEL_APPLET_FACTORY Nexaris_PANEL_APPLET_OUT_PROCESS_FACTORY
#endif

void nexarisapplets_panel_setup_menu (NexarisPanelApplet *applet,
                                   const gchar *ui_description,
                                   GtkActionGroup *action_group);
void nexarisapplets_panel_setup_menu_from_resource (NexarisPanelApplet *applet,
                                                 const gchar *resource_path,
                                                 GtkActionGroup *action_group);

/* GtkUIManagerItemType is defined near the top of this stub section. */

/* ---- GtkMenu widgets (removed in GTK4) -------------------------------- */
/*
 * Real implementations live in gtk4-compat/nexarisapplets-menu-compat.c: a
 * "menu" is a GtkPopover containing a GtkBox of GtkButton/GtkCheckButton
 * rows (GTK4 GtkButton still emits "activate").  Only call sites that
 * link gtk4-compat may use these.
 */

GtkWidget *nexarisapplets_compat_menu_new (void);
#define gtk_menu_new nexarisapplets_compat_menu_new

void nexarisapplets_compat_menu_shell_append (GtkWidget *menu_shell, GtkWidget *child);
#define gtk_menu_shell_append nexarisapplets_compat_menu_shell_append

void nexarisapplets_compat_menu_shell_prepend (GtkWidget *menu_shell, GtkWidget *child);
#define gtk_menu_shell_prepend nexarisapplets_compat_menu_shell_prepend

void nexarisapplets_compat_menu_shell_insert (GtkWidget *menu_shell, GtkWidget *child,
                                    gint position);
#define gtk_menu_shell_insert nexarisapplets_compat_menu_shell_insert

void nexarisapplets_compat_menu_shell_select_item (GtkWidget *menu_shell,
                                         GtkWidget *item);
#define gtk_menu_shell_select_item nexarisapplets_compat_menu_shell_select_item

void nexarisapplets_compat_menu_shell_select_first (GtkWidget *menu_shell,
                                          gboolean search_sensitive);
#define gtk_menu_shell_select_first nexarisapplets_compat_menu_shell_select_first

void nexarisapplets_compat_menu_shell_deactivate (GtkWidget *menu_shell);
#define gtk_menu_shell_deactivate nexarisapplets_compat_menu_shell_deactivate

void nexarisapplets_compat_menu_popup_at_widget (GtkWidget *menu, GtkWidget *widget,
                                       gint gravity, gint pointer_gravity,
                                       const GdkEvent *trigger_event);
#define gtk_menu_popup_at_widget nexarisapplets_compat_menu_popup_at_widget

void nexarisapplets_compat_menu_popup_at_pointer (GtkWidget *menu,
                                        const GdkEvent *trigger_event);
#define gtk_menu_popup_at_pointer nexarisapplets_compat_menu_popup_at_pointer

void nexarisapplets_compat_menu_popup (GtkWidget *menu, guint button,
                             guint32 activate_time);
#define gtk_menu_popup nexarisapplets_compat_menu_popup

void nexarisapplets_compat_menu_attach_to_widget (GtkWidget *menu,
                                        GtkWidget *attach_widget,
                                        gpointer direction, ...);
#define gtk_menu_attach_to_widget nexarisapplets_compat_menu_attach_to_widget

static inline void
nexarisapplets_compat_menu_set_reserve_toggle_size (GtkWidget *menu, gboolean reserve)
{
    (void) menu; (void) reserve;
}
#define gtk_menu_set_reserve_toggle_size nexarisapplets_compat_menu_set_reserve_toggle_size

static inline void
nexarisapplets_compat_menu_set_screen (GtkWidget *menu, GdkScreen *screen)
{
    (void) menu; (void) screen;
}
#define gtk_menu_set_screen nexarisapplets_compat_menu_set_screen

GtkWidget *nexarisapplets_compat_menu_item_new (void);
#define gtk_menu_item_new nexarisapplets_compat_menu_item_new

GtkWidget *nexarisapplets_compat_menu_item_new_with_label (const gchar *label);
#define gtk_menu_item_new_with_label nexarisapplets_compat_menu_item_new_with_label

GtkWidget *nexarisapplets_compat_check_menu_item_new_with_label (const gchar *label);
#define gtk_check_menu_item_new_with_label nexarisapplets_compat_check_menu_item_new_with_label

GtkWidget *nexarisapplets_compat_check_menu_item_new_with_mnemonic (const gchar *label);
#define gtk_check_menu_item_new_with_mnemonic nexarisapplets_compat_check_menu_item_new_with_mnemonic

gboolean nexarisapplets_compat_check_menu_item_get_active (GtkWidget *item);
#define gtk_check_menu_item_get_active nexarisapplets_compat_check_menu_item_get_active

void nexarisapplets_compat_check_menu_item_set_active (GtkWidget *item,
                                             gboolean active);
#define gtk_check_menu_item_set_active nexarisapplets_compat_check_menu_item_set_active

void nexarisapplets_compat_check_menu_item_set_inconsistent (GtkWidget *item,
                                                   gboolean setting);
#define gtk_check_menu_item_set_inconsistent nexarisapplets_compat_check_menu_item_set_inconsistent

GtkWidget *nexarisapplets_compat_radio_menu_item_new_with_label (GSList *group,
                                                       const gchar *label);
#define gtk_radio_menu_item_new_with_label nexarisapplets_compat_radio_menu_item_new_with_label

GSList *nexarisapplets_compat_radio_menu_item_get_group (GtkWidget *item);
#define gtk_radio_menu_item_get_group nexarisapplets_compat_radio_menu_item_get_group

static inline void
nexarisapplets_compat_menu_item_set_submenu (GtkWidget *item, GtkWidget *submenu)
{
    (void) item; (void) submenu;
}
#define gtk_menu_item_set_submenu nexarisapplets_compat_menu_item_set_submenu

GtkWidget *nexarisapplets_compat_separator_menu_item_new (void);
#define gtk_separator_menu_item_new nexarisapplets_compat_separator_menu_item_new

static inline void
nexarisapplets_compat_menu_item_set_accel (GtkWidget *item, guint accel_key,
                                 GdkModifierType accel_mods)
{
    (void) item; (void) accel_key; (void) accel_mods;
}
#define gtk_menu_item_set_accel nexarisapplets_compat_menu_item_set_accel

static inline void
nexarisapplets_compat_menu_item_set_use_stock (GtkWidget *item, gboolean setting)
{
    (void) item; (void) setting;
}
#define gtk_menu_item_set_use_stock nexarisapplets_compat_menu_item_set_use_stock

/* GtkMenuDirection is defined near the top of this stub section. */

/* ---- GtkToolItem/Toolbar stubs --------------------------------------- */

static inline void
nexarisapplets_compat_menu_tool_button_set_menu (gpointer button, GtkWidget *menu)
{
    (void) button; (void) menu;
}
#define gtk_menu_tool_button_set_menu nexarisapplets_compat_menu_tool_button_set_menu

static inline GtkWidget *
nexarisapplets_compat_menu_tool_button_get_menu (gpointer button)
{
    (void) button;
    return NULL;
}
#define gtk_menu_tool_button_get_menu nexarisapplets_compat_menu_tool_button_get_menu

static inline void
nexarisapplets_compat_menu_tool_button_set_arrow_tooltip_text (gpointer button,
                                                     const gchar *text)
{
    (void) button; (void) text;
}
#define gtk_menu_tool_button_set_arrow_tooltip_text nexarisapplets_compat_menu_tool_button_set_arrow_tooltip_text

static inline GtkWidget *
nexarisapplets_compat_separator_tool_item_new (void)
{
    return NULL;
}
#define gtk_separator_tool_item_new nexarisapplets_compat_separator_tool_item_new

/* ---- GtkBindingSet ---------------------------------------------------- */

static inline GtkBindingSet *
nexarisapplets_compat_binding_set_by_class (gpointer class)
{
    (void) class;
    return NULL;
}
#define gtk_binding_set_by_class nexarisapplets_compat_binding_set_by_class

static inline void
nexarisapplets_compat_binding_entry_add_signal (GtkBindingSet *binding_set,
                                      guint keyval,
                                      GdkModifierType mod_mask,
                                      const gchar *signal_name,
                                      gint n_args,
                                      ...)
{
    (void) binding_set; (void) keyval; (void) mod_mask;
    (void) signal_name; (void) n_args;
}
#define gtk_binding_entry_add_signal nexarisapplets_compat_binding_entry_add_signal

/* ---- drag & drop ------------------------------------------------------- */

static inline void
nexarisapplets_compat_drag_source_set (GtkWidget       *widget,
                             GdkModifierType  start_button_mask,
                             const GtkTargetEntry *targets,
                             gint             n_targets,
                             GdkDragAction    actions)
{
    (void) widget; (void) start_button_mask; (void) targets;
    (void) n_targets; (void) actions;
}
#define gtk_drag_source_set nexarisapplets_compat_drag_source_set

static inline void
nexarisapplets_compat_drag_dest_set (GtkWidget       *widget,
                           GtkDestDefaults  flags,
                           const GtkTargetEntry *targets,
                           gint             n_targets,
                           GdkDragAction    actions)
{
    (void) widget; (void) flags; (void) targets;
    (void) n_targets; (void) actions;
}
#define gtk_drag_dest_set nexarisapplets_compat_drag_dest_set

static inline void
nexarisapplets_compat_drag_source_set_icon_pixbuf (GtkWidget *widget,
                                         GdkPixbuf *pixbuf,
                                         ...)
{
    (void) widget; (void) pixbuf;
}
#define gtk_drag_source_set_icon_pixbuf nexarisapplets_compat_drag_source_set_icon_pixbuf

static inline void
nexarisapplets_compat_drag_source_set_icon_name (GtkWidget *widget,
                                       const gchar *icon_name,
                                       GtkIconSize icon_size,
                                       gint hot_x, gint hot_y)
{
    (void) widget; (void) icon_name; (void) icon_size; (void) hot_x; (void) hot_y;
}
#define gtk_drag_source_set_icon_name nexarisapplets_compat_drag_source_set_icon_name

static inline GdkDragContext *
nexarisapplets_compat_drag_begin (GtkWidget *widget,
                        GdkDragAction actions,
                        gint button,
                        GdkEvent *event)
{
    (void) widget; (void) actions; (void) button; (void) event;
    return NULL;
}
#define gtk_drag_begin nexarisapplets_compat_drag_begin

/* GTK3 signature:
 * gtk_drag_begin_with_coordinates (widget, target_list, actions,
 *                                  button, event, start_x, start_y) */
static inline GdkDragContext *
nexarisapplets_compat_drag_begin_with_coordinates (GtkWidget       *widget,
                                         GtkTargetList   *target_list,
                                         GdkDragAction    actions,
                                         gint             button,
                                         gpointer         event,
                                         double           start_x,
                                         double           start_y)
{
    (void) widget; (void) target_list; (void) actions; (void) button;
    (void) event; (void) start_x; (void) start_y;
    return NULL;
}
#define gtk_drag_begin_with_coordinates nexarisapplets_compat_drag_begin_with_coordinates

/* GTK3 signature: gtk_drag_get_data (widget, context, target, time) */
static inline void
nexarisapplets_compat_drag_get_data (GtkWidget       *widget,
                           GdkDragContext *context,
                           GdkAtom          target,
                           guint32          time)
{
    (void) widget; (void) context; (void) target; (void) time;
}
#define gtk_drag_get_data nexarisapplets_compat_drag_get_data

/* GTK3 signature had (tree_view, start_button_mask, targets,
 * n_targets, actions); GTK4 uses GdkContentFormats instead of
 * GtkTargetEntry. Build an empty format list for now — TODO: map the
 * target atoms to content types. */
static inline void
nexarisapplets_compat_tree_view_enable_model_drag_source (GtkTreeView       *tree_view,
                                                GdkModifierType    start_button_mask,
                                                const GtkTargetEntry *targets,
                                                gint               n_targets,
                                                GdkDragAction      actions)
{
    /* GtkTreeView drag-source enablement has no GTK4 equivalent
     * short of a GtkListView port; the shim previously called the
     * deprecated API with an empty format list, i.e. drag was never
     * actually enabled. Keep it a no-op. */
    (void) tree_view; (void) start_button_mask;
    (void) targets; (void) n_targets; (void) actions;
}
#define gtk_tree_view_enable_model_drag_source nexarisapplets_compat_tree_view_enable_model_drag_source

#ifndef GDK_NONE
#define GDK_NONE ((GdkAtom) 0)
#endif

static inline GdkAtom
nexarisapplets_compat_drag_dest_find_target (GtkWidget       *widget,
                                   GdkDragContext *context,
                                   GtkTargetList  *target_list)
{
    (void) widget; (void) context; (void) target_list;
    return GDK_NONE;
}
#define gtk_drag_dest_find_target nexarisapplets_compat_drag_dest_find_target

static inline void
nexarisapplets_compat_drag_status (GdkDragContext *context,
                         GdkDragAction   action,
                         guint32         time)
{
    (void) context; (void) action; (void) time;
}
#define gdk_drag_status nexarisapplets_compat_drag_status

static inline GdkDragAction
nexarisapplets_compat_drag_context_get_selected_action (GdkDragContext *context)
{
    (void) context;
    return 0;
}
#define gdk_drag_context_get_selected_action nexarisapplets_compat_drag_context_get_selected_action

static inline GdkDragAction
nexarisapplets_compat_drag_context_get_actions (GdkDragContext *context)
{
    (void) context;
    return 0;
}
#define gdk_drag_context_get_actions nexarisapplets_compat_drag_context_get_actions

static inline void
nexarisapplets_compat_drag_finish (GdkDragContext *context,
                         gboolean        success,
                         gboolean        del,
                         guint32         time)
{
    (void) context; (void) success; (void) del; (void) time;
}
#define gtk_drag_finish nexarisapplets_compat_drag_finish

static inline GdkAtom
nexarisapplets_compat_selection_data_get_target (const GtkSelectionData *selection)
{
    (void) selection;
    return GDK_NONE;
}
#define gtk_selection_data_get_target nexarisapplets_compat_selection_data_get_target

static inline const guchar *
nexarisapplets_compat_selection_data_get_data (const GtkSelectionData *selection)
{
    (void) selection;
    return NULL;
}
#define gtk_selection_data_get_data nexarisapplets_compat_selection_data_get_data

static inline void
nexarisapplets_compat_menu_item_set_label (gpointer item, const gchar *label)
{
    if (GTK_IS_BUTTON (item))
        gtk_button_set_label (GTK_BUTTON (item), label);
    else if (GTK_IS_CHECK_BUTTON (item))
        gtk_check_button_set_label (GTK_CHECK_BUTTON (item), label);
}
#define gtk_menu_item_set_label nexarisapplets_compat_menu_item_set_label

static inline GdkWindow *
nexarisapplets_compat_tree_view_get_bin_window (GtkWidget *tree_view)
{
    (void) tree_view;
    return NULL;
}
#define gtk_tree_view_get_bin_window nexarisapplets_compat_tree_view_get_bin_window

/* TODO(GTK4): GtkWidget::style_updated and gtk_widget_style_get() are
 * gone; fill separator metrics with 0. */
static inline void
nexarisapplets_compat_widget_style_get (GtkWidget *widget, const gchar *first_property_name, ...)
{
    va_list args;
    const gchar *name = first_property_name;

    (void) widget;

    va_start (args, first_property_name);
    while (name != NULL)
    {
        gpointer value = va_arg (args, gpointer);

        if (g_strcmp0 (name, "horizontal-separator") == 0 ||
            g_strcmp0 (name, "vertical-separator") == 0)
            *(int *) value = 0;

        name = va_arg (args, const gchar *);
    }
    va_end (args);
}
#define gtk_widget_style_get nexarisapplets_compat_widget_style_get

/* gdk_get_default_root_window()/gdk_window_get_scale_factor() removed;
 * use the display/monitor scale factor when this code is fully ported. */
#define gdk_get_default_root_window() ((GdkWindow *) NULL)
static inline gint
nexarisapplets_compat_gdk_window_get_scale_factor (GdkWindow *window)
{
    (void) window;
    return 1;
}
#define gdk_window_get_scale_factor nexarisapplets_compat_gdk_window_get_scale_factor

static inline GtkTargetList *
nexarisapplets_compat_drag_source_get_target_list (GtkWidget *widget)
{
    (void) widget;
    return NULL;
}
#define gtk_drag_source_get_target_list nexarisapplets_compat_drag_source_get_target_list

static inline GtkTargetList *
nexarisapplets_compat_drag_dest_get_target_list (GtkWidget *widget)
{
    (void) widget;
    return NULL;
}
#define gtk_drag_dest_get_target_list nexarisapplets_compat_drag_dest_get_target_list

/* GtkTargetList stubs */
static inline GtkTargetList *
nexarisapplets_compat_target_list_new (const GtkTargetEntry *targets, gint n_targets)
{
    (void) targets; (void) n_targets;
    return NULL;
}
#define gtk_target_list_new nexarisapplets_compat_target_list_new

static inline void
nexarisapplets_compat_target_list_unref (GtkTargetList *list)
{
    (void) list;
}
#define gtk_target_list_unref nexarisapplets_compat_target_list_unref

static inline void
nexarisapplets_compat_target_list_add (GtkTargetList *list,
                             GtkTargetEntry *target,
                             guint n_targets)
{
    (void) list; (void) target; (void) n_targets;
}
#define gtk_target_list_add nexarisapplets_compat_target_list_add

static inline void
nexarisapplets_compat_target_list_add_text_targets (GtkTargetList *list, guint info)
{
    (void) list; (void) info;
}
#define gtk_target_list_add_text_targets nexarisapplets_compat_target_list_add_text_targets

/* GtkSelectionData stubs */
static inline gchar *
nexarisapplets_compat_selection_data_get_text (const GtkSelectionData *selection)
{
    (void) selection;
    return NULL;
}
#define gtk_selection_data_get_text nexarisapplets_compat_selection_data_get_text

static inline void
nexarisapplets_compat_selection_data_set_text (GtkSelectionData *selection,
                                     const gchar      *text,
                                     gint              length)
{
    (void) selection; (void) text; (void) length;
}
#define gtk_selection_data_set_text nexarisapplets_compat_selection_data_set_text

/* GTK3 also had a 1-arg form returning a GList* of URIs in some
 * versions; accept the call shape used by Caja. */
static inline gpointer
nexarisapplets_compat_selection_data_get_uris (const GtkSelectionData *selection)
{
    (void) selection;
    return NULL;
}
#define gtk_selection_data_get_uris nexarisapplets_compat_selection_data_get_uris

static inline void
nexarisapplets_compat_selection_data_set_uris (GtkSelectionData *selection,
                                     GList            *uris)
{
    (void) selection; (void) uris;
}
#define gtk_selection_data_set_uris nexarisapplets_compat_selection_data_set_uris

/* ---- GtkColorSelection / GtkColorButton -------------------------------- */

static inline GtkWidget *
nexarisapplets_compat_color_selection_dialog_new (const gchar *title, ...)
{
    (void) title;
    /* TODO: GTK4 uses GtkColorDialog (async) */
    return NULL;
}
#define gtk_color_selection_dialog_new nexarisapplets_compat_color_selection_dialog_new

static inline GtkWidget *
nexarisapplets_compat_color_selection_dialog_get_color_selection (GtkWidget *dialog)
{
    (void) dialog;
    return NULL;
}
#define gtk_color_selection_dialog_get_color_selection nexarisapplets_compat_color_selection_dialog_get_color_selection

static inline void
nexarisapplets_compat_color_selection_get_current_color (GtkWidget *selection,
                                               GdkColor  *color)
{
    (void) selection;
    if (color)
        memset (color, 0, sizeof (GdkColor));
}
#define gtk_color_selection_get_current_color nexarisapplets_compat_color_selection_get_current_color

static inline GtkWidget *
nexarisapplets_compat_color_button_new (void)
{
    return NULL;
}
#define gtk_color_button_new nexarisapplets_compat_color_button_new

static inline void
nexarisapplets_compat_color_button_set_color (GtkWidget *button, const GdkColor *color)
{
    (void) button; (void) color;
}
#define gtk_color_button_set_color nexarisapplets_compat_color_button_set_color

static inline void
nexarisapplets_compat_color_button_get_color (GtkWidget *button, GdkColor *color)
{
    (void) button;
    if (color)
        memset (color, 0, sizeof (GdkColor));
}
#define gtk_color_button_get_color nexarisapplets_compat_color_button_get_color

static inline gchar *
nexarisapplets_compat_gdk_color_to_string (const GdkColor *color)
{
    if (color == NULL)
        return NULL;
    return g_strdup_printf ("#%02x%02x%02x",
                            (color->red >> 8) & 0xff,
                            (color->green >> 8) & 0xff,
                            (color->blue >> 8) & 0xff);
}
#define gdk_color_to_string nexarisapplets_compat_gdk_color_to_string

/* ---- file chooser GTK3 API --------------------------------------------- */

static inline gchar *
nexarisapplets_compat_file_chooser_get_filename (GtkFileChooser *chooser)
{
    GFile *file;
    gchar *path = NULL;

    /* No synchronous replacement exists in GTK4 (GtkFileDialog
     * is async); this shim is the one place the deprecated
     * getter is called. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    file = gtk_file_chooser_get_file (chooser);
#pragma GCC diagnostic pop
    if (file != NULL)
    {
        path = g_file_get_path (file);
        g_object_unref (file);
    }
    return path;
}
#define gtk_file_chooser_get_filename nexarisapplets_compat_file_chooser_get_filename

static inline char **
nexarisapplets_compat_file_chooser_get_filenames (GtkFileChooser *chooser)
{
    GListModel *files;
    char **result = NULL;
    guint n, i;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    files = gtk_file_chooser_get_files (chooser);
#pragma GCC diagnostic pop
    if (files == NULL)
        return NULL;

    n = g_list_model_get_n_items (files);
    result = g_new0 (char *, n + 1);
    for (i = 0; i < n; i++)
    {
        GFile *file = g_list_model_get_item (files, i);
        result[i] = g_file_get_path (file);
        g_object_unref (file);
    }
    return result;
}
#define gtk_file_chooser_get_filenames nexarisapplets_compat_file_chooser_get_filenames

/* gtk_file_chooser_set_current_folder() in GTK4 takes (chooser, GFile *,
 * GError **) — GTK3-style string-path call sites must be ported by hand. */

static inline void
nexarisapplets_compat_file_chooser_set_current_name (GtkFileChooser *chooser,
                                           const gchar    *name)
{
    /* GTK4 file choosers handle names differently; best effort */
    (void) chooser; (void) name;
}
#define gtk_file_chooser_set_current_name nexarisapplets_compat_file_chooser_set_current_name

static inline void
nexarisapplets_compat_file_chooser_set_local_only (GtkFileChooser *chooser,
                                         gboolean        local_only)
{
    (void) chooser; (void) local_only;
}
#define gtk_file_chooser_set_local_only nexarisapplets_compat_file_chooser_set_local_only

static inline GtkWidget *
nexarisapplets_compat_file_chooser_get_preview_widget (GtkFileChooser *chooser)
{
    (void) chooser;
    return NULL;
}
#define gtk_file_chooser_get_preview_widget nexarisapplets_compat_file_chooser_get_preview_widget

static inline void
nexarisapplets_compat_file_chooser_set_preview_widget (GtkFileChooser *chooser,
                                             GtkWidget      *preview_widget)
{
    (void) chooser; (void) preview_widget;
}
#define gtk_file_chooser_set_preview_widget nexarisapplets_compat_file_chooser_set_preview_widget

static inline void
nexarisapplets_compat_file_chooser_set_preview_widget_active (GtkFileChooser *chooser,
                                                    gboolean        active)
{
    (void) chooser; (void) active;
}
#define gtk_file_chooser_set_preview_widget_active nexarisapplets_compat_file_chooser_set_preview_widget_active

static inline gchar *
nexarisapplets_compat_file_chooser_get_preview_filename (GtkFileChooser *chooser)
{
    (void) chooser;
    return NULL;
}
#define gtk_file_chooser_get_preview_filename nexarisapplets_compat_file_chooser_get_preview_filename

/* ---- misc removed widgets/APIs ------------------------------------------ */

static inline GtkWidget *
nexarisapplets_compat_hbox_new (gint spacing)
{
    return gtk_box_new (GTK_ORIENTATION_HORIZONTAL, spacing);
}
#define gtk_hbox_new nexarisapplets_compat_hbox_new

static inline GtkWidget *
nexarisapplets_compat_vbox_new (gint spacing)
{
    return gtk_box_new (GTK_ORIENTATION_VERTICAL, spacing);
}
#define gtk_vbox_new nexarisapplets_compat_vbox_new

static inline GtkWidget *
nexarisapplets_compat_vseparator_new (void)
{
    return gtk_separator_new (GTK_ORIENTATION_VERTICAL);
}
#define gtk_vseparator_new nexarisapplets_compat_vseparator_new

static inline GtkWidget *
nexarisapplets_compat_hseparator_new (void)
{
    return gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
}
#define gtk_hseparator_new nexarisapplets_compat_hseparator_new

static inline GtkWidget *
nexarisapplets_compat_scrolled_window_new_full (GtkAdjustment *hadjustment,
                                      GtkAdjustment *vadjustment,
                                      gboolean        shadow_type)
{
    (void) hadjustment; (void) vadjustment; (void) shadow_type;
    return gtk_scrolled_window_new ();
}
#define gtk_scrolled_window_new_full nexarisapplets_compat_scrolled_window_new_full

/* GTK3 gtk_scrolled_window_new(hadj, vadj) took adjustments; GTK4 takes
 * none (they are properties now). */
#define gtk_scrolled_window_new(...) gtk_scrolled_window_new ()

static inline void
nexarisapplets_compat_scrolled_window_set_shadow_type (gpointer scrolled_window,
                                            GtkShadowType type)
{
    (void) scrolled_window; (void) type;
}
#define gtk_scrolled_window_set_shadow_type nexarisapplets_compat_scrolled_window_set_shadow_type

static inline void
nexarisapplets_compat_viewport_set_shadow_type (gpointer viewport, GtkShadowType type)
{
    (void) viewport; (void) type;
}
#define gtk_viewport_set_shadow_type nexarisapplets_compat_viewport_set_shadow_type

static inline void
nexarisapplets_compat_widget_set_can_default (GtkWidget *widget, gboolean can_default)
{
    (void) widget; (void) can_default;
}
#define gtk_widget_set_can_default nexarisapplets_compat_widget_set_can_default

static inline void
nexarisapplets_compat_widget_grab_default (GtkWidget *widget)
{
    (void) widget;
}
#define gtk_widget_grab_default nexarisapplets_compat_widget_grab_default

/* gtk_widget_set_can_focus() exists in GTK4 already; no shim needed. */

static inline void
nexarisapplets_compat_toggle_button_set_mode (gpointer toggle_button, gboolean draw_as_radio)
{
    (void) toggle_button; (void) draw_as_radio;
}
#define gtk_toggle_button_set_mode nexarisapplets_compat_toggle_button_set_mode

/* GTK4: GtkCheckButton is NOT a GtkToggleButton (both derive from
 * GtkWidget/GtkButton respectively as siblings), yet legacy code uses
 * gtk_toggle_button_{get,set}_active on check buttons.  Dispatch on
 * the runtime type so both work. */
static inline void
nexarisapplets_compat_toggle_button_set_active (gpointer button, gboolean is_active)
{
    if (GTK_IS_CHECK_BUTTON (button))
        gtk_check_button_set_active (GTK_CHECK_BUTTON (button), is_active);
    else
        gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), is_active);
}

static inline gboolean
nexarisapplets_compat_toggle_button_get_active (gpointer button)
{
    if (GTK_IS_CHECK_BUTTON (button))
        return gtk_check_button_get_active (GTK_CHECK_BUTTON (button));
    return gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (button));
}

#define gtk_toggle_button_set_active(button, is_active) \
    nexarisapplets_compat_toggle_button_set_active ((button), (is_active))
#define gtk_toggle_button_get_active(button) \
    nexarisapplets_compat_toggle_button_get_active ((button))

/* GTK_TOGGLE_BUTTON() is a checked cast that spams "invalid cast"
 * criticals when legacy code applies it to GtkCheckButtons.  The
 * compat shims above dispatch on the runtime type anyway, so a plain
 * cast is sufficient and quiet. */
#undef GTK_TOGGLE_BUTTON
#define GTK_TOGGLE_BUTTON(widget) ((GtkToggleButton *) (widget))

static inline GtkWidget *
nexarisapplets_compat_radio_button_new_with_label (const gchar *label)
{
    return gtk_check_button_new_with_label (label);
}
#define gtk_radio_button_new_with_label nexarisapplets_compat_radio_button_new_with_label

/* gtk_check_button_get_group() was removed in GTK4; groups are managed
 * internally.  Return NULL so GTK3-style code compiles. */
static inline GList *
nexarisapplets_compat_check_button_get_group (GtkCheckButton *self)
{
    (void) self;
    return NULL;
}
#define gtk_check_button_get_group nexarisapplets_compat_check_button_get_group

static inline GtkWidget *
nexarisapplets_compat_radio_button_new_with_label_from_widget (GtkWidget *group,
                                                     const gchar *label)
{
    GtkWidget *button = gtk_check_button_new_with_label (label);

    /* GTK4 check-button groups take a GtkCheckButton*, not a GSList */
    if (group != NULL && GTK_IS_CHECK_BUTTON (group))
        gtk_check_button_set_group (GTK_CHECK_BUTTON (button),
                                    GTK_CHECK_BUTTON (group));
    return button;
}
#define gtk_radio_button_new_with_label_from_widget nexarisapplets_compat_radio_button_new_with_label_from_widget

static inline GtkWidget *
nexarisapplets_compat_radio_button_new (void)
{
    return gtk_check_button_new ();
}
#define gtk_radio_button_new nexarisapplets_compat_radio_button_new

static inline void
nexarisapplets_compat_radio_button_set_group (gpointer radio_button, gpointer group)
{
    /* GTK3 passed a GSList* of group members; GTK4 set_group takes a
     * single GtkCheckButton*.  Best effort: join when given a widget. */
    if (GTK_IS_CHECK_BUTTON (radio_button) &&
        GTK_IS_CHECK_BUTTON (group))
        gtk_check_button_set_group (GTK_CHECK_BUTTON (radio_button),
                                    GTK_CHECK_BUTTON (group));
}
#define gtk_radio_button_set_group nexarisapplets_compat_radio_button_set_group

static inline GList *
nexarisapplets_compat_radio_button_get_group (gpointer radio_button)
{
    (void) radio_button;
    return NULL;
}
#define gtk_radio_button_get_group nexarisapplets_compat_radio_button_get_group

static inline void
nexarisapplets_compat_window_stick (gpointer window)
{
    (void) window;
}
#define gtk_window_stick nexarisapplets_compat_window_stick

static inline void
nexarisapplets_compat_window_unstick (gpointer window)
{
    (void) window;
}
#define gtk_window_unstick nexarisapplets_compat_window_unstick

static inline void
nexarisapplets_compat_window_set_type_hint (GtkWindow         *window,
                                  GdkWindowTypeHint  hint)
{
    (void) window; (void) hint;
}
#define gtk_window_set_type_hint nexarisapplets_compat_window_set_type_hint

static inline GdkWindow *
nexarisapplets_compat_widget_get_window (GtkWidget *widget)
{
    GtkNative *native;
    GdkSurface *surface;

    /* GTK4: a widget's pixels live on the GdkSurface of its GtkNative
     * ancestor.  Only realized widgets have one. */
    if (widget == NULL || !gtk_widget_get_realized (widget))
        return NULL;

    native = gtk_widget_get_native (widget);
    if (native == NULL)
        return NULL;

    surface = gtk_native_get_surface (native);
    return (GdkWindow *) surface;
}
#define gtk_widget_get_window nexarisapplets_compat_widget_get_window

static inline GdkEvent *
nexarisapplets_compat_get_current_event (void)
{
    /* Return a heap copy: callers may keep or gdk_event_free() it, and
     * the recorded event must survive past the activate emission. */
    if (!nexarisapplets_compat_activation_event.valid)
        return NULL;
    return g_memdup2 (&nexarisapplets_compat_activation_event.event,
                      sizeof (GdkEventButton));
}
#define gtk_get_current_event nexarisapplets_compat_get_current_event

static inline void
nexarisapplets_compat_grab_add (GtkWidget *widget)
{
    (void) widget;
}
#define gtk_grab_add nexarisapplets_compat_grab_add

static inline void
nexarisapplets_compat_grab_remove (GtkWidget *widget)
{
    (void) widget;
}
#define gtk_grab_remove nexarisapplets_compat_grab_remove

/* gtk_init()/gtk_init_check() lost their argc/argv parameters in GTK4
 * (handled by GtkApplication/g_application).  gtk_init() is already
 * covered by the variadic define near the top of this header. */
#define gtk_init_check(argc, argv)  gtk_init_check ()

/* gdk_app_launch_context_set_screen() was removed; the display is set
 * when the context is created. */
#define gdk_app_launch_context_set_screen(context, screen) ((void) 0)

/* GDK_MOD1_MASK was removed; MOD1 meant Alt in GTK3. */
#ifndef GDK_MOD1_MASK
#define GDK_MOD1_MASK GDK_ALT_MASK
#endif

static gboolean
nexarisapplets_compat_option_parse_fatal (const gchar  *option_name,
                                const gchar  *value,
                                gpointer      data,
                                GError      **error)
{
    /* GLib 2.90 removed g_log_get_fatal_mask(); track the mask ourselves.
     * The default fatal mask is G_LOG_LEVEL_ERROR. */
    static GLogLevelFlags fatal_mask = G_LOG_LEVEL_ERROR;

    (void) value;
    (void) data;

    /* GLib passes the option name with leading dashes (e.g. "--g-fatal-
     * warnings"), so match by suffix. */
    if (g_str_has_suffix (option_name, "g-fatal-warnings"))
        fatal_mask |= G_LOG_LEVEL_WARNING | G_LOG_LEVEL_CRITICAL | G_LOG_LEVEL_ERROR;
    else if (g_str_has_suffix (option_name, "g-fatal-criticals"))
        fatal_mask |= G_LOG_LEVEL_CRITICAL | G_LOG_LEVEL_ERROR;
    else
        return FALSE;

    g_log_set_fatal_mask (NULL, fatal_mask);
    return TRUE;
}

/* GTK4 removed gtk_get_option_group(); provide a minimal group carrying the
 * --g-fatal-warnings/--g-fatal-criticals flags that GTK3 registered there. */
static inline GOptionGroup *
nexarisapplets_compat_get_option_group (gboolean loadgtk)
{
    static GOptionGroup *group = NULL;
    static const GOptionEntry entries[] = {
        { "g-fatal-warnings",  '\0', G_OPTION_FLAG_NO_ARG | G_OPTION_FLAG_HIDDEN,
          G_OPTION_ARG_CALLBACK, (gpointer) nexarisapplets_compat_option_parse_fatal,
          NULL, NULL },
        { "g-fatal-criticals", '\0', G_OPTION_FLAG_NO_ARG | G_OPTION_FLAG_HIDDEN,
          G_OPTION_ARG_CALLBACK, (gpointer) nexarisapplets_compat_option_parse_fatal,
          NULL, NULL },
        { NULL }
    };


    (void) loadgtk;

    if (group == NULL)
    {
        group = g_option_group_new ("GTK+", "GTK+ options",
                                    "Show GTK+ options", NULL, NULL);
        g_option_group_add_entries (group, entries);
    }

    return group;
}
#define gtk_get_option_group nexarisapplets_compat_get_option_group

static inline void
nexarisapplets_compat_widget_class_install_style_property (GtkWidgetClass *widget_class,
                                                 GParamSpec      *pspec)
{
    /* GTK4 has no style properties and the GTK3-style readers
     * (gtk_style_context_get_style()) are stubbed out, so nothing
     * consumes these specs.  Installing a READABLE spec on a class
     * without get_property() only produces criticals - skip it. */
    (void) widget_class;
    (void) pspec;
}
#define gtk_widget_class_install_style_property nexarisapplets_compat_widget_class_install_style_property

/* GTK3 signature: gtk_style_context_get_style (context, "name", &value,
 * ..., NULL); property retrieval was removed in GTK4. */
static inline void
nexarisapplets_compat_style_context_get_style (GtkStyleContext *context, ...)
{
    (void) context;
}
#define gtk_style_context_get_style nexarisapplets_compat_style_context_get_style

static inline void
nexarisapplets_compat_style_context_get (GtkStyleContext *context,
                               GtkStateFlags    flags,
                               gint             n_names,
                               ...)
{
    (void) context; (void) flags; (void) n_names;
}
#define gtk_style_context_get nexarisapplets_compat_style_context_get

/* GtkStyleProperty enum values used in the codebase */
enum
{
    CAJA_GTK_STYLE_PROPERTY_FONT = 1,
    CAJA_GTK_STYLE_PROPERTY_BACKGROUND_COLOR,
    CAJA_GTK_STYLE_PROPERTY_COLOR,
    CAJA_GTK_STYLE_PROPERTY_XTHICKNESS,
    CAJA_GTK_STYLE_PROPERTY_YTHICKNESS
};
#define GTK_STYLE_PROPERTY_FONT              CAJA_GTK_STYLE_PROPERTY_FONT
#define GTK_STYLE_PROPERTY_BACKGROUND_COLOR  CAJA_GTK_STYLE_PROPERTY_BACKGROUND_COLOR
#define GTK_STYLE_PROPERTY_COLOR             CAJA_GTK_STYLE_PROPERTY_COLOR
#define GTK_STYLE_PROPERTY_XTHICKNESS        CAJA_GTK_STYLE_PROPERTY_XTHICKNESS
#define GTK_STYLE_PROPERTY_YTHICKNESS        CAJA_GTK_STYLE_PROPERTY_YTHICKNESS

static inline void
nexarisapplets_compat_size_group_set_ignore_hidden (GtkSizeGroup *group, gboolean ignore_hidden)
{
    (void) group; (void) ignore_hidden;
}
#define gtk_size_group_set_ignore_hidden nexarisapplets_compat_size_group_set_ignore_hidden

static inline void
nexarisapplets_compat_image_set_from_surface (GtkImage *image, cairo_surface_t *surface)
{
    GtkWidget *new_image = nexarisapplets_compat_image_new_from_surface (surface);
    if (new_image != NULL)
    {
        GdkPaintable *paintable;

        /* gtk_image_new_from_* returns a floating widget; sink it so
         * the unref below does not finalize a floating reference. */
        g_object_ref_sink (new_image);
        paintable = gtk_image_get_paintable (GTK_IMAGE (new_image));
        if (paintable != NULL)
        {
            g_object_ref (paintable);
            gtk_image_set_from_paintable (image, paintable);
            g_object_unref (paintable);
        }
        g_object_unref (new_image);
    }
}
#define gtk_image_set_from_surface nexarisapplets_compat_image_set_from_surface

static inline void
nexarisapplets_compat_image_set_from_icon_name (GtkImage *image, const gchar *icon_name,
                                      GtkIconSize icon_size)
{
    (void) icon_size;
    /* parenthesised name bypasses this file's own macro */
    (gtk_image_set_from_icon_name) (image, icon_name);
}
#define gtk_image_set_from_icon_name(image, icon_name, icon_size) \
    nexarisapplets_compat_image_set_from_icon_name ((image), (icon_name), (icon_size))

static inline void
nexarisapplets_compat_image_set_from_icon_name_full (GtkImage *image, const gchar *icon_name,
                                           GtkIconSize icon_size,
                                           GtkIconLookupFlags flags)
{
    (void) icon_size; (void) flags;
    (gtk_image_set_from_icon_name) (image, icon_name);
}
#define gtk_image_set_from_icon_name_full(image, icon_name, icon_size, flags) \
    nexarisapplets_compat_image_set_from_icon_name_full ((image), (icon_name), (icon_size), (flags))

static inline void
nexarisapplets_compat_widget_set_tooltip_window (GtkWidget *widget,
                                       GtkWidget *custom_window,
                                       GtkTooltipSetFunc set_func,
                                       gpointer user_data,
                                       GDestroyNotify destroy)
{
    (void) widget; (void) custom_window; (void) set_func; (void) user_data; (void) destroy;
}
#define gtk_widget_set_tooltip_window nexarisapplets_compat_widget_set_tooltip_window

static inline void
nexarisapplets_compat_event_box_set_visible_window (GtkWidget *event_box, gboolean visible_window)
{
    (void) event_box; (void) visible_window;
}
#define gtk_event_box_set_visible_window nexarisapplets_compat_event_box_set_visible_window

static inline GtkWidget *
nexarisapplets_compat_info_bar_get_content_area (gpointer info_bar)
{
    /* GtkInfoBar was removed in GTK4; best effort: first child */
    return gtk_widget_get_first_child (info_bar);
}
#define gtk_info_bar_get_content_area nexarisapplets_compat_info_bar_get_content_area

static inline void
nexarisapplets_compat_label_set_mnemonic_widget (GtkWidget *label, GtkWidget *widget)
{
    (void) label; (void) widget;
}
#define gtk_label_set_mnemonic_widget(label, widget) \
    nexarisapplets_compat_label_set_mnemonic_widget (GTK_WIDGET (label), GTK_WIDGET (widget))

/* gtk_label_set_use_underline() exists in GTK4; no shim needed. */

/* gtk_label_set_selectable() exists in GTK4; no shim needed. */

/* gtk_dialog_set_default_response() exists in GTK4 (deprecated header);
 * no shim needed. */

/* gtk_dialog_get_content_area() takes GtkDialog* in GTK4, but GTK3 call
 * sites pass both GtkDialog* and GtkWidget*; a function-like macro casts
 * the argument so both compile. */
static inline GtkWidget *
nexarisapplets_compat_dialog_get_content_area_impl (GtkWidget *dialog)
{
    /* GtkDialog has no non-deprecated content-area accessor;
     * callers pack into the returned box. Keep the call
     * contained in this shim. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    return gtk_dialog_get_content_area (GTK_DIALOG (dialog));
#pragma GCC diagnostic pop
}
#define gtk_dialog_get_content_area(d) \
    nexarisapplets_compat_dialog_get_content_area_impl ((GtkWidget *) (d))

static inline void
nexarisapplets_compat_window_present (GtkWindow *window)
{
    gtk_window_present (window);
}

static inline void
nexarisapplets_compat_widget_set_size_request (GtkWidget *widget, gint width, gint height)
{
    gtk_widget_set_size_request (widget, width, height);
}

static inline void
nexarisapplets_compat_widget_queue_resize (GtkWidget *widget)
{
    gtk_widget_queue_resize (widget);
}

/* gdk_screen_* functions removed; approxiNexaris with the default display's
 * primary monitor geometry */
static inline GdkMonitor *
nexarisapplets_compat_screen_get_monitor (GdkScreen *screen)
{
    GListModel *monitors;
    GdkMonitor *monitor = NULL;

    monitors = gdk_display_get_monitors ((GdkDisplay *) screen);
    if (monitors != NULL && g_list_model_get_n_items (monitors) > 0)
        monitor = GDK_MONITOR (g_list_model_get_item (monitors, 0));
    return monitor;
}

static inline gint
nexarisapplets_compat_screen_get_width (GdkScreen *screen)
{
    GdkMonitor *monitor = nexarisapplets_compat_screen_get_monitor (screen);
    GdkRectangle geometry = {0, 0, 0, 0};

    if (monitor != NULL)
    {
        gdk_monitor_get_geometry (monitor, &geometry);
        g_object_unref (monitor);
    }
    return geometry.width;
}
#define gdk_screen_get_width nexarisapplets_compat_screen_get_width

static inline gint
nexarisapplets_compat_screen_get_height (GdkScreen *screen)
{
    GdkMonitor *monitor = nexarisapplets_compat_screen_get_monitor (screen);
    GdkRectangle geometry = {0, 0, 0, 0};

    if (monitor != NULL)
    {
        gdk_monitor_get_geometry (monitor, &geometry);
        g_object_unref (monitor);
    }
    return geometry.height;
}
#define gdk_screen_get_height nexarisapplets_compat_screen_get_height

static inline GdkWindow *
nexarisapplets_compat_screen_get_root_window (GdkScreen *screen)
{
    (void) screen;
    return NULL;
}
#define gdk_screen_get_root_window nexarisapplets_compat_screen_get_root_window

static inline GdkDisplay *
nexarisapplets_compat_screen_get_display (GdkScreen *screen)
{
    return (GdkDisplay *) screen;
}
#define gdk_screen_get_display nexarisapplets_compat_screen_get_display


/* ---- More GTK3 Gdk/Gtk shims needed by gtk4-compat ports ---- */

#ifndef gdk_screen_get_default
#undef gdk_screen_get_default
#define gdk_screen_get_default() gdk_display_get_default()
#endif

#ifndef gdk_display_get_monitor_at_window
#define gdk_display_get_monitor_at_window(disp, win) \
    gdk_display_get_monitor_at_surface ((disp), (GdkSurface *) (win))
#endif

#ifndef gdk_monitor_get_workarea
/* GTK4 has no workarea concept; approxiNexaris with the monitor geometry. */
static inline void
nexarisapplets_compat_monitor_get_workarea (GdkMonitor *monitor, GdkRectangle *rect)
{
    gdk_monitor_get_geometry (monitor, rect);
}
#define gdk_monitor_get_workarea nexarisapplets_compat_monitor_get_workarea
#endif

#ifndef gdk_window_get_device_position
static inline gboolean
nexarisapplets_compat_window_get_device_position (GdkWindow *window, GdkDevice *device,
                                        gint *x, gint *y, GdkModifierType *mask)
{
    double dx = 0.0, dy = 0.0;
    GdkModifierType m = 0;
    gboolean ret;

    ret = gdk_surface_get_device_position ((GdkSurface *) window, device,
                                           &dx, &dy, mask != NULL ? &m : NULL);
    if (x)
        *x = (gint) dx;
    if (y)
        *y = (gint) dy;
    if (mask)
        *mask = m;
    return ret;
}
#define gdk_window_get_device_position nexarisapplets_compat_window_get_device_position
#endif

#ifndef gdk_window_get_screen
#define gdk_window_get_screen(win) gdk_surface_get_display ((GdkSurface *) (win))
#endif

#ifndef gdk_window_get_origin
static inline void
nexarisapplets_compat_window_get_origin (GdkWindow *window, int *x, int *y)
{
    /* GTK4 has no public surface-geometry getter; position queries must be
     * done via GtkWindow/GtkNative or GdkToplevel state. */
    (void) window;
    if (x)
        *x = 0;
    if (y)
        *y = 0;
}
#define gdk_window_get_origin nexarisapplets_compat_window_get_origin
#endif

#ifndef gdk_window_get_width
#define gdk_window_get_width(win) gdk_surface_get_width ((GdkSurface *) (win))
#endif

#ifndef gdk_window_get_height
#define gdk_window_get_height(win) gdk_surface_get_height ((GdkSurface *) (win))
#endif

#ifndef gdk_window_focus
static inline void
nexarisapplets_compat_window_focus (GdkWindow *window)
{
    if (GDK_IS_TOPLEVEL (window))
        gdk_toplevel_focus (GDK_TOPLEVEL (window), GDK_CURRENT_TIME);
}
#define gdk_window_focus nexarisapplets_compat_window_focus
#endif

/* GdkCornerType was removed; use named cursors instead. */
#ifndef GDK_TOP_LEFT_CORNER
#define GDK_TOP_LEFT_CORNER "top_left_corner"
#define GDK_BOTTOM_LEFT_CORNER "bottom_left_corner"
#define GDK_TOP_RIGHT_CORNER "top_right_corner"
#define GDK_BOTTOM_RIGHT_CORNER "bottom_right_corner"
#endif

#ifndef gdk_cursor_new_for_display
/* GTK4 gdk_cursor_new_from_name() has no display argument. */
#define gdk_cursor_new_for_display(display, name) \
    gdk_cursor_new_from_name ((name), NULL)
#endif

/* GTK3 GdkEventMask values were replaced by EelCanvasEventMask for the
 * canvas.  These bit values match EelCanvasEventMask in eel-canvas.h;
 * code that needs real GTK4 event masks must be ported by hand. */
#ifndef GDK_BUTTON_RELEASE_MASK
#define GDK_BUTTON_PRESS_MASK       (1 << 0)
#define GDK_BUTTON_RELEASE_MASK     (1 << 1)
#define GDK_POINTER_MOTION_MASK     (1 << 2)
#define GDK_KEY_PRESS_MASK          (1 << 3)
#define GDK_KEY_RELEASE_MASK        (1 << 4)
#define GDK_ENTER_NOTIFY_MASK       (1 << 5)
#define GDK_LEAVE_NOTIFY_MASK       (1 << 6)
#define GDK_EXPOSURE_MASK           (1 << 7)
#define GDK_FOCUS_CHANGE_MASK       (1 << 8)
#define GDK_SCROLL_MASK             (1 << 9)
#define GDK_ALL_EVENTS_MASK         0x3ff
#endif

/* gdk_window_create_similar_surface() was renamed when GdkWindow
 * became GdkSurface; the argument order is identical. */
#define gdk_window_create_similar_surface gdk_surface_create_similar_surface

/* gtk_widget_set_events()/gtk_widget_add_events() are gone in GTK4
 * (event delivery is via GtkEventController).  No-op them; the
 * *_event signal shims below install controllers where needed. */
static inline void
nexarisapplets_compat_widget_set_events (GtkWidget *widget, gint events)
{
    (void) widget; (void) events;
}
#define gtk_widget_set_events nexarisapplets_compat_widget_set_events

static inline gint
nexarisapplets_compat_widget_get_events (GtkWidget *widget)
{
    (void) widget;
    return 0;
}
#define gtk_widget_get_events nexarisapplets_compat_widget_get_events

#ifndef GDK_2BUTTON_PRESS
/* GTK4 removed multi-button press events; approxiNexaris with BUTTON_PRESS. */
#define GDK_2BUTTON_PRESS GDK_BUTTON_PRESS
#define GDK_3BUTTON_PRESS GDK_BUTTON_PRESS
#endif

#ifndef gtk_window_move
static inline void
nexarisapplets_compat_window_move (GtkWindow *window, int x, int y)
{
    (void) window;
    (void) x;
    (void) y;
    /* TODO: GTK4 has no gtk_window_move(); use gtk_window_set_default_size()
     * or a positioning surface where supported. */
}
#define gtk_window_move nexarisapplets_compat_window_move
#endif

#ifndef gtk_widget_event
static inline gboolean
nexarisapplets_compat_widget_event (GtkWidget *widget, GdkEvent *event)
{
    (void) widget;
    (void) event;
    return FALSE;
}
#define gtk_widget_event nexarisapplets_compat_widget_event
#endif

#ifndef gtk_widget_send_focus_change
static inline void
nexarisapplets_compat_widget_send_focus_change (GtkWidget *widget, GdkEvent *event)
{
    (void) widget;
    (void) event;
}
#define gtk_widget_send_focus_change nexarisapplets_compat_widget_send_focus_change
#endif

#ifndef gtk_true
static inline gboolean
nexarisapplets_compat_gtk_true (void)
{
    return TRUE;
}
#define gtk_true nexarisapplets_compat_gtk_true
#endif

#ifndef gtk_container_check_resize
static inline void
nexarisapplets_compat_container_check_resize (GtkWidget *widget)
{
    (void) widget;
}
#define gtk_container_check_resize nexarisapplets_compat_container_check_resize
#endif

#ifndef GTK_LAYOUT
/* GtkLayout was removed from GTK4 (the opaque GtkLayout typedef above is
 * kept for source compatibility).  Positions are ignored (TODO: port
 * positioning via allocation/snapshot or a custom container). */
#define GTK_LAYOUT(widget) ((GtkLayout *) (widget))
static inline void
nexarisapplets_compat_layout_put (GtkLayout *layout, GtkWidget *child,
                        int x, int y)
{
    (void) layout;
    (void) x;
    (void) y;
    gtk_widget_set_parent (child, (GtkWidget *) layout);
}
#define gtk_layout_put nexarisapplets_compat_layout_put
static inline void
nexarisapplets_compat_layout_move (GtkLayout *layout, GtkWidget *child,
                         int x, int y)
{
    (void) layout;
    (void) child;
    (void) x;
    (void) y;
}
#define gtk_layout_move nexarisapplets_compat_layout_move
static inline GdkWindow *
nexarisapplets_compat_layout_get_bin_window (GtkLayout *layout)
{
    (void) layout;
    return NULL;
}
#define gtk_layout_get_bin_window nexarisapplets_compat_layout_get_bin_window
#endif

#endif /* CAJA_GTK4_ACTION_TYPES */

/* ---- additional GTK3 stubs required by the file-manager views ---- */
/* TODO: these are compile-only stand-ins; the corresponding GTK4     */
/* ports (GMenu/GAction, GtkPopover, GdkClipboard, GtkFileChooser)    */
/* still need to be written by hand.                                  */

#ifndef CAJA_GTK4_VIEW_STUBS
#define CAJA_GTK4_VIEW_STUBS

#ifndef GDK_ACTION_DEFAULT
#define GDK_ACTION_DEFAULT        GDK_ACTION_ALL
#endif

#ifndef GDK_WINDOW_TYPE_HINT_POPUP_MENU
#define GDK_WINDOW_TYPE_HINT_POPUP_MENU ((GdkWindowTypeHint) 12)
#endif

static inline GdkWindowTypeHint
nexarisapplets_compat_window_get_type_hint (GtkWindow *window)
{
    (void) window;
    return GDK_WINDOW_TYPE_HINT_NORMAL;
}
#define gtk_window_get_type_hint nexarisapplets_compat_window_get_type_hint

static inline void
nexarisapplets_compat_window_set_focus_on_map (GtkWindow *window, gboolean setting)
{
    (void) window; (void) setting;
}
#define gtk_window_set_focus_on_map nexarisapplets_compat_window_set_focus_on_map

static inline GtkWidget *
nexarisapplets_compat_get_event_widget (const GdkEvent *event)
{
    (void) event;
    return NULL;
}
#define gtk_get_event_widget nexarisapplets_compat_get_event_widget

static inline void
nexarisapplets_compat_image_menu_item_set_image (GtkWidget *item, GtkWidget *image)
{
    (void) item; (void) image;
}
#define gtk_image_menu_item_set_image nexarisapplets_compat_image_menu_item_set_image

static inline void
nexarisapplets_compat_image_menu_item_set_always_show_image (GtkWidget *item, gboolean setting)
{
    (void) item; (void) setting;
}
#define gtk_image_menu_item_set_always_show_image nexarisapplets_compat_image_menu_item_set_always_show_image

/* GtkFileChooserButton was removed in GTK4; callers must be ported to
 * GtkFileChooserNative/GtkFileDialog. */
static inline GtkWidget *
nexarisapplets_compat_file_chooser_button_new (const gchar           *title,
                                     GtkFileChooserAction   action,
                                     ...)
{
    (void) title; (void) action;
    return NULL;
}
#define gtk_file_chooser_button_new nexarisapplets_compat_file_chooser_button_new

/* GdkScreen is typedef'd to GdkDisplay in GTK4; there is a single
 * implicit screen, so return the default display. */
static inline GdkScreen *
nexarisapplets_compat_gdk_screen_get_default (void)
{
    return gdk_display_get_default ();
}
#undef gdk_screen_get_default
#define gdk_screen_get_default nexarisapplets_compat_gdk_screen_get_default

/* Compat event memory model.  Every GdkEvent* in this port is one of
 * the plain structs defined above (real GdkEvent objects are never
 * produced — widget signals carry no events in GTK4), so the GTK4
 * refcounting API must not be used on them: gdk_event_free()/
 * gdk_event_unref() would unref non-GdkEvent memory.  Heap copies made
 * by gdk_event_copy()/gtk_get_current_event() are g_malloc()ed and are
 * released with g_free(); stack/const events are borrowed and must
 * never be freed (callers only free values they obtained from
 * gtk_get_current_event()/gdk_event_copy(), matching GTK3 ownership). */
static inline gsize
nexarisapplets_compat_event_size (GdkEventType type)
{
    /* Only the types the event shims actually fabricate need exact
     * sizes; everything else falls back to the GdkEventAny header. */
    switch (type)
    {
    case GDK_BUTTON_PRESS:
    case GDK_BUTTON_RELEASE:
        return sizeof (GdkEventButton);
    case GDK_KEY_PRESS:
    case GDK_KEY_RELEASE:
        return sizeof (GdkEventKey);
    case GDK_MOTION_NOTIFY:
        return sizeof (GdkEventMotion);
    case GDK_SCROLL:
        return sizeof (GdkEventScroll);
    case GDK_ENTER_NOTIFY:
    case GDK_LEAVE_NOTIFY:
        return sizeof (GdkEventCrossing);
    case GDK_FOCUS_CHANGE:
        return sizeof (GdkEventFocus);
    default:
        return sizeof (GdkEventAny);
    }
}

static inline GdkEvent *
nexarisapplets_compat_gdk_event_copy (const GdkEvent *event)
{
    gsize size;

    if (event == NULL)
        return NULL;
    size = nexarisapplets_compat_event_size (((const GdkEventAny *) (const void *) event)->type);
    return g_memdup2 (event, size);
}
#define gdk_event_copy nexarisapplets_compat_gdk_event_copy

static inline GdkEvent *
nexarisapplets_compat_gdk_event_ref (GdkEvent *event)
{
    /* Compat events are not refcounted; treat ref as a borrow. */
    return event;
}
#define gdk_event_ref nexarisapplets_compat_gdk_event_ref

static inline void
nexarisapplets_compat_gdk_event_unref (GdkEvent *event)
{
    g_free (event);
}
#define gdk_event_unref nexarisapplets_compat_gdk_event_unref
#define gdk_event_free nexarisapplets_compat_gdk_event_unref

static inline void
nexarisapplets_compat_gdk_event_get_scroll_deltas (const GdkEvent *event,
                                         gdouble        *dx,
                                         gdouble        *dy)
{
    const GdkEventScroll *scroll_event;

    scroll_event = (const GdkEventScroll *) (const void *) event;
    if (dx != NULL)
        *dx = scroll_event != NULL ? scroll_event->delta_x : 0;
    if (dy != NULL)
        *dy = scroll_event != NULL ? scroll_event->delta_y : 0;
}
#define gdk_event_get_scroll_deltas nexarisapplets_compat_gdk_event_get_scroll_deltas

/* GtkAction struct fields are exposed above; these accessors keep the
 * GTK3 call sites working until menus/actions are ported to GMenu. */
static inline gboolean
nexarisapplets_compat_action_get_visible (GtkAction *action)
{
    return action != NULL ? action->visible : FALSE;
}
gboolean gtk_action_get_visible (GtkAction *action);

static inline void
nexarisapplets_compat_action_set_visible (GtkAction *action, gboolean visible)
{
    if (action != NULL)
        action->visible = visible;
}
void gtk_action_set_visible (GtkAction *action, gboolean visible);

static inline const gchar *
nexarisapplets_compat_action_get_name (GtkAction *action)
{
    return action != NULL ? action->name : NULL;
}
const gchar *gtk_action_get_name (GtkAction *action);

static inline void
nexarisapplets_compat_action_set_label (GtkAction *action, const gchar *label)
{
    if (action != NULL)
    {
        g_free (action->label);
        action->label = g_strdup (label);
    }
}
void gtk_action_set_label (GtkAction *action, const gchar *label);

static inline void
nexarisapplets_compat_action_set_tooltip (GtkAction *action, const gchar *tooltip)
{
    if (action != NULL)
    {
        g_free (action->tooltip);
        action->tooltip = g_strdup (tooltip);
    }
}
void gtk_action_set_tooltip (GtkAction *action, const gchar *tooltip);

/* TODO: GtkAction has no icon fields in the compat struct; menu icons
 * are not rendered by the GtkUIManager stubs anyway. */
static inline void
nexarisapplets_compat_action_set_icon_name (GtkAction *action, const gchar *icon_name)
{
    (void) action; (void) icon_name;
}
void gtk_action_set_icon_name (GtkAction *action, const gchar *icon_name);

static inline void
nexarisapplets_compat_action_set_gicon (GtkAction *action, GIcon *icon)
{
    (void) action; (void) icon;
}
void gtk_action_set_gicon (GtkAction *action, GIcon *icon);

static inline void
nexarisapplets_compat_action_group_add_action_with_accel (GtkActionGroup *group,
                                                GtkAction      *action,
                                                const gchar    *accel)
{
    (void) accel;
    nexarisapplets_compat_action_group_add_action (group, action);
}
void gtk_action_group_add_action_with_accel (GtkActionGroup *group,
                                             GtkAction      *action,
                                             const gchar    *accel);

/* GtkToggleActionEntry/GtkRadioActionEntry kept as real structs so
 * static initializers compile; the add_*_actions functions are stubs
 * until the action code is ported to GAction/GMenu. */
/* GtkToggleActionEntry was GtkActionEntry + is_active in GTK3; since the
 * add_toggle_actions stub ignores entries anyway, alias it to
 * GtkActionEntry so sources that typedef it themselves stay compatible. */
typedef GtkActionEntry GtkToggleActionEntry;

typedef struct
{
    const gchar *name;
    const gchar *stock_id;
    const gchar *label;
    const gchar *accelerator;
    const gchar *tooltip;
    guint        value;
} GtkRadioActionEntry;

static inline void
nexarisapplets_compat_action_group_add_toggle_actions (GtkActionGroup *group,
                                             const GtkToggleActionEntry *entries,
                                             guint n_entries,
                                             gpointer user_data)
{
    (void) group; (void) entries; (void) n_entries; (void) user_data;
}
void gtk_action_group_add_toggle_actions (GtkActionGroup *group,
                                          const GtkToggleActionEntry *entries,
                                          guint n_entries,
                                          gpointer user_data);

static inline void
nexarisapplets_compat_action_group_add_radio_actions (GtkActionGroup *group,
                                            const GtkRadioActionEntry *entries,
                                            guint n_entries,
                                            gint value,
                                            GCallback callback,
                                            gpointer user_data)
{
    (void) group; (void) entries; (void) n_entries;
    (void) value; (void) callback; (void) user_data;
}
void gtk_action_group_add_radio_actions (GtkActionGroup *group,
                                         const GtkRadioActionEntry *entries,
                                         guint n_entries,
                                         gint value,
                                         GCallback callback,
                                         gpointer user_data);

static inline gint
nexarisapplets_compat_radio_action_get_current_value (GtkRadioAction *action)
{
    /* TODO: track the selected radio value once actions are ported */
    (void) action;
    return 0;
}
gint gtk_radio_action_get_current_value (GtkRadioAction *action);

#endif /* CAJA_GTK4_VIEW_STUBS */

/* ---- misc GTK3 API stubs ---------------------------------------------- */

/* GtkToggleAction/GtkRadioAction cast macros */
#define GTK_TOGGLE_ACTION(obj) ((GtkToggleAction *) (obj))
#define GTK_RADIO_ACTION(obj)  ((GtkRadioAction *) (obj))

void gtk_action_group_set_visible (GtkActionGroup *group, gboolean visible);

static inline void
nexarisapplets_compat_action_group_remove_action (GtkActionGroup *group,
                                        gpointer         action_name)
{
    (void) group; (void) action_name;
}
void gtk_action_group_remove_action (GtkActionGroup *group,
                                      gpointer         action_or_name);

static inline void
nexarisapplets_compat_action_group_set_translation_domain (GtkActionGroup *group,
                                                 const gchar    *domain)
{
    (void) group; (void) domain;
}
void gtk_action_group_set_translation_domain (GtkActionGroup *group,
                                              const gchar    *domain);

static inline void
nexarisapplets_compat_accel_map_add_entry (const gchar *accel_path,
                                 guint         accel_key,
                                 GdkModifierType accel_mods)
{
    (void) accel_path; (void) accel_key; (void) accel_mods;
}
#define gtk_accel_map_add_entry nexarisapplets_compat_accel_map_add_entry

/* GtkAccelMap was removed in GTK4. */
typedef struct _GtkAccelMap GtkAccelMap;
typedef void (*GtkAccelMapForeach) (gpointer data,
                                    guint accel_key,
                                    GdkModifierType accel_mods,
                                    GtkAccelMap *accel_map,
                                    const gchar *accel_path);

static inline void
nexarisapplets_compat_accel_map_save (const gchar *file_name)
{
    (void) file_name;
}
#define gtk_accel_map_save nexarisapplets_compat_accel_map_save

static inline void
nexarisapplets_compat_accel_map_load (const gchar *file_name)
{
    (void) file_name;
}
#define gtk_accel_map_load nexarisapplets_compat_accel_map_load

/* gtk_accel_map_get() in GTK3 returned the global GtkAccelMap*. */
static inline GtkAccelMap *
nexarisapplets_compat_accel_map_get (void)
{
    return NULL;
}
#define gtk_accel_map_get nexarisapplets_compat_accel_map_get

static inline GtkAccelMap *
nexarisapplets_compat_accel_map_new (void)
{
    return NULL;
}
#define gtk_accel_map_new nexarisapplets_compat_accel_map_new

static inline void
nexarisapplets_compat_accel_map_free (GtkAccelMap *accel_map)
{
    (void) accel_map;
}
#define gtk_accel_map_free nexarisapplets_compat_accel_map_free

static inline void
nexarisapplets_compat_accel_map_foreach (GtkAccelMap         *accel_map,
                               GtkAccelMapForeach  foreach_func,
                               gpointer             data)
{
    (void) accel_map; (void) foreach_func; (void) data;
}
#define gtk_accel_map_foreach nexarisapplets_compat_accel_map_foreach

static inline void
nexarisapplets_compat_accel_map_foreach_unlocked (GtkAccelMap        *accel_map,
                                        GtkAccelMapForeach foreach_func,
                                        gpointer            data)
{
    (void) accel_map; (void) foreach_func; (void) data;
}
#define gtk_accel_map_foreach_unlocked nexarisapplets_compat_accel_map_foreach_unlocked

static inline void
nexarisapplets_compat_accel_map_change_entry (const gchar *accel_path,
                                    guint         accel_key,
                                    GdkModifierType accel_mods,
                                    gboolean       replace)
{
    (void) accel_path; (void) accel_key; (void) accel_mods; (void) replace;
}
#define gtk_accel_map_change_entry nexarisapplets_compat_accel_map_change_entry

static inline guint
nexarisapplets_compat_accel_map_lookup (const gchar *accel_path)
{
    (void) accel_path;
    return 0;
}
#define gtk_accel_map_lookup nexarisapplets_compat_accel_map_lookup

static inline void
nexarisapplets_compat_accel_map_lock (void)
{
}
#define gtk_accel_map_lock nexarisapplets_compat_accel_map_lock

static inline void
nexarisapplets_compat_accel_map_unlock (void)
{
}
#define gtk_accel_map_unlock nexarisapplets_compat_accel_map_unlock

/* GtkSelectionData: set/format/length helpers */
static inline void
nexarisapplets_compat_selection_data_set (GtkSelectionData *selection,
                                GdkAtom           type,
                                gint              format,
                                const guchar     *data,
                                gint              length)
{
    (void) selection; (void) type; (void) format; (void) data; (void) length;
}
#define gtk_selection_data_set nexarisapplets_compat_selection_data_set

static inline gint
nexarisapplets_compat_selection_data_get_format (const GtkSelectionData *selection)
{
    (void) selection;
    return 0;
}
#define gtk_selection_data_get_format nexarisapplets_compat_selection_data_get_format

static inline gint
nexarisapplets_compat_selection_data_get_length (const GtkSelectionData *selection)
{
    (void) selection;
    return 0;
}
#define gtk_selection_data_get_length nexarisapplets_compat_selection_data_get_length

/* gtk_drag_set_icon_*() variants that GTK4 dropped */
static inline void
nexarisapplets_compat_drag_set_icon_surface (gpointer        context,
                                   cairo_surface_t *surface)
{
    (void) context; (void) surface;
}
#define gtk_drag_set_icon_surface nexarisapplets_compat_drag_set_icon_surface

static inline void
nexarisapplets_compat_drag_set_icon_pixbuf (GdkDragContext *context,
                                  GdkPixbuf      *pixbuf,
                                  gint hot_x, gint hot_y)
{
    (void) context; (void) pixbuf; (void) hot_x; (void) hot_y;
}
#define gtk_drag_set_icon_pixbuf nexarisapplets_compat_drag_set_icon_pixbuf

static inline void
nexarisapplets_compat_drag_set_icon_name (GdkDragContext *context,
                                const gchar    *icon_name,
                                gint hot_x, gint hot_y)
{
    (void) context; (void) icon_name; (void) hot_x; (void) hot_y;
}
#define gtk_drag_set_icon_name nexarisapplets_compat_drag_set_icon_name

/* gdk_window_get_state() -> GTK4 uses gdk_toplevel_get_state() on the
 * surface's toplevel; approxiNexaris with 0. */
static inline guint32
nexarisapplets_compat_gdk_window_get_state (GdkWindow *window)
{
    (void) window;
    return 0;
}
#define gdk_window_get_state nexarisapplets_compat_gdk_window_get_state

static inline void
nexarisapplets_compat_gdk_window_set_cursor (GdkWindow *window, GdkCursor *cursor)
{
    (void) window; (void) cursor;
}
#define gdk_window_set_cursor nexarisapplets_compat_gdk_window_set_cursor

/* Removed GdkEventType masks */
#ifndef GDK_PROPERTY_CHANGE_MASK
#define GDK_PROPERTY_CHANGE_MASK 0
#endif
#ifndef GDK_WATCH
/* GTK3 defined GDK_WATCH as the cursor *name* string for
 * gdk_cursor_new_for_display(). */
#define GDK_WATCH "watch"
#endif

static inline void
nexarisapplets_compat_widget_add_events (GtkWidget *widget, gint events)
{
    (void) widget; (void) events;
}
#define gtk_widget_add_events nexarisapplets_compat_widget_add_events

/* gtk_invisible_new_for_screen() -> GtkWindow placeholder */
static inline GtkWidget *
nexarisapplets_compat_invisible_new_for_screen (gpointer screen)
{
    (void) screen;
    return gtk_window_new ();
}
#define gtk_invisible_new_for_screen nexarisapplets_compat_invisible_new_for_screen

static inline GdkScreen *
nexarisapplets_compat_display_get_default_screen (GdkDisplay *display)
{
    /* GdkScreen is GdkDisplay in GTK4; there is only ever one
     * "screen" per display. */
    return display;
}
#define gdk_display_get_default_screen nexarisapplets_compat_display_get_default_screen

/* X11 selection ownership (desktop selection handling) */
static inline gboolean
nexarisapplets_compat_selection_owner_set_for_display (GdkDisplay    *display,
                                             GtkWidget      *owner,
                                             GdkAtom         selection,
                                             guint32         time)
{
    (void) display; (void) owner; (void) selection; (void) time;
    return FALSE;
}
#define gtk_selection_owner_set_for_display nexarisapplets_compat_selection_owner_set_for_display

static inline gboolean
nexarisapplets_compat_selection_owner_set_for_screen (gpointer       screen,
                                            GtkWidget     *owner,
                                            GdkAtom        selection,
                                            guint32        time,
                                            gboolean       send_event)
{
    (void) screen; (void) owner; (void) selection; (void) time; (void) send_event;
    return FALSE;
}
#define gtk_selection_owner_set_for_screen nexarisapplets_compat_selection_owner_set_for_screen

/* GdkEventSelection was removed. */
typedef struct _GdkEventSelection GdkEventSelection;

/* gtk_window_get_position()/get_size() -> GTK4 has no direct accessors;
 * approxiNexaris with default values. */
static inline void
nexarisapplets_compat_window_get_position (GtkWindow *window, gint *x, gint *y)
{
    (void) window;
    if (x) *x = 0;
    if (y) *y = 0;
}
#define gtk_window_get_position nexarisapplets_compat_window_get_position

static inline void
nexarisapplets_compat_window_get_size (GtkWindow *window, gint *width, gint *height)
{
    (void) window;
    if (width) *width = 0;
    if (height) *height = 0;
}
#define gtk_window_get_size nexarisapplets_compat_window_get_size

/* CSS provider: GTK4 dropped the priority argument. */
#define gtk_css_provider_load_from_path(provider, path, ...) \
    (gtk_css_provider_load_from_path) ((provider), (path))
#define gtk_css_provider_load_from_data(provider, data, length, ...) \
    (gtk_css_provider_load_from_data) ((provider), (data), (length))

/* gtk_style_context_add_provider_for_screen() -> display variant */
static inline void
nexarisapplets_compat_style_context_add_provider_for_screen (gpointer       screen,
                                                   GtkStyleProvider *provider,
                                                   guint           priority)
{
    (void) screen; (void) provider; (void) priority;
}
#define gtk_style_context_add_provider_for_screen nexarisapplets_compat_style_context_add_provider_for_screen

static inline void
nexarisapplets_compat_icon_theme_append_search_path (GtkIconTheme *theme,
                                           const gchar *path)
{
    (void) theme; (void) path;
}
#define gtk_icon_theme_append_search_path nexarisapplets_compat_icon_theme_append_search_path

/* NOTE: gtk_style_context_get_color() keeps its GTK4 2-arg signature;
 * GTK3 3-arg call sites must be updated in the ported sources. */

/* GTK_STYLE_CLASS_PRIMARY_TOOLBAR (GTK3 style class) */
#ifndef GTK_STYLE_CLASS_PRIMARY_TOOLBAR
#define GTK_STYLE_CLASS_PRIMARY_TOOLBAR "primary-toolbar"
#endif

/* gdk_atom_intern() -> fake atom via quark (GTK4 has no GdkAtom;
 * content types are plain strings). */
static inline GdkAtom
nexarisapplets_compat_atom_intern (const gchar *atom_name, gboolean only_if_exists)
{
    (void) only_if_exists;
    return (GdkAtom) g_quark_from_string (atom_name);
}
#define gdk_atom_intern nexarisapplets_compat_atom_intern

/* X11 atom conversion (approximation; real X atoms unavailable in
 * backend-independent GTK4). */
static inline guint32
nexarisapplets_compat_x11_atom_to_xatom_for_display (GdkDisplay *display,
                                           GdkAtom     atom)
{
    (void) display; (void) atom;
    return 0;
}
#define gdk_x11_atom_to_xatom_for_display nexarisapplets_compat_x11_atom_to_xatom_for_display

static inline GdkAtom
nexarisapplets_compat_x11_xatom_to_atom_for_display (GdkDisplay *display,
                                           guint32     xatom)
{
    (void) display; (void) xatom;
    return 0;
}
#define gdk_x11_xatom_to_atom_for_display nexarisapplets_compat_x11_xatom_to_atom_for_display

/* ------------------------------------------------------------------ */
/* GTK3 widget *_event signal shims                                     */
/*                                                                      */
/* The GtkWidget event signals (button_press_event, key_press_event,   */
/* motion_notify_event, ...) were removed in GTK4 in favour of          */
/* GtkEventController/GtkGesture.  These helpers install the matching   */
/* controller and adapt the legacy callback signature by synthesizing  */
/* the compat GdkEvent* structs declared near the top of this header.  */
/*                                                                      */
/* Usage: replace                                                        */
/*   g_signal_connect (w, "button_press_event", G_CALLBACK (cb), d);    */
/* with                                                                 */
/*   nexarisapplets_compat_connect_button_press (w, cb, d);                       */
/* The legacy handler keeps its (widget, GdkEventX *, data) signature.  */
/* Handlers returning gboolean have their return honoured where the    */
/* GTK4 signal has one; GtkGestureClick pressed/released are void, so  */
/* those returns are dropped (the event is still consumed by the       */
/* gesture itself).                                                     */
/* ------------------------------------------------------------------ */

typedef struct
{
    GCallback callback;
    gpointer  data;
} CajaCompatEventHook;

static inline void
nexarisapplets_compat_hook_free (gpointer  data,
                       GClosure *closure)
{
    (void) closure;
    g_free (data);
}

static inline GtkWidget *
nexarisapplets_compat_event_hook_widget (GtkEventController *controller)
{
    return gtk_event_controller_get_widget (controller);
}

static inline guint32
nexarisapplets_compat_event_time (void)
{
    /* GDK event timestamps are milliseconds; monotonic time is a
     * compatible timebase for the handlers that consume it. */
    return (guint32) (g_get_monotonic_time () / 1000);
}

/* Extract widget-relative x/y from a compat event struct.  All events
 * flowing through this port are the compat structs above (real GdkEvent
 * objects are never produced — gtk_get_current_event() is stubbed), so
 * this is safe to call on any event pointer the legacy code passes
 * around.  Returns FALSE for event kinds without a position. */
static inline gboolean
nexarisapplets_compat_event_get_xy (const GdkEvent *event,
                          double        *x,
                          double        *y)
{
    const GdkEventAny *any = (const GdkEventAny *) (const void *) event;

    switch (any->type)
    {
    case GDK_BUTTON_PRESS:
    case GDK_BUTTON_RELEASE:
        *x = ((const GdkEventButton *) (const void *) event)->x;
        *y = ((const GdkEventButton *) (const void *) event)->y;
        return TRUE;
    case GDK_MOTION_NOTIFY:
        *x = ((const GdkEventMotion *) (const void *) event)->x;
        *y = ((const GdkEventMotion *) (const void *) event)->y;
        return TRUE;
    case GDK_SCROLL:
        *x = ((const GdkEventScroll *) (const void *) event)->x;
        *y = ((const GdkEventScroll *) (const void *) event)->y;
        return TRUE;
    case GDK_ENTER_NOTIFY:
    case GDK_LEAVE_NOTIFY:
        *x = ((const GdkEventCrossing *) (const void *) event)->x;
        *y = ((const GdkEventCrossing *) (const void *) event)->y;
        return TRUE;
    default:
        return FALSE;
    }
}

/* GdkEvent accessor shims.  Every event struct produced by this port
 * shares the GdkEventAny header layout (type/window/send_event/time/
 * state), so the generic accessors can read it directly.  Real GdkEvent
 * objects never reach this code (gtk_get_current_event() is stubbed),
 * which is what makes it safe to shadow the GTK4 accessors. */

static inline GdkEventType
nexarisapplets_compat_gdk_event_get_event_type (const GdkEvent *event)
{
    return ((const GdkEventAny *) (const void *) event)->type;
}
#define gdk_event_get_event_type nexarisapplets_compat_gdk_event_get_event_type

static inline gboolean
nexarisapplets_compat_gdk_event_get_position (GdkEvent *event,
                                    double   *x,
                                    double   *y)
{
    return nexarisapplets_compat_event_get_xy (event, x, y);
}
#define gdk_event_get_position nexarisapplets_compat_gdk_event_get_position

static inline GdkModifierType
nexarisapplets_compat_gdk_event_get_modifier_state (const GdkEvent *event)
{
    return ((const GdkEventAny *) (const void *) event)->state;
}
#define gdk_event_get_modifier_state nexarisapplets_compat_gdk_event_get_modifier_state

static inline guint32
nexarisapplets_compat_gdk_event_get_time (const GdkEvent *event)
{
    return ((const GdkEventAny *) (const void *) event)->time;
}
#define gdk_event_get_time nexarisapplets_compat_gdk_event_get_time

static inline guint
nexarisapplets_compat_gdk_key_event_get_keyval (const GdkEvent *event)
{
    return ((const GdkEventKey *) (const void *) event)->keyval;
}
#define gdk_key_event_get_keyval nexarisapplets_compat_gdk_key_event_get_keyval

static inline guint
nexarisapplets_compat_gdk_button_event_get_button (const GdkEvent *event)
{
    return ((const GdkEventButton *) (const void *) event)->button;
}
#define gdk_button_event_get_button nexarisapplets_compat_gdk_button_event_get_button

/* ---- button press / release (GtkGestureClick) ---- */

static inline void
nexarisapplets_compat_button_event_common (GtkGestureClick *gesture,
                                 guint            n_press,
                                 double           x,
                                 double           y,
                                 gboolean         is_release,
                                 gpointer         user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventButton event;

    widget = nexarisapplets_compat_event_hook_widget (GTK_EVENT_CONTROLLER (gesture));

    memset (&event, 0, sizeof (event));
    event.type = is_release ? GDK_BUTTON_RELEASE : GDK_BUTTON_PRESS;
    event.button = gtk_gesture_single_get_current_button
        (GTK_GESTURE_SINGLE (gesture));
    event.n_press = n_press;
    event.x = x;
    event.y = y;
    event.state = gtk_event_controller_get_current_event_state
        (GTK_EVENT_CONTROLLER (gesture));
    event.time = nexarisapplets_compat_event_time ();
    event.time_msec = event.time;

    ((gboolean (*) (GtkWidget *, GdkEventButton *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline void
nexarisapplets_compat_button_pressed_cb (GtkGestureClick *gesture,
                               guint            n_press,
                               double           x,
                               double           y,
                               gpointer         user_data)
{
    nexarisapplets_compat_button_event_common (gesture, n_press, x, y, FALSE,
                                     user_data);
}

static inline void
nexarisapplets_compat_button_released_cb (GtkGestureClick *gesture,
                                guint            n_press,
                                double           x,
                                double           y,
                                gpointer         user_data)
{
    nexarisapplets_compat_button_event_common (gesture, n_press, x, y, TRUE,
                                     user_data);
}

static inline GtkGestureClick *
nexarisapplets_compat_new_button_gesture (GtkWidget *widget)
{
    GtkGestureClick *gesture = GTK_GESTURE_CLICK (gtk_gesture_click_new ());

    /* button 0 = all buttons; GTK3 handlers saw every button. */
    gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (gesture));
    return gesture;
}

static inline gulong
nexarisapplets_compat_connect_button_press (gpointer     widget,
                                  GCallback    callback,
                                  gpointer     data)
{
    CajaCompatEventHook *hook;
    GtkGestureClick *gesture;

    hook = g_new0 (CajaCompatEventHook, 1);
    hook->callback = callback;
    hook->data = data;

    gesture = nexarisapplets_compat_new_button_gesture ((GtkWidget *) widget);
    /* The hook is freed by the signal's destroy notify when the
     * connection is disconnected or the gesture is finalized. */
    return g_signal_connect_data (gesture, "pressed",
                                  G_CALLBACK (nexarisapplets_compat_button_pressed_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_button_release (gpointer     widget,
                                    GCallback    callback,
                                    gpointer     data)
{
    CajaCompatEventHook *hook;
    GtkGestureClick *gesture;
    gulong handler_id;

    hook = g_new0 (CajaCompatEventHook, 1);
    hook->callback = callback;
    hook->data = data;

    gesture = nexarisapplets_compat_new_button_gesture ((GtkWidget *) widget);
    handler_id = g_signal_connect_data (gesture, "released",
                                        G_CALLBACK (nexarisapplets_compat_button_released_cb),
                                        hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
    return handler_id;
}

/* GTK3 name variants use '-' instead of '_' */
static inline gulong
nexarisapplets_compat_connect_button_press_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexarisapplets_compat_connect_button_press (widget, callback, data);
}

static inline gulong
nexarisapplets_compat_connect_button_release_dash (gpointer     widget,
                                         GCallback    callback,
                                         gpointer     data)
{
    return nexarisapplets_compat_connect_button_release (widget, callback, data);
}

/* ---- key press / release (GtkEventControllerKey) ---- */

static inline gboolean
nexarisapplets_compat_key_event_common (GtkEventControllerKey *controller,
                              guint                  keyval,
                              guint                  keycode,
                              GdkModifierType        state,
                              gboolean                is_release,
                              gpointer                user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventKey event;

    widget = nexarisapplets_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    memset (&event, 0, sizeof (event));
    event.type = is_release ? GDK_KEY_RELEASE : GDK_KEY_PRESS;
    event.keyval = keyval;
    event.hardware_keycode = (guint8) keycode;
    event.group = 0;
    event.state = state;
    event.time = nexarisapplets_compat_event_time ();
    event.time_msec = event.time;
    event.length = 0;
    event.string[0] = '\0';

    return ((gboolean (*) (GtkWidget *, GdkEventKey *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline gboolean
nexarisapplets_compat_key_pressed_cb (GtkEventControllerKey *controller,
                            guint                  keyval,
                            guint                  keycode,
                            GdkModifierType        state,
                            gpointer                user_data)
{
    return nexarisapplets_compat_key_event_common (controller, keyval, keycode,
                                         state, FALSE, user_data);
}

static inline gboolean
nexarisapplets_compat_key_released_cb (GtkEventControllerKey *controller,
                             guint                  keyval,
                             guint                  keycode,
                             GdkModifierType        state,
                             gpointer                user_data)
{
    return nexarisapplets_compat_key_event_common (controller, keyval, keycode,
                                         state, TRUE, user_data);
}

static inline GtkEventControllerKey *
nexarisapplets_compat_new_key_controller (GtkWidget *widget)
{
    GtkEventControllerKey *controller =
        GTK_EVENT_CONTROLLER_KEY (gtk_event_controller_key_new ());

    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (controller));
    return controller;
}

static inline gulong
nexarisapplets_compat_connect_key_press (gpointer     widget,
                               GCallback    callback,
                               gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerKey *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_key_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "key-pressed",
                                  G_CALLBACK (nexarisapplets_compat_key_pressed_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_key_press_dash (gpointer     widget,
                                    GCallback    callback,
                                    gpointer     data)
{
    return nexarisapplets_compat_connect_key_press (widget, callback, data);
}

/* Capture-phase variant: the handler runs before the widget's own
 * controllers, approximating GTK3 signal order for "event_after"-style
 * post-processing that must still see keys the widget consumes. */
static inline gulong
nexarisapplets_compat_connect_key_press_capture (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerKey *controller;
    gulong handler_id;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_key_controller ((GtkWidget *) widget);
    gtk_event_controller_set_propagation_phase
        (GTK_EVENT_CONTROLLER (controller), GTK_PHASE_CAPTURE);
    handler_id = g_signal_connect_data (controller, "key-pressed",
                                        G_CALLBACK (nexarisapplets_compat_key_pressed_cb),
                                        hook, (GClosureNotify) nexarisapplets_compat_hook_free,
                                        0);
    return handler_id;
}

static inline gulong
nexarisapplets_compat_connect_key_release (gpointer     widget,
                                 GCallback    callback,
                                 gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerKey *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_key_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "key-released",
                                  G_CALLBACK (nexarisapplets_compat_key_released_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_key_release_dash (gpointer     widget,
                                      GCallback    callback,
                                      gpointer     data)
{
    return nexarisapplets_compat_connect_key_release (widget, callback, data);
}

/* ---- motion / crossing (GtkEventControllerMotion) ---- */

static inline gboolean
nexarisapplets_compat_motion_cb (GtkEventControllerMotion *controller,
                       double                    x,
                       double                    y,
                       gpointer                   user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventMotion event;

    widget = nexarisapplets_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    memset (&event, 0, sizeof (event));
    event.type = GDK_MOTION_NOTIFY;
    event.x = x;
    event.y = y;
    event.state = gtk_event_controller_get_current_event_state
        (GTK_EVENT_CONTROLLER (controller));
    event.time = nexarisapplets_compat_event_time ();
    event.time_msec = event.time;

    return ((gboolean (*) (GtkWidget *, GdkEventMotion *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline void
nexarisapplets_compat_crossing_cb (GtkEventControllerMotion *controller,
                         double                    x,
                         double                    y,
                         gboolean                   entering,
                         gpointer                   user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventCrossing event;

    widget = nexarisapplets_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    memset (&event, 0, sizeof (event));
    event.type = entering ? GDK_ENTER_NOTIFY : GDK_LEAVE_NOTIFY;
    event.mode = GDK_CROSSING_NORMAL;
    event.detail = GDK_NOTIFY_UNKNOWN;
    event.x = (guint16) x;
    event.y = (guint16) y;
    event.state = gtk_event_controller_get_current_event_state
        (GTK_EVENT_CONTROLLER (controller));

    ((void (*) (GtkWidget *, GdkEventCrossing *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline void
nexarisapplets_compat_enter_cb (GtkEventControllerMotion *controller,
                      double                    x,
                      double                    y,
                      gpointer                   user_data)
{
    nexarisapplets_compat_crossing_cb (controller, x, y, TRUE, user_data);
}

static inline void
nexarisapplets_compat_leave_cb (GtkEventControllerMotion *controller,
                      double                    x,
                      double                    y,
                      gpointer                   user_data)
{
    nexarisapplets_compat_crossing_cb (controller, x, y, FALSE, user_data);
}

static inline GtkEventControllerMotion *
nexarisapplets_compat_new_motion_controller (GtkWidget *widget)
{
    GtkEventControllerMotion *controller =
        GTK_EVENT_CONTROLLER_MOTION (gtk_event_controller_motion_new ());

    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (controller));
    return controller;
}

static inline gulong
nexarisapplets_compat_connect_motion_notify (gpointer     widget,
                                   GCallback    callback,
                                   gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerMotion *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_motion_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "motion",
                                  G_CALLBACK (nexarisapplets_compat_motion_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_motion_notify_dash (gpointer     widget,
                                        GCallback    callback,
                                        gpointer     data)
{
    return nexarisapplets_compat_connect_motion_notify (widget, callback, data);
}

static inline gulong
nexarisapplets_compat_connect_enter_notify (gpointer     widget,
                                  GCallback    callback,
                                  gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerMotion *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_motion_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "enter",
                                  G_CALLBACK (nexarisapplets_compat_enter_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_enter_notify_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexarisapplets_compat_connect_enter_notify (widget, callback, data);
}

static inline gulong
nexarisapplets_compat_connect_leave_notify (gpointer     widget,
                                  GCallback    callback,
                                  gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerMotion *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_motion_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "leave",
                                  G_CALLBACK (nexarisapplets_compat_leave_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_leave_notify_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexarisapplets_compat_connect_leave_notify (widget, callback, data);
}

/* ---- scroll (GtkEventControllerScroll) ---- */

static inline gboolean
nexarisapplets_compat_scroll_cb (GtkEventControllerScroll *controller,
                       double                    dx,
                       double                    dy,
                       gpointer                   user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventScroll event;

    widget = nexarisapplets_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    memset (&event, 0, sizeof (event));
    event.type = GDK_SCROLL;
    if (dy < 0)
        event.direction = GDK_SCROLL_UP;
    else if (dy > 0)
        event.direction = GDK_SCROLL_DOWN;
    else if (dx < 0)
        event.direction = GDK_SCROLL_LEFT;
    else if (dx > 0)
        event.direction = GDK_SCROLL_RIGHT;
    else
        event.direction = GDK_SCROLL_SMOOTH;
    event.delta_x = dx;
    event.delta_y = dy;
    event.state = gtk_event_controller_get_current_event_state
        (GTK_EVENT_CONTROLLER (controller));
    event.time = nexarisapplets_compat_event_time ();
    event.time_msec = event.time;

    return ((gboolean (*) (GtkWidget *, GdkEventScroll *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline gulong
nexarisapplets_compat_connect_scroll_event (gpointer     widget,
                                  GCallback    callback,
                                  gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerScroll *controller;

    hook->callback = callback;
    hook->data = data;

    controller = GTK_EVENT_CONTROLLER_SCROLL
        (gtk_event_controller_scroll_new
         (GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES));
    gtk_widget_add_controller ((GtkWidget *) widget,
                               GTK_EVENT_CONTROLLER (controller));
    return g_signal_connect_data (controller, "scroll",
                                  G_CALLBACK (nexarisapplets_compat_scroll_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_scroll_event_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexarisapplets_compat_connect_scroll_event (widget, callback, data);
}

/* ---- focus in / out (GtkEventControllerFocus) ---- */

static inline void
nexarisapplets_compat_focus_cb (GtkEventControllerFocus *controller,
                      gboolean                  entering,
                      gpointer                   user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventFocus event;

    widget = nexarisapplets_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    memset (&event, 0, sizeof (event));
    /* GTK4 merged focus in/out into GDK_FOCUS_CHANGE; the compat
     * struct's `in` field carries the direction for legacy handlers. */
    event.type = GDK_FOCUS_CHANGE;
    event.in = entering;
    event.state = gtk_event_controller_get_current_event_state
        (GTK_EVENT_CONTROLLER (controller));
    event.time = nexarisapplets_compat_event_time ();

    ((void (*) (GtkWidget *, GdkEventFocus *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline void
nexarisapplets_compat_focus_enter_cb (GtkEventControllerFocus *controller,
                            gpointer                  user_data)
{
    nexarisapplets_compat_focus_cb (controller, TRUE, user_data);
}

static inline void
nexarisapplets_compat_focus_leave_cb (GtkEventControllerFocus *controller,
                            gpointer                  user_data)
{
    nexarisapplets_compat_focus_cb (controller, FALSE, user_data);
}

static inline GtkEventControllerFocus *
nexarisapplets_compat_new_focus_controller (GtkWidget *widget)
{
    GtkEventControllerFocus *controller =
        GTK_EVENT_CONTROLLER_FOCUS (gtk_event_controller_focus_new ());

    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (controller));
    return controller;
}

static inline gulong
nexarisapplets_compat_connect_focus_in (gpointer     widget,
                              GCallback    callback,
                              gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerFocus *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_focus_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "enter",
                                  G_CALLBACK (nexarisapplets_compat_focus_enter_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_focus_in_dash (gpointer     widget,
                                   GCallback    callback,
                                   gpointer     data)
{
    return nexarisapplets_compat_connect_focus_in (widget, callback, data);
}

static inline gulong
nexarisapplets_compat_connect_focus_out (gpointer     widget,
                               GCallback    callback,
                               gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerFocus *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_focus_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "leave",
                                  G_CALLBACK (nexarisapplets_compat_focus_leave_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free, 0);
}

static inline gulong
nexarisapplets_compat_connect_focus_out_dash (gpointer     widget,
                                    GCallback    callback,
                                    gpointer     data)
{
    return nexarisapplets_compat_connect_focus_out (widget, callback, data);
}

/* ---- delete_event -> close-request (GtkWindow only) ---- */

static inline gboolean
nexarisapplets_compat_delete_event_cb (GtkWindow  *window,
                             gpointer    user_data)
{
    CajaCompatEventHook *hook = user_data;
    GdkEventAny event;

    memset (&event, 0, sizeof (event));
    event.type = GDK_DELETE;
    event.time = nexarisapplets_compat_event_time ();

    return ((gboolean (*) (GtkWidget *, GdkEventAny *, gpointer))
        hook->callback) (GTK_WIDGET (window), &event, hook->data);
}

static inline gulong
nexarisapplets_compat_connect_delete_event (gpointer     widget,
                                  GCallback    callback,
                                  gpointer     data)
{
    /* GTK4: GtkWindow::close-request replaces delete_event; the
     * gboolean return semantics are the same (TRUE = veto close).
     * The legacy (widget, GdkEvent*, data) signature is preserved by
     * the adapter thunk above. */
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);

    hook->callback = callback;
    hook->data = data;

    return g_signal_connect_data (widget, "close-request",
                                  G_CALLBACK (nexarisapplets_compat_delete_event_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free,
                                  0);
}

static inline gulong
nexarisapplets_compat_connect_delete_event_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexarisapplets_compat_connect_delete_event (widget, callback, data);
}

/* ---- root/unroot -> notify::root (GtkWidget property) ---- */

static inline void
nexarisapplets_compat_root_notify_cb (gpointer     widget,
                            GParamSpec  *pspec,
                            gpointer     user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkRoot *root;

    (void) pspec;

    root = gtk_widget_get_root (widget);

    ((void (*) (GtkWidget *, GtkRoot *, gpointer))
        hook->callback) (widget, root, hook->data);
}

static inline gulong
nexarisapplets_compat_connect_root_notify (gpointer     widget,
                                 GCallback    callback,
                                 gpointer     data)
{
    /* GTK3 GtkWidget had "root"/"unroot" signals; GTK4 exposes the
     * GtkRoot* as a property, so notify::root covers both directions.
     * The callback receives (widget, GtkRoot *root_or_NULL, data). */
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);

    hook->callback = callback;
    hook->data = data;

    return g_signal_connect_data (widget, "notify::root",
                                  G_CALLBACK (nexarisapplets_compat_root_notify_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free,
                                  0);
}

/* ---- popup-menu -> GtkEventControllerKey (Menu key / Shift+F10) ---- */

static inline gboolean
nexarisapplets_compat_popup_menu_key_cb (GtkEventControllerKey *controller,
                               guint                  keyval,
                               guint                  keycode,
                               GdkModifierType        state,
                               gpointer                user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;

    (void) keycode;

    /* GTK3 emitted ::popup-menu for the Menu key and for Shift+F10. */
    if (keyval != GDK_KEY_Menu &&
        !(keyval == GDK_KEY_F10 && (state & GDK_SHIFT_MASK) != 0))
    {
        return FALSE;
    }

    widget = nexarisapplets_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    return ((gboolean (*) (GtkWidget *, gpointer))
        hook->callback) (widget, hook->data);
}

static inline gulong
nexarisapplets_compat_connect_popup_menu (gpointer     widget,
                                GCallback    callback,
                                gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerKey *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexarisapplets_compat_new_key_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "key-pressed",
                                  G_CALLBACK (nexarisapplets_compat_popup_menu_key_cb),
                                  hook, (GClosureNotify) nexarisapplets_compat_hook_free,
                                  0);
}

static inline gulong
nexarisapplets_compat_connect_popup_menu_dash (gpointer     widget,
                                     GCallback    callback,
                                     gpointer     data)
{
    return nexarisapplets_compat_connect_popup_menu (widget, callback, data);
}

/* ---- draw -> GtkDrawingArea draw func ---------------------------------
 * GTK4 removed the GtkWidget "draw" signal entirely ("snapshot" is a
 * vfunc, not a signal).  GtkDrawingArea is the only stock widget with a
 * cairo draw hook, so bridge legacy (widget, cairo_t *, data) paint
 * callbacks through gtk_drawing_area_set_draw_func(). */

typedef struct
{
    GtkWidget *widget;
    GCallback  callback;
    gpointer   data;
} nexarisappletsCompatDrawHook;

static inline void
nexarisapplets_compat_draw_area_draw (GtkDrawingArea *area,
                           cairo_t        *cr,
                           int             width,
                           int             height,
                           gpointer        user_data)
{
    nexarisappletsCompatDrawHook *hook = user_data;

    (void) area;
    (void) width;
    (void) height;

    ((gboolean (*) (GtkWidget *, cairo_t *, gpointer)) hook->callback)
        (hook->widget, cr, hook->data);
}

static inline gulong
nexarisapplets_compat_connect_draw (gpointer     widget,
                      GCallback    callback,
                      gpointer     data)
{
    if (GTK_IS_DRAWING_AREA (widget))
    {
        nexarisappletsCompatDrawHook *hook = g_new0 (nexarisappletsCompatDrawHook, 1);

        hook->widget = (GtkWidget *) widget;
        hook->callback = callback;
        hook->data = data;

        gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (widget),
                                        nexarisapplets_compat_draw_area_draw,
                                        hook, g_free);
        return 1;
    }

    {
        static GHashTable *warned;

        if (warned == NULL)
            warned = g_hash_table_new (g_str_hash, g_str_equal);
        if (g_hash_table_add (warned, widget))
            g_warning ("nexarisapplets-gtk4-compat: cannot bridge 'draw' callback on "
                       "non-GtkDrawingArea widget %p", widget);
    }
    return 0;
}

static inline gulong
nexarisapplets_compat_connect_draw_dash (gpointer     widget,
                           GCallback    callback,
                           gpointer     data)
{
    return nexarisapplets_compat_connect_draw (widget, callback, data);
}

/* ---- GtkCellRendererPixbuf "surface" attribute --------------------
 *
 * GTK3's GtkCellRendererPixbuf had a "surface" property taking a
 * cairo_surface_t; GTK4's deprecated renderer only has "texture"
 * (GdkTexture), "pixbuf" (GdkPixbuf), "gicon" and "icon-name".
 * Tree models throughout Caja still carry cairo surfaces
 * (CAIRO_GOBJECT_TYPE_SURFACE columns), so register a GValue transform
 * cairo-surface -> GdkTexture once and use the "texture" attribute
 * name at the gtk_tree_view_column_set_attributes() call sites.
 * g_value_transform() pre-initializes the destination value, so the
 * transform must not g_value_init() it. */

static inline void
nexarisapplets_compat_surface_to_texture_transform (const GValue *src,
                                          GValue       *dest)
{
    cairo_surface_t *surface = g_value_get_boxed (src);
    GdkTexture *texture = NULL;

    if (surface != NULL &&
        cairo_surface_get_type (surface) == CAIRO_SURFACE_TYPE_IMAGE)
    {
        GdkPixbuf *pixbuf;

        pixbuf = nexarisapplets_pixbuf_from_cairo_surface (surface, 0, 0,
                                                        cairo_image_surface_get_width (surface),
                                                        cairo_image_surface_get_height (surface));
        if (pixbuf != NULL)
        {
            texture = nexarisapplets_texture_from_pixbuf (pixbuf);
            g_object_unref (pixbuf);
        }
    }
    g_value_take_object (dest, texture);
}

/* ------------------------------------------------------------------ */
/* GtkIconTheme compat (GTK3 scale/for_screen/load_surface API)        */
/* ------------------------------------------------------------------ */

/* GtkIconInfo was removed; GtkIconPaintable is the GTK4 lookup result.
 * Alias it so GTK3-style `GtkIconInfo *` declarations keep working. */
#ifndef NexarisAPPLETS_GTK4_ICON_COMPAT
#define NexarisAPPLETS_GTK4_ICON_COMPAT

typedef GtkIconPaintable GtkIconInfo;

/* GTK3 GtkIconLookupFlags::USE_BUILTIN has no GTK4 equivalent (the
 * builtin icons are always searched); map it to NONE. */
#ifndef GTK_ICON_LOOKUP_USE_BUILTIN
#define GTK_ICON_LOOKUP_USE_BUILTIN GTK_ICON_LOOKUP_NONE
#endif

static inline GtkIconTheme *
nexarisapplets_compat_icon_theme_get_for_screen (gpointer screen)
{
    (void) screen;
    return gtk_icon_theme_get_for_display (gdk_display_get_default ());
}
#define gtk_icon_theme_get_for_screen nexarisapplets_compat_icon_theme_get_for_screen

/* Rasterize a GdkPaintable into a cairo image surface via a GtkSnapshot
 * + GskRenderNode + GskCairoRenderer + GdkTexture download.  Used by
 * GTK3 call sites that still need a cairo_surface_t (custom drawing,
 * prelight icon generation, ...). */
static inline cairo_surface_t *
nexarisapplets_compat_paintable_to_surface (GdkPaintable *paintable,
                                  int           width,
                                  int           height)
{
    GtkSnapshot *snapshot;
    GskRenderNode *node;
    GskRenderer *renderer;
    GdkTexture *texture;
    gsize stride;
    cairo_surface_t *surface;
    const guint8 *data;
    int y;
    graphene_rect_t viewport = { { 0, 0 }, { (float) width, (float) height } };

    if (!paintable || width <= 0 || height <= 0)
        return NULL;

    snapshot = gtk_snapshot_new ();
    gdk_paintable_snapshot (paintable, snapshot, width, height);
    node = gtk_snapshot_free_to_node (snapshot);
    if (!node)
        return NULL;

    renderer = gsk_cairo_renderer_new ();
    if (!renderer)
    {
        gsk_render_node_unref (node);
        return NULL;
    }
    texture = gsk_renderer_render_texture (renderer, node, &viewport);
    g_object_unref (renderer);
    gsk_render_node_unref (node);
    if (!texture)
        return NULL;

    /* gdk_texture_download() gives us straight ARGB32 pixels. */
    {
        guchar *pixel_data = g_malloc (width * height * 4);
        gdk_texture_download (texture, pixel_data, width * 4);
        g_object_unref (texture);

        surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                              width, height);
        stride = cairo_image_surface_get_stride (surface);
        data = cairo_image_surface_get_data (surface);
        for (y = 0; y < height; y++)
            memcpy ((guchar *) data + y * stride,
                    pixel_data + y * width * 4,
                    MIN (stride, (gsize) width * 4));
        cairo_surface_mark_dirty (surface);
        g_free (pixel_data);
    }
    return surface;
}

static inline GtkIconPaintable *
nexarisapplets_compat_icon_theme_lookup_icon_for_scale (GtkIconTheme *theme,
                                               const gchar *icon_name,
                                               gint         size,
                                               gint         scale,
                                               GtkIconLookupFlags flags)
{
    return gtk_icon_theme_lookup_icon (theme, icon_name, NULL,
                                       size, scale,
                                       GTK_TEXT_DIR_NONE,
                                       flags & ~GTK_ICON_LOOKUP_USE_BUILTIN);
}
#define gtk_icon_theme_lookup_icon_for_scale nexarisapplets_compat_icon_theme_lookup_icon_for_scale

static inline GtkIconPaintable *
nexarisapplets_compat_icon_theme_lookup_by_gicon_for_scale (GtkIconTheme *theme,
                                                   GIcon        *icon,
                                                   gint          size,
                                                   gint          scale,
                                                   GtkIconLookupFlags flags)
{
    return gtk_icon_theme_lookup_by_gicon (theme, icon,
                                           size, scale,
                                           GTK_TEXT_DIR_NONE,
                                           flags & ~GTK_ICON_LOOKUP_USE_BUILTIN);
}
#define gtk_icon_theme_lookup_by_gicon_for_scale nexarisapplets_compat_icon_theme_lookup_by_gicon_for_scale

static inline cairo_surface_t *
nexarisapplets_compat_icon_info_load_surface (GtkIconInfo   *icon_info,
                                            GtkWidget     *for_widget,
                                            GError       **error)
{
    (void) for_widget; (void) error;
    if (!icon_info)
        return NULL;
    /* Render at the paintable's intrinsic size. */
    {
        int w = gdk_paintable_get_intrinsic_width (GDK_PAINTABLE (icon_info));
        int h = gdk_paintable_get_intrinsic_height (GDK_PAINTABLE (icon_info));
        if (w <= 0 || h <= 0)
        {
            w = 48;
            h = 48;
        }
        return nexarisapplets_compat_paintable_to_surface
            (GDK_PAINTABLE (icon_info), w, h);
    }
}
#define gtk_icon_info_load_surface nexarisapplets_compat_icon_info_load_surface

/* GTK3: gtk_icon_theme_load_surface(theme, icon_name, size, scale,
 *                                   for_widget, flags, error) */
static inline cairo_surface_t *
nexarisapplets_compat_icon_theme_load_surface (GtkIconTheme *theme,
                                             const gchar *icon_name,
                                             gint         size,
                                             gint         scale,
                                             GtkWidget    *for_widget,
                                             GtkIconLookupFlags flags,
                                             GError      **error)
{
    GtkIconPaintable *paintable;
    cairo_surface_t *surface;

    paintable = gtk_icon_theme_lookup_icon (theme, icon_name, NULL,
                                            size * scale, scale,
                                            GTK_TEXT_DIR_NONE,
                                            flags & ~GTK_ICON_LOOKUP_USE_BUILTIN);
    if (!paintable)
        return NULL;
    surface = nexarisapplets_compat_paintable_to_surface
        (GDK_PAINTABLE (paintable), size * scale, size * scale);
    /* callers expect size logical pixels; surface is size*scale device
     * pixels - GTK3 did the same (surface at scale). */
    g_object_unref (paintable);
    return surface;
}
#define gtk_icon_theme_load_surface nexarisapplets_compat_icon_theme_load_surface

/* gtk_image_set_from_animation() was removed in GTK4 (GtkImage no
 * longer aniNexariss).  Show the animation's static first frame instead. */
static inline void
nexarisapplets_compat_image_set_from_animation (GtkImage          *image,
                                             GdkPixbufAnimation *animation)
{
    /* The whole GdkPixbufAnimation API is deprecated in gdk-pixbuf
     * 2.44 in favour of paintables, but legacy callers hand us an
     * animation object; contained call below. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    GdkPixbuf *pixbuf = gdk_pixbuf_animation_get_static_image (animation);
#pragma GCC diagnostic pop

    if (pixbuf)
    {
        GdkTexture *texture = nexarisapplets_texture_from_pixbuf (pixbuf);

        if (texture)
        {
            gtk_image_set_from_paintable (image, GDK_PAINTABLE (texture));
            g_object_unref (texture);
        }
    }
    else
        gtk_image_set_from_icon_name (image, NULL, -1);
}
#define gtk_image_set_from_animation nexarisapplets_compat_image_set_from_animation

/* gtk_icon_theme_load_icon_for_scale(theme, name, size, scale, flags) ->
 * GdkPixbuf*; render via the paintable path is complex, so load the
 * icon file through the theme's resource path is not possible either.
 * Return a pixbuf via GdkTexture download when possible. */
static inline GdkPixbuf *
nexarisapplets_compat_icon_theme_load_icon_for_scale (GtkIconTheme *theme,
                                                    const gchar *icon_name,
                                                    gint         size,
                                                    gint         scale,
                                                    GtkIconLookupFlags flags,
                                                    GtkWidget    *for_widget)
{
    GtkIconPaintable *paintable;
    cairo_surface_t *surface;
    GdkPixbuf *pixbuf = NULL;

    paintable = gtk_icon_theme_lookup_icon (theme, icon_name, NULL,
                                            size * scale, scale,
                                            GTK_TEXT_DIR_NONE,
                                            flags & ~GTK_ICON_LOOKUP_USE_BUILTIN);
    (void) for_widget;
    if (!paintable)
        return NULL;
    surface = nexarisapplets_compat_paintable_to_surface
        (GDK_PAINTABLE (paintable), size * scale, size * scale);
    g_object_unref (paintable);
    if (surface)
    {
        pixbuf = nexarisapplets_pixbuf_from_cairo_surface (surface, 0, 0,
                                                        cairo_image_surface_get_width (surface),
                                                        cairo_image_surface_get_height (surface));
        cairo_surface_destroy (surface);
    }
    return pixbuf;
}
#define gtk_icon_theme_load_icon_for_scale nexarisapplets_compat_icon_theme_load_icon_for_scale

#endif /* NexarisAPPLETS_GTK4_ICON_COMPAT */

static inline void
nexarisapplets_compat_register_surface_texture_transform (void)
{
    static gboolean registered = FALSE;

    if (registered)
        return;
    registered = TRUE;

    g_value_register_transform_func (CAIRO_GOBJECT_TYPE_SURFACE,
                                     GDK_TYPE_TEXTURE,
                                     nexarisapplets_compat_surface_to_texture_transform);
}

G_END_DECLS

/* ------------------------------------------------------------------ */
/* Misc GTK3 removals                                                  */
/* ------------------------------------------------------------------ */

/* gtk_menu_popdown() -> GtkPopover popdown (compat "menus" are
 * popovers). */
static inline void
nexarisapplets_compat_menu_popdown (GtkWidget *menu)
{
    if (GTK_IS_POPOVER (menu))
        gtk_popover_popdown (GTK_POPOVER (menu));
}
#define gtk_menu_popdown nexarisapplets_compat_menu_popdown

/* gtk_action_get_proxies() -> GSList of proxy widgets (internal
 * storage is a GList). */
static inline GSList *
nexarisapplets_compat_action_get_proxies (GtkAction *action)
{
    GSList *result = NULL;
    GList *l;

    if (!action)
        return NULL;
    for (l = action->proxies; l; l = l->next)
        result = g_slist_append (result, l->data);
    return result;
}
#define gtk_action_get_proxies nexarisapplets_compat_action_get_proxies

/* GtkFontButton was renamed GtkFontDialogButton in GTK4. */
#ifndef GTK_FONT_BUTTON
#define GTK_FONT_BUTTON(widget) GTK_FONT_DIALOG_BUTTON (widget)
typedef GtkFontDialogButton GtkFontButton;
#endif

static inline const gchar *
nexarisapplets_compat_font_button_get_font_name (gpointer button)
{
    PangoFontDescription *desc;
    gchar *name;

    desc = gtk_font_dialog_button_get_font_desc (GTK_FONT_DIALOG_BUTTON (button));
    if (!desc)
        return NULL;
    name = pango_font_description_to_string (desc);
    /* callers treat the result as borrowed; keep it alive on the
     * widget, replacing any previous value. */
    g_object_set_data_full (G_OBJECT (button), "nexaris-font-name",
                            name, g_free);
    return name;
}
#define gtk_font_button_get_font_name nexarisapplets_compat_font_button_get_font_name

static inline void
nexarisapplets_compat_font_button_set_font_name (gpointer button,
                                               const gchar *name)
{
    PangoFontDescription *desc = pango_font_description_from_string (name);
    gtk_font_dialog_button_set_font_desc (GTK_FONT_DIALOG_BUTTON (button), desc);
    pango_font_description_free (desc);
}
#define gtk_font_button_set_font_name nexarisapplets_compat_font_button_set_font_name

/* gtk_window_resize() is gone; set_default_size covers the pre-map
 * case which is how these applets use it. */
static inline void
nexarisapplets_compat_window_resize (GtkWindow *window, int width, int height)
{
    gtk_window_set_default_size (window, width, height);
}
#define gtk_window_resize nexarisapplets_compat_window_resize

static inline void
nexarisapplets_compat_window_iconify (GtkWindow *window)
{
    gtk_window_minimize (window);
}
#define gtk_window_iconify nexarisapplets_compat_window_iconify

/* gtk_widget_override_{background_color,color,font}() were removed in
 * GTK4 in favour of CSS.  Reimplement them with a per-widget
 * GtkCssProvider keyed by a unique class so the visual result matches
 * the GTK3 behaviour (including per-state rules). */

static inline void
nexarisapplets_compat_gstring_free_full (gpointer data)
{
    g_string_free ((GString *) data, TRUE);
}

static inline const gchar *
nexarisapplets_compat_state_pseudo (GtkStateFlags state)
{
    if (state & GTK_STATE_FLAG_BACKDROP)   return ":backdrop";
    if (state & GTK_STATE_FLAG_SELECTED)   return ":selected";
    if (state & GTK_STATE_FLAG_CHECKED)    return ":checked";
    if (state & GTK_STATE_FLAG_ACTIVE)     return ":active";
    if (state & GTK_STATE_FLAG_PRELIGHT)   return ":hover";
    if (state & GTK_STATE_FLAG_INSENSITIVE) return ":disabled";
    return "";
}

static inline void
nexarisapplets_compat_widget_css_add_rule (GtkWidget   *widget,
                                        const gchar *selector_suffix,
                                        const gchar *declarations)
{
    GtkCssProvider *provider;
    GString        *rules;
    gchar          *css;
    const gchar    *cls;

    provider = g_object_get_data (G_OBJECT (widget), "nexaris-override-css");
    rules    = g_object_get_data (G_OBJECT (widget), "nexaris-override-rules");
    cls      = g_object_get_data (G_OBJECT (widget), "nexaris-override-class");

    if (!provider)
    {
        cls = g_strdup_printf ("nexaris-override-%p", (gpointer) widget);
        g_object_set_data_full (G_OBJECT (widget), "nexaris-override-class",
                                (gpointer) cls, g_free);
        gtk_widget_add_css_class (widget, cls);

        rules = g_string_new (NULL);
        g_object_set_data_full (G_OBJECT (widget), "nexaris-override-rules",
                                rules, nexarisapplets_compat_gstring_free_full);

        provider = gtk_css_provider_new ();
        g_object_set_data_full (G_OBJECT (widget), "nexaris-override-css",
                                provider, g_object_unref);
        gtk_style_context_add_provider_for_display
            (gtk_widget_get_display (widget),
             GTK_STYLE_PROVIDER (provider),
             GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }

    css = g_strdup_printf (".%s%s { %s }\n", cls, selector_suffix, declarations);
    g_string_append (rules, css);
    g_free (css);

    gtk_css_provider_load_from_string (provider, rules->str);
}

static inline gchar *
nexarisapplets_compat_rgba_css (const GdkRGBA *color)
{
    gchar *s = gdk_rgba_to_string (color);
    return s;
}

static inline void
nexarisapplets_compat_widget_override_background_color (GtkWidget *widget,
                                              GtkStateFlags state,
                                              const GdkRGBA *color)
{
    gchar *rgba = nexarisapplets_compat_rgba_css (color);
    gchar *decl = g_strdup_printf ("background-color: %s;", rgba);

    nexarisapplets_compat_widget_css_add_rule
        (widget, nexarisapplets_compat_state_pseudo (state), decl);

    g_free (decl);
    g_free (rgba);
}
#define gtk_widget_override_background_color nexarisapplets_compat_widget_override_background_color

static inline void
nexarisapplets_compat_widget_override_color (GtkWidget *widget,
                                   GtkStateFlags state,
                                   const GdkRGBA *color)
{
    gchar *rgba = nexarisapplets_compat_rgba_css (color);
    gchar *decl = g_strdup_printf ("color: %s;", rgba);

    nexarisapplets_compat_widget_css_add_rule
        (widget, nexarisapplets_compat_state_pseudo (state), decl);

    g_free (decl);
    g_free (rgba);
}
#define gtk_widget_override_color nexarisapplets_compat_widget_override_color

static inline void
nexarisapplets_compat_widget_override_font (GtkWidget *widget,
                                  PangoFontDescription *font_desc)
{
    gchar *font = pango_font_description_to_string (font_desc);
    gchar *decl = g_strdup_printf ("font: %s;", font);

    nexarisapplets_compat_widget_css_add_rule (widget, "", decl);

    g_free (decl);
    g_free (font);
}
#define gtk_widget_override_font nexarisapplets_compat_widget_override_font

static inline void
nexarisapplets_compat_widget_override_background_rgba (GtkWidget *widget,
                                              GtkStateFlags state,
                                              const GdkRGBA *color)
{
    nexarisapplets_compat_widget_override_background_color (widget, state, color);
}
#define gtk_widget_override_background_rgba nexarisapplets_compat_widget_override_background_rgba

/* gtk_widget_set_visual()/GdkVisual are gone in GTK4 (surfaces are
 * always ARGB-capable). */
typedef struct _GdkVisual GdkVisual;

static inline GdkVisual *
nexarisapplets_compat_screen_get_rgba_visual (gpointer screen)
{
    (void) screen;
    return NULL;
}
#define gdk_screen_get_rgba_visual nexarisapplets_compat_screen_get_rgba_visual

static inline void
nexarisapplets_compat_widget_set_visual (GtkWidget *widget, GdkVisual *visual)
{
    (void) widget; (void) visual;
}
#define gtk_widget_set_visual nexarisapplets_compat_widget_set_visual

/* gtk_widget_destroyed() was a GTK3 "destroy" signal callback that
 * NULLed a caller-held widget pointer.  GTK4 has no "destroy" signal;
 * connect this to "response"/"close-request" instead. */
static inline void
nexarisapplets_compat_widget_destroyed (GtkWidget *widget, gpointer data)
{
    gpointer *ptr = (gpointer *) data;
    (void) widget;
    if (ptr)
        *ptr = NULL;
}
#define gtk_widget_destroyed nexarisapplets_compat_widget_destroyed

/* gtk_widget_hide_on_delete() was a GTK3 delete-event callback that
 * hid the widget and consumed the event.  Pair it with
 * nexarisapplets_compat_connect_delete_event() (close-request). */
static inline gboolean
nexarisapplets_compat_widget_hide_on_delete (GtkWidget *widget,
                                           gpointer   event)
{
    (void) event;
    gtk_widget_set_visible (widget, FALSE);
    return TRUE;
}
#define gtk_widget_hide_on_delete nexarisapplets_compat_widget_hide_on_delete

/* gtk_label_set_angle() was removed in GTK4 (no rotated labels). */
static inline void
nexarisapplets_compat_label_set_angle (GtkLabel *label, gdouble angle)
{
    (void) label; (void) angle;
}
#define gtk_label_set_angle nexarisapplets_compat_label_set_angle

/* gtk_window_begin_{resize,move}_drag() were removed in GTK4 (client
 * side window moving/resizing is gone).  No-op them. */
static inline void
nexarisapplets_compat_window_begin_resize_drag (GtkWindow      *window,
                                              gint            edge,
                                              gint            button,
                                              double          x_root,
                                              double          y_root,
                                              guint32         timestamp)
{
    (void) window; (void) edge; (void) button;
    (void) x_root; (void) y_root; (void) timestamp;
}
#define gtk_window_begin_resize_drag nexarisapplets_compat_window_begin_resize_drag

static inline void
nexarisapplets_compat_window_begin_move_drag (GtkWindow *window,
                                            gint       button,
                                            double     x_root,
                                            double     y_root,
                                            guint32    timestamp)
{
    (void) window; (void) button; (void) x_root; (void) y_root;
    (void) timestamp;
}
#define gtk_window_begin_move_drag nexarisapplets_compat_window_begin_move_drag

#ifndef GDK_WINDOW_EDGE_NORTH_WEST
#define GDK_WINDOW_EDGE_NORTH_WEST    GDK_SURFACE_EDGE_NORTH_WEST
#define GDK_WINDOW_EDGE_NORTH         GDK_SURFACE_EDGE_NORTH
#define GDK_WINDOW_EDGE_NORTH_EAST    GDK_SURFACE_EDGE_NORTH_EAST
#define GDK_WINDOW_EDGE_WEST          GDK_SURFACE_EDGE_WEST
#define GDK_WINDOW_EDGE_EAST          GDK_SURFACE_EDGE_EAST
#define GDK_WINDOW_EDGE_SOUTH_WEST    GDK_SURFACE_EDGE_SOUTH_WEST
#define GDK_WINDOW_EDGE_SOUTH         GDK_SURFACE_EDGE_SOUTH
#define GDK_WINDOW_EDGE_SOUTH_EAST    GDK_SURFACE_EDGE_SOUTH_EAST
#endif

/* gtk_widget_get_allocated_size() -> GTK4 has only the per-axis
 * accessors. */
static inline void
nexarisapplets_compat_widget_get_allocated_size (GtkWidget *widget,
                                        GtkAllocation *allocation,
                                        gpointer       baseline)
{
    (void) baseline;
    allocation->width = gtk_widget_get_width (widget);
    allocation->height = gtk_widget_get_height (widget);
}
#define gtk_widget_get_allocated_size nexarisapplets_compat_widget_get_allocated_size

/* gtk_widget_get_preferred_width()/height() were removed in GTK4;
 * gtk_widget_get_preferred_size() is the replacement. */
static inline void
nexarisapplets_compat_widget_get_preferred_width (GtkWidget *widget,
                                        gint       *minimum,
                                        gint       *natural)
{
    GtkRequisition r;

    gtk_widget_get_preferred_size (widget, &r, NULL);
    if (minimum) *minimum = r.width;
    if (natural) *natural = r.width;
}
#define gtk_widget_get_preferred_width nexarisapplets_compat_widget_get_preferred_width

static inline void
nexarisapplets_compat_widget_get_preferred_height (GtkWidget *widget,
                                         gint       *minimum,
                                         gint       *natural)
{
    GtkRequisition r;

    gtk_widget_get_preferred_size (widget, NULL, &r);
    if (minimum) *minimum = r.height;
    if (natural) *natural = r.height;
}
#define gtk_widget_get_preferred_height nexarisapplets_compat_widget_get_preferred_height

/* GdkEventConfigure gained x/y in GTK3; GTK4 dropped them (window
 * position isn't reported).  Add the fields so GTK3 code compiles;
 * they stay zeroed by the compat event producers. */
#endif /* NexarisAPPLETS_GTK4_COMPAT_H */
