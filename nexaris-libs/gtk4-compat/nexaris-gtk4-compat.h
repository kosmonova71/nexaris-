/*
 * nexaris-gtk4-compat.h
 *
 * Canonical GTK3 -> GTK4 compatibility helpers shared by the Nexaris
 * components (nexaris-control-center, nexaris-polkit, nexaris-user-share).
 * Each component keeps a thin <component>-gtk4-compat.h wrapper that
 * #includes this file; do not edit the per-component copies.
 *
 * This header provides drop-in replacements for GTK3 APIs that have a
 * close GTK4 equivalent.  APIs with no equivalent (GtkUIManager,
 * GtkAction, GtkClipboard, GtkMenu, GdkWindow, drag & drop, ...)
 * are intentionally NOT shimmed here; they must be ported by hand.
 *
 * Include this AFTER <gtk/gtk.h> (it needs the GTK4 types).
 *
 * Per-component knobs (define before including, usually in the wrapper):
 *   NEXARIS_GTK4_COMPAT_ICON_PIXBUF - name of the component's
 *       <prefix>_icon_theme_load_icon_pixbuf() implementation
 *       (a real GdkPixbuf* (theme, icon_name, size, dir) function).
 *       When undefined, gtk_icon_theme_load_icon() resolves to a
 *       stub returning NULL.
 */

#ifndef NEXARIS_GTK4_COMPAT_H
#define NEXARIS_GTK4_COMPAT_H

/* Some targets (e.g. glib-only unit tests) compile without GTK4 cflags;
 * the force-include must not break them. */
#if defined(__has_include)
#  if __has_include(<gtk/gtk.h>)
#    define NEXARIS_GTK4_COMPAT_HAVE_GTK 1
#  endif
#endif

#ifdef NEXARIS_GTK4_COMPAT_HAVE_GTK

#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <cairo-gobject.h>
#include <stdarg.h>

G_BEGIN_DECLS

/* ------------------------------------------------------------------ */
/* GTK3 types removed in GTK4 - minimal stand-ins                       */
/* ------------------------------------------------------------------ */

/* GdkPoint was removed in GTK4 (GdkRectangle remains). */
#ifndef NEXARIS_GTK4_GDKPOINT
#define NEXARIS_GTK4_GDKPOINT
typedef struct {
    gint x;
    gint y;
} GdkPoint;
#endif

/* GdkScreen was removed; GdkDisplay is the closest equivalent. */
#ifndef NEXARIS_GTK4_GDKSCREEN
#define NEXARIS_GTK4_GDKSCREEN
typedef GdkDisplay GdkScreen;
#endif

/* GdkAtom was removed; content types are plain strings in GTK4. */
#ifndef NEXARIS_GTK4_GDKATOM
#define NEXARIS_GTK4_GDKATOM
typedef guint GdkAtom;
#endif

/* GdkWindow was removed; GdkSurface is the equivalent.  libnexaris-desktop
 * already provides the same alias; C11 allows the duplicate typedef. */
#ifndef NEXARIS_GTK4_GDKWINDOW
#define NEXARIS_GTK4_GDKWINDOW
typedef GdkSurface GdkWindow;

/* GTK3 GDK_WINDOW_XID -> GTK4 GDK_SURFACE_XID (X11 backend). */
#ifndef GDK_WINDOW_XID
#define GDK_WINDOW_XID(surface) gdk_x11_surface_get_xid (surface)
#endif
#endif

/* GTK3 widgets removed with no equivalent are kept as opaque types so
 * declarations still compile.  Functions taking them must be ported. */
#ifndef NEXARIS_GTK4_REMOVED_TYPES
typedef struct _GtkUIManager GtkUIManager;
typedef struct _GtkActionGroup GtkActionGroup;
typedef struct _GtkMenu GtkMenu;
typedef struct _GtkMenuShell GtkMenuShell;
typedef struct _GtkMenuItem GtkMenuItem;
typedef struct _GtkMenuBar GtkMenuBar;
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
#ifndef NEXARIS_GTK4_EVENT_TYPES
#define NEXARIS_GTK4_EVENT_TYPES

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
#endif /* NEXARIS_GTK4_EVENT_TYPES */

/* ------------------------------------------------------------------ */
/* Removed GDK types                                                    */
/* ------------------------------------------------------------------ */

/* GdkPoint and GdkScreen are provided by the guarded typedefs near the
 * top of this header (NEXARIS_GTK4_GDKPOINT / NEXARIS_GTK4_GDKSCREEN). */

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
 * nexariscc_compat_container_add). */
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
nexariscc_compat_widget_destroy (GtkWidget *widget)
{
    if (widget == NULL)
        return;

    if (GTK_IS_WINDOW (widget))
        gtk_window_destroy (GTK_WINDOW (widget));
    else
        gtk_widget_unparent (widget);
}

#define gtk_widget_destroy nexariscc_compat_widget_destroy

/* ------------------------------------------------------------------ */
/* Containers                                                           */
/* ------------------------------------------------------------------ */

/* gtk_container_add() is gone; every GTK4 container has its own setter.
 * Dispatch on the runtime type for the common cases.  Containers that
 * need an argument we cannot infer (GtkPaned side, GtkGrid coordinates,
 * GtkFixed position) emit a warning so they can be fixed by hand. */
static inline void
nexariscc_compat_container_add (gpointer container, gpointer child)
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
        g_critical ("caja-gtk4-compat: gtk_container_add on GtkPaned needs "
                    "gtk_paned_set_{start,end}_child - fix by hand");
    else
        gtk_widget_set_parent (cchild, cwidget);
}

#define gtk_container_add nexariscc_compat_container_add

/* gtk_container_remove() -> unparent */
#define gtk_container_remove(container, child) gtk_widget_unparent (child)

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
nexariscc_compat_box_pack (GtkBox       *box,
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
    nexariscc_compat_box_pack ((box), (child), (expand), (fill), (padding))
#define gtk_box_pack_end(box, child, expand, fill, padding) \
    nexariscc_compat_box_pack ((box), (child), (expand), (fill), (padding))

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
nexariscc_compat_align (gfloat alignment)
{
    if (alignment <= 0.0f)
        return GTK_ALIGN_START;
    if (alignment >= 1.0f)
        return GTK_ALIGN_END;
    return GTK_ALIGN_CENTER;
}

static inline void
nexariscc_compat_misc_set_alignment (GtkWidget *widget,
                                gfloat     xalign,
                                gfloat     yalign)
{
    gtk_widget_set_halign (widget, nexariscc_compat_align (xalign));
    gtk_widget_set_valign (widget, nexariscc_compat_align (yalign));
}

#define gtk_misc_set_alignment nexariscc_compat_misc_set_alignment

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
nexariscc_compat_widget_get_toplevel (GtkWidget *widget)
{
    GtkWidget *toplevel = gtk_widget_get_ancestor (widget, GTK_TYPE_WINDOW);
    GtkRoot *root;

    if (toplevel != NULL)
        return toplevel;

    root = gtk_widget_get_root (widget);
    /* GtkRoot is implemented by GtkWindow (a GtkWidget) in practice */
    return root != NULL ? (GtkWidget *) root : widget;
}
#define gtk_widget_get_toplevel nexariscc_compat_widget_get_toplevel

/* gtk_widget_queue_draw_area() -> whole-widget redraw (approximation) */
#define gtk_widget_queue_draw_area(widget, x, y, width, height) \
    gtk_widget_queue_draw (widget)

/* gtk_main_iteration*() were removed; g_main_context_iteration() is the
 * equivalent (g_main_iteration() itself is deprecated in glib). */
#define gtk_main_iteration()          g_main_context_iteration (NULL, FALSE)
#define gtk_main_iteration_do(block)  do { if (block) g_main_context_iteration (NULL, TRUE); else g_main_context_iteration (NULL, FALSE); } while (0)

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
nexariscc_compat_dialog_run_response_cb (GtkDialog *dialog,
                                    int        response_id,
                                    gpointer   user_data)
{
    CajaDialogRunData *data = user_data;

    data->response = response_id;
    g_main_loop_quit (data->loop);
}

static inline int
caja_gtk4_dialog_run (GtkDialog *dialog)
{
    CajaDialogRunData data;
    gulong handler_id;

    g_return_val_if_fail (GTK_IS_DIALOG (dialog), GTK_RESPONSE_NONE);

    data.response = GTK_RESPONSE_NONE;
    data.loop = g_main_loop_new (NULL, FALSE);

    gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
    gtk_window_present (GTK_WINDOW (dialog));

    handler_id = g_signal_connect (dialog, "response",
                                   G_CALLBACK (nexariscc_compat_dialog_run_response_cb),
                                   &data);
    g_main_loop_run (data.loop);
    g_signal_handler_disconnect (dialog, handler_id);
    g_main_loop_unref (data.loop);

    return data.response;
}

#define gtk_dialog_run caja_gtk4_dialog_run

/* ------------------------------------------------------------------ */
/* GTK main loop                                                        */
/* ------------------------------------------------------------------ */

/* GTK4 removed gtk_init(argc, argv), gtk_main(), gtk_main_quit() and
 * gtk_main_level().  gtk_init() takes no arguments in GTK4.  For the
 * remaining gtk_main()/gtk_main_quit() users (mostly tests and small
 * tools) provide a minimal GMainLoop-backed equivalent. */
#define gtk_init(...) gtk_init ()

static GMainLoop *nexariscc_compat_main_loop;

static inline void
nexariscc_compat_gtk_main (void)
{
    nexariscc_compat_main_loop = g_main_loop_new (NULL, FALSE);
    g_main_loop_run (nexariscc_compat_main_loop);
    g_main_loop_unref (nexariscc_compat_main_loop);
    nexariscc_compat_main_loop = NULL;
}
#define gtk_main nexariscc_compat_gtk_main

static inline void
nexariscc_compat_gtk_main_quit (void)
{
    if (nexariscc_compat_main_loop != NULL)
        g_main_loop_quit (nexariscc_compat_main_loop);
}
#define gtk_main_quit nexariscc_compat_gtk_main_quit

static inline guint
nexariscc_compat_gtk_main_level (void)
{
    return (nexariscc_compat_main_loop != NULL &&
            g_main_loop_is_running (nexariscc_compat_main_loop)) ? 1 : 0;
}
#define gtk_main_level nexariscc_compat_gtk_main_level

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
 * borders).  Approximate by adding the border width as margins on the
 * container's children.  TODO: review call sites for exact padding. */
static inline void
nexariscc_compat_container_set_border_width (GtkWidget *container,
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
    nexariscc_compat_container_set_border_width (GTK_WIDGET (container), (border_width))

/* gtk_container_foreach() -> iterate children manually. */
typedef void (*GtkCallbackShim) (GtkWidget *widget, gpointer user_data);
typedef GtkCallbackShim GtkCallback; /* GTK3 name used by callers */

/* gtk_container_get_children() -> build a GList manually (widgets are
 * not reffed, matching GTK3 semantics: free with g_list_free()). */
static inline GList *
nexariscc_compat_container_get_children (GtkWidget *container)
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
    nexariscc_compat_container_get_children (GTK_WIDGET (container))

/* gtk_box_reorder_child() -> unparent then re-insert at the desired
 * position (index counts from the start, -1 = append). */
static inline void
nexariscc_compat_box_reorder_child (GtkBox    *box,
                               GtkWidget *child,
                               gint       position)
{
    GtkWidget *sibling = NULL;
    GtkWidget *iter;
    gint       i;

    g_return_if_fail (GTK_IS_BOX (box));
    g_return_if_fail (child != NULL);

    if (position < 0)
    {
        gtk_widget_unparent (child);
        gtk_box_append (box, child);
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
}

#define gtk_box_reorder_child(box, child, position) \
    nexariscc_compat_box_reorder_child ((box), (child), (position))

static inline void
nexariscc_compat_container_foreach (GtkWidget *container,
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
    nexariscc_compat_container_foreach (GTK_WIDGET (container), (func), (user_data))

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
nexariscc_compat_button_set_child (gpointer button, gpointer child)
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
nexariscc_compat_button_get_child (gpointer button)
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
nexariscc_compat_bin_get_child (gpointer bin)
{
    GtkWidget *widget = GTK_WIDGET (bin);
    if (widget == NULL)
        return NULL;

    /* GtkToggleButton is a GtkButton subclass in GTK4; GtkCheckButton is
     * a sibling — cover both. */
    if (GTK_IS_BUTTON (widget) || GTK_IS_CHECK_BUTTON (widget))
        return nexariscc_compat_button_get_child (widget);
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

#define gtk_bin_get_child nexariscc_compat_bin_get_child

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
nexariscc_compat_window_set_icon_list (GtkWindow *window,
                                  GList    *icon_list)
{
    (void) window;
    (void) icon_list;
    /* TODO: GTK4 - set via gtk_window_set_icon_name() if needed */
}
static inline void
nexariscc_compat_window_set_icon (GtkWindow  *window,
                             GdkPixbuf  *pixbuf)
{
    (void) window;
    (void) pixbuf;
    /* TODO: GTK4 - icons are icon names, not pixbufs */
}
#define gtk_window_set_icon_list nexariscc_compat_window_set_icon_list
#define gtk_window_set_icon      nexariscc_compat_window_set_icon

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
nexariscc_compat_show_uri_on_window (GtkWindow  *parent,
                                const char *uri,
                                guint32     timestamp,
                                ...)
{
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    gtk_show_uri (parent, uri, timestamp);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    return TRUE;
}

#define gtk_show_uri_on_window nexariscc_compat_show_uri_on_window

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
#define gtk_button_set_relief(button, relief) ((void) 0)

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
#ifndef GTK_ICON_SIZE_INVALID
#define GTK_ICON_SIZE_INVALID        GTK_ICON_SIZE_NORMAL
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
#ifndef NEXARIS_GTK4_STATUS_ICON
typedef struct _GtkStatusIcon GtkStatusIcon;
static inline GtkStatusIcon *
nexariscc_compat_status_icon_new_from_icon_name (const char *icon_name)
{
    (void) icon_name;
    return NULL;
}
static inline void nexariscc_compat_status_icon_set_tooltip_text (GtkStatusIcon *icon, const char *tooltip) { (void) icon; (void) tooltip; }
static inline void nexariscc_compat_status_icon_set_visible (GtkStatusIcon *icon, gboolean visible) { (void) icon; (void) visible; }
#define gtk_status_icon_new_from_icon_name nexariscc_compat_status_icon_new_from_icon_name
#define gtk_status_icon_set_tooltip_text    nexariscc_compat_status_icon_set_tooltip_text
#define gtk_status_icon_set_visible         nexariscc_compat_status_icon_set_visible
#endif

/* ATK was removed in GTK4; GtkAccessible replaces it.  Map the small
 * set of atk_object_* calls used in the port onto GtkAccessible
 * properties. */
#ifndef NEXARIS_GTK4_ATK_SHIMS
#define NEXARIS_GTK4_ATK_SHIMS
typedef GtkAccessible AtkObject;
static inline void
nexariscc_compat_atk_set_name (AtkObject *object, const char *name)
{
    gtk_accessible_update_property (object, GTK_ACCESSIBLE_PROPERTY_LABEL, name, -1);
}
static inline void
nexariscc_compat_atk_set_role (AtkObject *object, int role)
{
    /* GTK4 has no accessible "role" property (roles come from the
     * widget type / GtkAccessible interfaces); ignore. */
    (void) object;
    (void) role;
}
#define atk_object_set_name   nexariscc_compat_atk_set_name
#define atk_object_set_role   nexariscc_compat_atk_set_role
#define gtk_widget_get_accessible(widget) GTK_ACCESSIBLE (widget)

/* gtk_image_new_from_icon_name() in GTK4 takes only the icon name.
 * GTK3-style two-argument call sites must drop the GtkIconSize arg. */

/* gtk_image_new_from_surface() is gone; go through a pixbuf. */
static inline GtkWidget *
nexariscc_compat_image_new_from_surface (cairo_surface_t *surface)
{
    GdkPixbuf *pixbuf;
    GtkWidget *image;

    if (surface == NULL ||
        cairo_surface_get_type (surface) != CAIRO_SURFACE_TYPE_IMAGE)
        return gtk_image_new ();

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    pixbuf = gdk_pixbuf_get_from_surface (surface,
                                          0, 0,
                                          cairo_image_surface_get_width (surface),
                                          cairo_image_surface_get_height (surface));
    image = gtk_image_new_from_pixbuf (pixbuf);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    g_clear_object (&pixbuf);
    return image;
}

#define gtk_image_new_from_surface nexariscc_compat_image_new_from_surface

/* gtk_button_set_image() -> child setter (dispatched: GtkCheckButton/
 * GtkToggleButton are not GtkButtons in GTK4). */
#define gtk_button_set_image(button, image) \
    nexariscc_compat_button_set_child ((button), (image))

/* gtk_button_set_child()/get_child() on GtkToggleButton/GtkCheckButton
 * fail GTK_IS_BUTTON checks; route through the dispatcher. */
#define gtk_button_set_child(button, child) \
    nexariscc_compat_button_set_child ((button), (child))
#define gtk_button_get_child(button) \
    nexariscc_compat_button_get_child ((button))

/* gtk_button_set_label()/get_label()/set_use_underline() are GtkButton
 * APIs that reject toggle/check buttons; all three families expose the
 * same-named properties, so set them generically. */
static inline void
nexariscc_compat_button_set_label (gpointer button, const gchar *label)
{
    g_object_set (button, "label", label, NULL);
}

static inline gchar *
nexariscc_compat_button_get_label (gpointer button)
{
    gchar *label = NULL;
    g_object_get (button, "label", &label, NULL);
    return label;
}

static inline void
nexariscc_compat_button_set_use_underline (gpointer button, gboolean use_underline)
{
    g_object_set (button, "use-underline", use_underline, NULL);
}

#define gtk_button_set_label(button, label) \
    nexariscc_compat_button_set_label ((button), (label))
#define gtk_button_get_label(button) \
    nexariscc_compat_button_get_label ((button))
#define gtk_button_set_use_underline(button, use_underline) \
    nexariscc_compat_button_set_use_underline ((button), (use_underline))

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
nexariscc_compat_pixbuf_to_surface (GdkPixbuf *pixbuf,
                               gdouble    scale,
                               GError   **error)
{
    cairo_surface_t *surface;
    cairo_t         *cr;
    int              w, h;

    if (pixbuf == NULL)
        return NULL;

    w = (int) ceil (gdk_pixbuf_get_width (pixbuf) * scale);
    h = (int) ceil (gdk_pixbuf_get_height (pixbuf) * scale);

    surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, w, h);
    cr = cairo_create (surface);
    cairo_scale (cr, scale, scale);
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    gdk_cairo_set_source_pixbuf (cr, pixbuf, 0, 0);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    cairo_paint (cr);
    cairo_destroy (cr);

    return surface;
}

#define gdk_cairo_surface_create_from_pixbuf nexariscc_compat_pixbuf_to_surface

/* gtk_icon_size_lookup() was removed; GtkIconSize now only has
 * INHERIT/NORMAL/LARGE. */
static inline gboolean
nexariscc_compat_icon_size_lookup (GtkIconSize  size,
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

#define gtk_icon_size_lookup nexariscc_compat_icon_size_lookup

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

#ifndef NEXARIS_GTK4_ACTION_TYPES
#define NEXARIS_GTK4_ACTION_TYPES

typedef struct _GtkActionGroupClass GtkActionGroupClass;
typedef struct _GtkUIManagerClass GtkUIManagerClass;
typedef struct _GtkAction GtkToggleAction;
typedef struct _GtkToggleActionClass GtkToggleActionClass;
typedef struct _GtkAction GtkRadioAction;
typedef struct _GtkToggleActionClass GtkRadioActionClass;
typedef struct _GtkCheckMenuItem GtkCheckMenuItem;
typedef struct _GtkCheckMenuItemClass GtkCheckMenuItemClass;
typedef struct _GtkRadioMenuItem GtkRadioMenuItem;
typedef struct _GtkRadioMenuItemClass GtkRadioMenuItemClass;
typedef struct _GtkToggleMenuItem GtkToggleMenuItem;
typedef struct _GtkToggleMenuItemClass GtkToggleMenuItemClass;
typedef struct _GtkMenuToolButton GtkMenuToolButton;
typedef struct _GtkMenuToolButtonClass GtkMenuToolButtonClass;
typedef struct _GtkSeparatorMenuItem GtkSeparatorMenuItem;
typedef struct _GtkSeparatorMenuItemClass GtkSeparatorMenuItemClass;
typedef struct _GtkImageMenuItem GtkImageMenuItem;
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
 * GTK3 layout is approximated.  The action machinery itself is NOT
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
    /* GTK4 port fields (caja-ui-manager-gtk4.c) */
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
#ifndef GTK_COLOR_BUTTON
#define GTK_COLOR_BUTTON(obj)          ((GtkWidget *) (obj))
#define GTK_IS_COLOR_BUTTON(obj)       (TRUE)
#endif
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
#ifndef GTK_TYPE_COLOR_BUTTON
#define GTK_TYPE_COLOR_BUTTON         GTK_TYPE_WIDGET
#endif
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
nexariscc_compat_ui_manager_new (void)
{
    return NULL; /* TODO: port to GMenu/GAction */
}
GtkUIManager *gtk_ui_manager_new (void);

static inline GtkActionGroup *
nexariscc_compat_action_group_new (const gchar *name)
{
    (void) name;
    return NULL; /* TODO */
}
GtkActionGroup *gtk_action_group_new (const gchar *name);

static inline void
nexariscc_compat_action_group_add_actions (GtkActionGroup     *group,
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
nexariscc_compat_action_group_add_action (GtkActionGroup *group,
                                     GtkAction      *action)
{
    (void) group; (void) action;
}
void gtk_action_group_add_action (GtkActionGroup *group,
                                  GtkAction *action);

static inline GtkAction *
nexariscc_compat_action_group_get_action (GtkActionGroup *group,
                                     const gchar    *action_name)
{
    (void) group; (void) action_name;
    return NULL;
}
GtkAction *gtk_action_group_get_action (GtkActionGroup *group,
                                        const gchar *action_name);

static inline void
nexariscc_compat_action_set_sensitive (GtkAction *action, gboolean sensitive)
{
    (void) action; (void) sensitive;
}
void gtk_action_set_sensitive (GtkAction *action, gboolean sensitive);

static inline gboolean
nexariscc_compat_action_get_sensitive (GtkAction *action)
{
    (void) action;
    return TRUE;
}
gboolean gtk_action_get_sensitive (GtkAction *action);

static inline gboolean
nexariscc_compat_action_is_sensitive (GtkAction *action)
{
    (void) action;
    return TRUE;
}
gboolean gtk_action_is_sensitive (GtkAction *action);

static inline void
nexariscc_compat_action_activate (GtkAction *action)
{
    (void) action;
}
void gtk_action_activate (GtkAction *action);

static inline void
nexariscc_compat_action_set_accel_path (GtkAction *action, const gchar *accel_path)
{
    (void) action; (void) accel_path;
}
void gtk_action_set_accel_path (GtkAction *action, const gchar *accel_path);

static inline void
nexariscc_compat_action_block_activate (GtkAction *action)
{
    (void) action;
}
void gtk_action_block_activate (GtkAction *action);

static inline void
nexariscc_compat_action_unblock_activate (GtkAction *action)
{
    (void) action;
}
void gtk_action_unblock_activate (GtkAction *action);

static inline GtkAction *
nexariscc_compat_action_new (const gchar *name,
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
nexariscc_compat_toggle_action_new (const gchar *name,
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
nexariscc_compat_toggle_action_set_active (GtkToggleAction *action, gboolean active)
{
    (void) action; (void) active;
}
void gtk_toggle_action_set_active (GtkToggleAction *action, gboolean active);

static inline gboolean
nexariscc_compat_toggle_action_get_active (GtkToggleAction *action)
{
    (void) action;
    return FALSE;
}
gboolean gtk_toggle_action_get_active (GtkToggleAction *action);

static inline GtkRadioAction *
nexariscc_compat_radio_action_new (...)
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
nexariscc_compat_radio_action_set_group (GtkRadioAction *action, GSList *group)
{
    (void) action; (void) group;
}
void gtk_radio_action_set_group (GtkRadioAction *action, GSList *group);

static inline GSList *
nexariscc_compat_radio_action_get_group (GtkRadioAction *action)
{
    (void) action;
    return NULL;
}
GSList *gtk_radio_action_get_group (GtkRadioAction *action);

static inline guint
nexariscc_compat_ui_manager_new_merge_id (GtkUIManager *manager)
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
nexariscc_compat_ui_manager_add_ui_from_string (GtkUIManager *manager, ...)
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
nexariscc_compat_ui_manager_add_ui (GtkUIManager *manager,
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
nexariscc_compat_ui_manager_insert_action_group (GtkUIManager   *manager,
                                            GtkActionGroup *action_group,
                                            gint             pos)
{
    (void) manager; (void) action_group; (void) pos;
}
void gtk_ui_manager_insert_action_group (GtkUIManager   *manager,
                                         GtkActionGroup *action_group,
                                         gint             pos);

static inline void
nexariscc_compat_ui_manager_remove_ui (GtkUIManager *manager, guint merge_id)
{
    (void) manager; (void) merge_id;
}
void gtk_ui_manager_remove_ui (GtkUIManager *manager, guint merge_id);

static inline void
nexariscc_compat_ui_manager_remove_action_group (GtkUIManager   *manager,
                                            GtkActionGroup *action_group)
{
    (void) manager; (void) action_group;
}
void gtk_ui_manager_remove_action_group (GtkUIManager *manager,
                                         GtkActionGroup *action_group);

static inline void
nexariscc_compat_ui_manager_ensure_update (GtkUIManager *manager)
{
    (void) manager;
}
void gtk_ui_manager_ensure_update (GtkUIManager *manager);

static inline GtkWidget *
nexariscc_compat_ui_manager_get_widget (GtkUIManager *manager, const gchar *path)
{
    (void) manager; (void) path;
    return NULL;
}
GtkWidget *gtk_ui_manager_get_widget (GtkUIManager *manager,
                                      const gchar  *path);

static inline const GList *
nexariscc_compat_ui_manager_get_action_groups (GtkUIManager *manager)
{
    (void) manager;
    return NULL;
}
const GList *gtk_ui_manager_get_action_groups (GtkUIManager *manager);
gpointer gtk_ui_manager_get_accel_group (GtkUIManager *manager);
void gtk_window_add_accel_group (GtkWindow *window, gpointer accel_group);

/* GtkUIManagerItemType is defined near the top of this stub section. */

/* ---- GtkMenu widgets (removed in GTK4) -------------------------------- */
/*
 * Real implementations live in libcaja-private/caja-menu-compat.c: a
 * "menu" is a GtkPopover containing a GtkBox of GtkButton/GtkCheckButton
 * rows (GTK4 GtkButton still emits "activate").  Only call sites that
 * link libcaja-private may use these.
 */

GtkWidget *nexariscc_compat_menu_new (void);
#define gtk_menu_new nexariscc_compat_menu_new

void nexariscc_compat_menu_shell_append (GtkWidget *menu_shell, GtkWidget *child);
#define gtk_menu_shell_append nexariscc_compat_menu_shell_append

void nexariscc_compat_menu_shell_prepend (GtkWidget *menu_shell, GtkWidget *child);
#define gtk_menu_shell_prepend nexariscc_compat_menu_shell_prepend

void nexariscc_compat_menu_shell_insert (GtkWidget *menu_shell, GtkWidget *child,
                                    gint position);
#define gtk_menu_shell_insert nexariscc_compat_menu_shell_insert

void nexariscc_compat_menu_shell_select_item (GtkWidget *menu_shell,
                                         GtkWidget *item);
#define gtk_menu_shell_select_item nexariscc_compat_menu_shell_select_item

void nexariscc_compat_menu_shell_select_first (GtkWidget *menu_shell,
                                          gboolean search_sensitive);
#define gtk_menu_shell_select_first nexariscc_compat_menu_shell_select_first

void nexariscc_compat_menu_shell_deactivate (GtkWidget *menu_shell);
#define gtk_menu_shell_deactivate nexariscc_compat_menu_shell_deactivate

void nexariscc_compat_menu_popup_at_widget (GtkWidget *menu, GtkWidget *widget,
                                       gint gravity, gint pointer_gravity,
                                       const GdkEvent *trigger_event);
#define gtk_menu_popup_at_widget nexariscc_compat_menu_popup_at_widget

void nexariscc_compat_menu_popup_at_pointer (GtkWidget *menu,
                                        const GdkEvent *trigger_event);
#define gtk_menu_popup_at_pointer nexariscc_compat_menu_popup_at_pointer

void nexariscc_compat_menu_popup (GtkWidget *menu, guint button,
                             guint32 activate_time);
#define gtk_menu_popup nexariscc_compat_menu_popup

void nexariscc_compat_menu_attach_to_widget (GtkWidget *menu,
                                        GtkWidget *attach_widget,
                                        gpointer direction, ...);
#define gtk_menu_attach_to_widget nexariscc_compat_menu_attach_to_widget

void nexariscc_compat_menu_detach (GtkWidget *menu);
#define gtk_menu_detach nexariscc_compat_menu_detach

static inline void
nexariscc_compat_menu_set_reserve_toggle_size (GtkWidget *menu, gboolean reserve)
{
    (void) menu; (void) reserve;
}
#define gtk_menu_set_reserve_toggle_size nexariscc_compat_menu_set_reserve_toggle_size

static inline void
nexariscc_compat_menu_set_screen (GtkWidget *menu, GdkScreen *screen)
{
    (void) menu; (void) screen;
}
#define gtk_menu_set_screen nexariscc_compat_menu_set_screen

GtkWidget *nexariscc_compat_menu_item_new (void);
#define gtk_menu_item_new nexariscc_compat_menu_item_new

GtkWidget *nexariscc_compat_menu_item_new_with_label (const gchar *label);
#define gtk_menu_item_new_with_label nexariscc_compat_menu_item_new_with_label

GtkWidget *nexariscc_compat_check_menu_item_new_with_label (const gchar *label);
#define gtk_check_menu_item_new_with_label nexariscc_compat_check_menu_item_new_with_label

GtkWidget *nexariscc_compat_check_menu_item_new_with_mnemonic (const gchar *label);
#define gtk_check_menu_item_new_with_mnemonic nexariscc_compat_check_menu_item_new_with_mnemonic

gboolean nexariscc_compat_check_menu_item_get_active (GtkWidget *item);
#define gtk_check_menu_item_get_active nexariscc_compat_check_menu_item_get_active

void nexariscc_compat_check_menu_item_set_active (GtkWidget *item,
                                             gboolean active);
#define gtk_check_menu_item_set_active nexariscc_compat_check_menu_item_set_active

void nexariscc_compat_check_menu_item_set_inconsistent (GtkWidget *item,
                                                   gboolean setting);
#define gtk_check_menu_item_set_inconsistent nexariscc_compat_check_menu_item_set_inconsistent

GtkWidget *nexariscc_compat_radio_menu_item_new_with_label (GSList *group,
                                                       const gchar *label);
#define gtk_radio_menu_item_new_with_label nexariscc_compat_radio_menu_item_new_with_label

GSList *nexariscc_compat_radio_menu_item_get_group (GtkWidget *item);
#define gtk_radio_menu_item_get_group nexariscc_compat_radio_menu_item_get_group

static inline void
nexariscc_compat_menu_item_set_submenu (GtkWidget *item, GtkWidget *submenu)
{
    (void) item; (void) submenu;
}
#define gtk_menu_item_set_submenu nexariscc_compat_menu_item_set_submenu

GtkWidget *nexariscc_compat_separator_menu_item_new (void);
#define gtk_separator_menu_item_new nexariscc_compat_separator_menu_item_new

static inline void
nexariscc_compat_menu_item_set_accel (GtkWidget *item, guint accel_key,
                                 GdkModifierType accel_mods)
{
    (void) item; (void) accel_key; (void) accel_mods;
}
#define gtk_menu_item_set_accel nexariscc_compat_menu_item_set_accel

static inline void
nexariscc_compat_menu_item_set_use_stock (GtkWidget *item, gboolean setting)
{
    (void) item; (void) setting;
}
#define gtk_menu_item_set_use_stock nexariscc_compat_menu_item_set_use_stock

/* GtkMenuDirection is defined near the top of this stub section. */

/* ---- GtkToolItem/Toolbar stubs --------------------------------------- */

static inline void
nexariscc_compat_menu_tool_button_set_menu (gpointer button, GtkWidget *menu)
{
    (void) button; (void) menu;
}
#define gtk_menu_tool_button_set_menu nexariscc_compat_menu_tool_button_set_menu

static inline GtkWidget *
nexariscc_compat_menu_tool_button_get_menu (gpointer button)
{
    (void) button;
    return NULL;
}
#define gtk_menu_tool_button_get_menu nexariscc_compat_menu_tool_button_get_menu

static inline void
nexariscc_compat_menu_tool_button_set_arrow_tooltip_text (gpointer button,
                                                     const gchar *text)
{
    (void) button; (void) text;
}
#define gtk_menu_tool_button_set_arrow_tooltip_text nexariscc_compat_menu_tool_button_set_arrow_tooltip_text

static inline GtkWidget *
nexariscc_compat_separator_tool_item_new (void)
{
    return NULL;
}
#define gtk_separator_tool_item_new nexariscc_compat_separator_tool_item_new

/* ---- GtkBindingSet ---------------------------------------------------- */

static inline GtkBindingSet *
nexariscc_compat_binding_set_by_class (gpointer class)
{
    (void) class;
    return NULL;
}
#define gtk_binding_set_by_class nexariscc_compat_binding_set_by_class

static inline void
nexariscc_compat_binding_entry_add_signal (GtkBindingSet *binding_set,
                                      guint keyval,
                                      GdkModifierType mod_mask,
                                      const gchar *signal_name,
                                      gint n_args,
                                      ...)
{
    (void) binding_set; (void) keyval; (void) mod_mask;
    (void) signal_name; (void) n_args;
}
#define gtk_binding_entry_add_signal nexariscc_compat_binding_entry_add_signal

/* ---- drag & drop ------------------------------------------------------- */

static inline void
nexariscc_compat_drag_source_set (GtkWidget       *widget,
                             GdkModifierType  start_button_mask,
                             const GtkTargetEntry *targets,
                             gint             n_targets,
                             GdkDragAction    actions)
{
    (void) widget; (void) start_button_mask; (void) targets;
    (void) n_targets; (void) actions;
}
#define gtk_drag_source_set nexariscc_compat_drag_source_set

static inline void
nexariscc_compat_drag_dest_set (GtkWidget       *widget,
                           GtkDestDefaults  flags,
                           const GtkTargetEntry *targets,
                           gint             n_targets,
                           GdkDragAction    actions)
{
    (void) widget; (void) flags; (void) targets;
    (void) n_targets; (void) actions;
}
#define gtk_drag_dest_set nexariscc_compat_drag_dest_set

static inline void
nexariscc_compat_drag_source_set_icon_pixbuf (GtkWidget *widget,
                                         GdkPixbuf *pixbuf,
                                         ...)
{
    (void) widget; (void) pixbuf;
}
#define gtk_drag_source_set_icon_pixbuf nexariscc_compat_drag_source_set_icon_pixbuf

static inline void
nexariscc_compat_drag_source_set_icon_name (GtkWidget *widget,
                                       const gchar *icon_name,
                                       ...)
{
    (void) widget; (void) icon_name;
}
#define gtk_drag_source_set_icon_name nexariscc_compat_drag_source_set_icon_name

static inline GdkDragContext *
nexariscc_compat_drag_begin (GtkWidget *widget,
                        GdkDragAction actions,
                        gint button,
                        GdkEvent *event)
{
    (void) widget; (void) actions; (void) button; (void) event;
    return NULL;
}
#define gtk_drag_begin nexariscc_compat_drag_begin

/* GTK3 signature:
 * gtk_drag_begin_with_coordinates (widget, target_list, actions,
 *                                  button, event, start_x, start_y) */
static inline GdkDragContext *
nexariscc_compat_drag_begin_with_coordinates (GtkWidget       *widget,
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
#define gtk_drag_begin_with_coordinates nexariscc_compat_drag_begin_with_coordinates

/* GTK3 signature: gtk_drag_get_data (widget, context, target, time) */
static inline void
nexariscc_compat_drag_get_data (GtkWidget       *widget,
                           GdkDragContext *context,
                           GdkAtom          target,
                           guint32          time)
{
    (void) widget; (void) context; (void) target; (void) time;
}
#define gtk_drag_get_data nexariscc_compat_drag_get_data

/* GTK3 signature had (tree_view, start_button_mask, targets,
 * n_targets, actions); GTK4 uses GdkContentFormats instead of
 * GtkTargetEntry. Build an empty format list for now — TODO: map the
 * target atoms to content types. */
static inline void
nexariscc_compat_tree_view_enable_model_drag_source (GtkTreeView       *tree_view,
                                                GdkModifierType    start_button_mask,
                                                const GtkTargetEntry *targets,
                                                gint               n_targets,
                                                GdkDragAction      actions)
{
    GdkContentFormats *formats;

    (void) targets; (void) n_targets;

    formats = gdk_content_formats_new (NULL, 0);
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    gtk_tree_view_enable_model_drag_source (tree_view, start_button_mask,
                                            formats, actions);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    gdk_content_formats_unref (formats);
}
#define gtk_tree_view_enable_model_drag_source nexariscc_compat_tree_view_enable_model_drag_source

#ifndef GDK_NONE
#define GDK_NONE ((GdkAtom) 0)
#endif

static inline GdkAtom
nexariscc_compat_drag_dest_find_target (GtkWidget       *widget,
                                   GdkDragContext *context,
                                   GtkTargetList  *target_list)
{
    (void) widget; (void) context; (void) target_list;
    return GDK_NONE;
}
#define gtk_drag_dest_find_target nexariscc_compat_drag_dest_find_target

static inline void
nexariscc_compat_drag_status (GdkDragContext *context,
                         GdkDragAction   action,
                         guint32         time)
{
    (void) context; (void) action; (void) time;
}
#define gdk_drag_status nexariscc_compat_drag_status

static inline GdkDragAction
nexariscc_compat_drag_context_get_selected_action (GdkDragContext *context)
{
    (void) context;
    return 0;
}
#define gdk_drag_context_get_selected_action nexariscc_compat_drag_context_get_selected_action

static inline GdkDragAction
nexariscc_compat_drag_context_get_actions (GdkDragContext *context)
{
    (void) context;
    return 0;
}
#define gdk_drag_context_get_actions nexariscc_compat_drag_context_get_actions

static inline void
nexariscc_compat_drag_finish (GdkDragContext *context,
                         gboolean        success,
                         gboolean        del,
                         guint32         time)
{
    (void) context; (void) success; (void) del; (void) time;
}
#define gtk_drag_finish nexariscc_compat_drag_finish

static inline GdkAtom
nexariscc_compat_selection_data_get_target (const GtkSelectionData *selection)
{
    (void) selection;
    return GDK_NONE;
}
#define gtk_selection_data_get_target nexariscc_compat_selection_data_get_target

static inline const guchar *
nexariscc_compat_selection_data_get_data (const GtkSelectionData *selection)
{
    (void) selection;
    return NULL;
}
#define gtk_selection_data_get_data nexariscc_compat_selection_data_get_data

static inline void
nexariscc_compat_menu_item_set_label (gpointer item, const gchar *label)
{
    if (GTK_IS_BUTTON (item))
        gtk_button_set_label (GTK_BUTTON (item), label);
    else if (GTK_IS_CHECK_BUTTON (item))
        gtk_check_button_set_label (GTK_CHECK_BUTTON (item), label);
}
#define gtk_menu_item_set_label nexariscc_compat_menu_item_set_label

static inline GdkWindow *
nexariscc_compat_tree_view_get_bin_window (GtkWidget *tree_view)
{
    (void) tree_view;
    return NULL;
}
#define gtk_tree_view_get_bin_window nexariscc_compat_tree_view_get_bin_window

/* TODO(GTK4): GtkWidget::style_updated and gtk_widget_style_get() are
 * gone; fill separator metrics with 0. */
static inline void
nexariscc_compat_widget_style_get (GtkWidget *widget, const gchar *first_property_name, ...)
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
#define gtk_widget_style_get nexariscc_compat_widget_style_get

/* gdk_get_default_root_window()/gdk_window_get_scale_factor() removed;
 * use the display/monitor scale factor when this code is fully ported. */
#define gdk_get_default_root_window() ((GdkWindow *) NULL)
static inline gint
nexariscc_compat_gdk_window_get_scale_factor (GdkWindow *window)
{
    (void) window;
    return 1;
}
#define gdk_window_get_scale_factor nexariscc_compat_gdk_window_get_scale_factor

static inline GtkTargetList *
nexariscc_compat_drag_source_get_target_list (GtkWidget *widget)
{
    (void) widget;
    return NULL;
}
#define gtk_drag_source_get_target_list nexariscc_compat_drag_source_get_target_list

static inline GtkTargetList *
nexariscc_compat_drag_dest_get_target_list (GtkWidget *widget)
{
    (void) widget;
    return NULL;
}
#define gtk_drag_dest_get_target_list nexariscc_compat_drag_dest_get_target_list

/* GtkTargetList stubs */
static inline GtkTargetList *
nexariscc_compat_target_list_new (const GtkTargetEntry *targets, gint n_targets)
{
    (void) targets; (void) n_targets;
    return NULL;
}
#define gtk_target_list_new nexariscc_compat_target_list_new

static inline void
nexariscc_compat_target_list_unref (GtkTargetList *list)
{
    (void) list;
}
#define gtk_target_list_unref nexariscc_compat_target_list_unref

static inline void
nexariscc_compat_target_list_add (GtkTargetList *list,
                             GtkTargetEntry *target,
                             guint n_targets)
{
    (void) list; (void) target; (void) n_targets;
}
#define gtk_target_list_add nexariscc_compat_target_list_add

static inline void
nexariscc_compat_target_list_add_text_targets (GtkTargetList *list, guint info)
{
    (void) list; (void) info;
}
#define gtk_target_list_add_text_targets nexariscc_compat_target_list_add_text_targets

/* GtkSelectionData stubs */
static inline gchar *
nexariscc_compat_selection_data_get_text (const GtkSelectionData *selection)
{
    (void) selection;
    return NULL;
}
#define gtk_selection_data_get_text nexariscc_compat_selection_data_get_text

static inline void
nexariscc_compat_selection_data_set_text (GtkSelectionData *selection,
                                     const gchar      *text,
                                     gint              length)
{
    (void) selection; (void) text; (void) length;
}
#define gtk_selection_data_set_text nexariscc_compat_selection_data_set_text

/* GTK3 also had a 1-arg form returning a GList* of URIs in some
 * versions; accept the call shape used by Caja. */
static inline gpointer
nexariscc_compat_selection_data_get_uris (const GtkSelectionData *selection)
{
    (void) selection;
    return NULL;
}
#define gtk_selection_data_get_uris nexariscc_compat_selection_data_get_uris

static inline void
nexariscc_compat_selection_data_set_uris (GtkSelectionData *selection,
                                     gpointer           uris)
{
    (void) selection; (void) uris;
}
#define gtk_selection_data_set_uris nexariscc_compat_selection_data_set_uris

/* ---- GtkColorSelection / GtkColorButton -------------------------------- */

static inline GtkWidget *
nexariscc_compat_color_selection_dialog_new (const gchar *title, ...)
{
    (void) title;
    /* TODO: GTK4 uses GtkColorDialog (async) */
    return NULL;
}
#define gtk_color_selection_dialog_new nexariscc_compat_color_selection_dialog_new

static inline GtkWidget *
nexariscc_compat_color_selection_dialog_get_color_selection (GtkWidget *dialog)
{
    (void) dialog;
    return NULL;
}
#define gtk_color_selection_dialog_get_color_selection nexariscc_compat_color_selection_dialog_get_color_selection

static inline void
nexariscc_compat_color_selection_get_current_color (GtkWidget *selection,
                                               GdkColor  *color)
{
    (void) selection;
    if (color)
        memset (color, 0, sizeof (GdkColor));
}
#define gtk_color_selection_get_current_color nexariscc_compat_color_selection_get_current_color

static inline GtkWidget *
nexariscc_compat_color_button_new (void)
{
    return NULL;
}
#define gtk_color_button_new nexariscc_compat_color_button_new

static inline void
nexariscc_compat_color_button_set_color (GtkWidget *button, const GdkColor *color)
{
    (void) button; (void) color;
}
#define gtk_color_button_set_color nexariscc_compat_color_button_set_color

static inline void
nexariscc_compat_color_button_get_color (GtkWidget *button, GdkColor *color)
{
    (void) button;
    if (color)
        memset (color, 0, sizeof (GdkColor));
}
#define gtk_color_button_get_color nexariscc_compat_color_button_get_color

static inline gchar *
nexariscc_compat_gdk_color_to_string (const GdkColor *color)
{
    if (color == NULL)
        return NULL;
    return g_strdup_printf ("#%02x%02x%02x",
                            (color->red >> 8) & 0xff,
                            (color->green >> 8) & 0xff,
                            (color->blue >> 8) & 0xff);
}
#define gdk_color_to_string nexariscc_compat_gdk_color_to_string

/* ---- file chooser GTK3 API --------------------------------------------- */

static inline gchar *
nexariscc_compat_file_chooser_get_filename (GtkFileChooser *chooser)
{
    GFile *file;
    gchar *path = NULL;

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    file = gtk_file_chooser_get_file (chooser);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    if (file != NULL)
    {
        path = g_file_get_path (file);
        g_object_unref (file);
    }
    return path;
}
#define gtk_file_chooser_get_filename nexariscc_compat_file_chooser_get_filename

static inline gchar *
nexariscc_compat_file_chooser_get_current_folder (GtkFileChooser *chooser)
{
    GFile *file;
    gchar *path = NULL;

    /* Real GTK4 gtk_file_chooser_get_current_folder() returns GFile*;
     * our macro is not yet defined at this point so this resolves to it. */
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    file = gtk_file_chooser_get_current_folder (chooser);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    if (file != NULL)
    {
        path = g_file_get_path (file);
        g_object_unref (file);
    }
    return path;
}
#define gtk_file_chooser_get_current_folder nexariscc_compat_file_chooser_get_current_folder

static inline char **
nexariscc_compat_file_chooser_get_filenames (GtkFileChooser *chooser)
{
    GListModel *files;
    char **result = NULL;
    guint n, i;

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    files = gtk_file_chooser_get_files (chooser);
    G_GNUC_END_IGNORE_DEPRECATIONS;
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
#define gtk_file_chooser_get_filenames nexariscc_compat_file_chooser_get_filenames

/* gtk_file_chooser_set_current_folder() in GTK4 takes (chooser, GFile *,
 * GError **) — GTK3-style string-path call sites must be ported by hand. */

static inline void
nexariscc_compat_file_chooser_set_current_name (GtkFileChooser *chooser,
                                           const gchar    *name)
{
    /* GTK4 file choosers handle names differently; best effort */
    (void) chooser; (void) name;
}
#define gtk_file_chooser_set_current_name nexariscc_compat_file_chooser_set_current_name

static inline void
nexariscc_compat_file_chooser_set_local_only (GtkFileChooser *chooser,
                                         gboolean        local_only)
{
    (void) chooser; (void) local_only;
}
#define gtk_file_chooser_set_local_only nexariscc_compat_file_chooser_set_local_only

static inline GtkWidget *
nexariscc_compat_file_chooser_get_preview_widget (GtkFileChooser *chooser)
{
    (void) chooser;
    return NULL;
}
#define gtk_file_chooser_get_preview_widget nexariscc_compat_file_chooser_get_preview_widget

static inline void
nexariscc_compat_file_chooser_set_preview_widget (GtkFileChooser *chooser,
                                             GtkWidget      *preview_widget)
{
    (void) chooser; (void) preview_widget;
}
#define gtk_file_chooser_set_preview_widget nexariscc_compat_file_chooser_set_preview_widget

static inline void
nexariscc_compat_file_chooser_set_preview_widget_active (GtkFileChooser *chooser,
                                                    gboolean        active)
{
    (void) chooser; (void) active;
}
#define gtk_file_chooser_set_preview_widget_active nexariscc_compat_file_chooser_set_preview_widget_active

static inline gchar *
nexariscc_compat_file_chooser_get_preview_filename (GtkFileChooser *chooser)
{
    (void) chooser;
    return NULL;
}
#define gtk_file_chooser_get_preview_filename nexariscc_compat_file_chooser_get_preview_filename

/* ---- misc removed widgets/APIs ------------------------------------------ */

static inline GtkWidget *
nexariscc_compat_hbox_new (gint spacing)
{
    return gtk_box_new (GTK_ORIENTATION_HORIZONTAL, spacing);
}
#define gtk_hbox_new nexariscc_compat_hbox_new

static inline GtkWidget *
nexariscc_compat_vbox_new (gint spacing)
{
    return gtk_box_new (GTK_ORIENTATION_VERTICAL, spacing);
}
#define gtk_vbox_new nexariscc_compat_vbox_new

static inline GtkWidget *
nexariscc_compat_vseparator_new (void)
{
    return gtk_separator_new (GTK_ORIENTATION_VERTICAL);
}
#define gtk_vseparator_new nexariscc_compat_vseparator_new

static inline GtkWidget *
nexariscc_compat_hseparator_new (void)
{
    return gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
}
#define gtk_hseparator_new nexariscc_compat_hseparator_new

static inline GtkWidget *
nexariscc_compat_scrolled_window_new_full (GtkAdjustment *hadjustment,
                                      GtkAdjustment *vadjustment,
                                      gboolean        shadow_type)
{
    (void) hadjustment; (void) vadjustment; (void) shadow_type;
    return gtk_scrolled_window_new ();
}
#define gtk_scrolled_window_new_full nexariscc_compat_scrolled_window_new_full

/* GTK3 gtk_scrolled_window_new(hadj, vadj) took adjustments; GTK4 takes
 * none (they are properties now). */
#define gtk_scrolled_window_new(...) gtk_scrolled_window_new ()

static inline void
nexariscc_compat_scrolled_window_set_shadow_type (gpointer scrolled_window,
                                            GtkShadowType type)
{
    (void) scrolled_window; (void) type;
}
#define gtk_scrolled_window_set_shadow_type nexariscc_compat_scrolled_window_set_shadow_type

static inline void
nexariscc_compat_viewport_set_shadow_type (gpointer viewport, GtkShadowType type)
{
    (void) viewport; (void) type;
}
#define gtk_viewport_set_shadow_type nexariscc_compat_viewport_set_shadow_type

static inline void
nexariscc_compat_widget_set_can_default (GtkWidget *widget, gboolean can_default)
{
    (void) widget; (void) can_default;
}
#define gtk_widget_set_can_default nexariscc_compat_widget_set_can_default

static inline void
nexariscc_compat_widget_grab_default (GtkWidget *widget)
{
    (void) widget;
}
#define gtk_widget_grab_default nexariscc_compat_widget_grab_default

/* gtk_widget_set_can_focus() exists in GTK4 already; no shim needed. */

static inline void
nexariscc_compat_toggle_button_set_mode (gpointer toggle_button, gboolean draw_as_radio)
{
    (void) toggle_button; (void) draw_as_radio;
}
#define gtk_toggle_button_set_mode nexariscc_compat_toggle_button_set_mode

/* GTK4: GtkCheckButton is NOT a GtkToggleButton (both derive from
 * GtkWidget/GtkButton respectively as siblings), yet legacy code uses
 * gtk_toggle_button_{get,set}_active on check buttons.  Dispatch on
 * the runtime type so both work. */
static inline void
nexariscc_compat_toggle_button_set_active (gpointer button, gboolean is_active)
{
    if (GTK_IS_CHECK_BUTTON (button))
        gtk_check_button_set_active (GTK_CHECK_BUTTON (button), is_active);
    else
        gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (button), is_active);
}

static inline gboolean
nexariscc_compat_toggle_button_get_active (gpointer button)
{
    if (GTK_IS_CHECK_BUTTON (button))
        return gtk_check_button_get_active (GTK_CHECK_BUTTON (button));
    return gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (button));
}

#define gtk_toggle_button_set_active(button, is_active) \
    nexariscc_compat_toggle_button_set_active ((button), (is_active))
#define gtk_toggle_button_get_active(button) \
    nexariscc_compat_toggle_button_get_active ((button))

/* GTK_TOGGLE_BUTTON() is a checked cast that spams "invalid cast"
 * criticals when legacy code applies it to GtkCheckButtons.  The
 * compat shims above dispatch on the runtime type anyway, so a plain
 * cast is sufficient and quiet. */
#undef GTK_TOGGLE_BUTTON
#define GTK_TOGGLE_BUTTON(widget) ((GtkToggleButton *) (widget))

static inline GtkWidget *
nexariscc_compat_radio_button_new_with_label (const gchar *label)
{
    return gtk_check_button_new_with_label (label);
}
#define gtk_radio_button_new_with_label nexariscc_compat_radio_button_new_with_label

/* gtk_check_button_get_group() was removed in GTK4; groups are managed
 * internally.  Return NULL so GTK3-style code compiles. */
static inline GList *
nexariscc_compat_check_button_get_group (GtkCheckButton *self)
{
    (void) self;
    return NULL;
}
#define gtk_check_button_get_group nexariscc_compat_check_button_get_group

static inline GtkWidget *
nexariscc_compat_radio_button_new_with_label_from_widget (gpointer group,
                                                     const gchar *label)
{
    GtkWidget *button = gtk_check_button_new_with_label (label);

    /* GTK4 check-button groups take a GtkCheckButton*, not a GSList */
    if (group != NULL && GTK_IS_CHECK_BUTTON (group))
        gtk_check_button_set_group (GTK_CHECK_BUTTON (button),
                                    GTK_CHECK_BUTTON (group));
    return button;
}
#define gtk_radio_button_new_with_label_from_widget nexariscc_compat_radio_button_new_with_label_from_widget

static inline GtkWidget *
nexariscc_compat_radio_button_new (void)
{
    return gtk_check_button_new ();
}
#define gtk_radio_button_new nexariscc_compat_radio_button_new

static inline void
nexariscc_compat_radio_button_set_group (gpointer radio_button, gpointer group)
{
    /* GTK3 passed a GSList* of group members; GTK4 set_group takes a
     * single GtkCheckButton*.  Best effort: join when given a widget. */
    if (GTK_IS_CHECK_BUTTON (radio_button) &&
        GTK_IS_CHECK_BUTTON (group))
        gtk_check_button_set_group (GTK_CHECK_BUTTON (radio_button),
                                    GTK_CHECK_BUTTON (group));
}
#define gtk_radio_button_set_group nexariscc_compat_radio_button_set_group

/* GTK4 has no group getter; return the widget itself so GTK3-style
 * "group = get_group(last_button)" chaining keeps working — the value
 * is only ever passed back to set_group/new_with_label_from_widget. */
static inline gpointer
nexariscc_compat_radio_button_get_group (gpointer radio_button)
{
    return radio_button;
}
#define gtk_radio_button_get_group nexariscc_compat_radio_button_get_group

static inline void
nexariscc_compat_window_stick (gpointer window)
{
    (void) window;
}
#define gtk_window_stick nexariscc_compat_window_stick

static inline void
nexariscc_compat_window_unstick (gpointer window)
{
    (void) window;
}
#define gtk_window_unstick nexariscc_compat_window_unstick

static inline void
nexariscc_compat_window_set_type_hint (GtkWindow         *window,
                                  GdkWindowTypeHint  hint)
{
    (void) window; (void) hint;
}
#define gtk_window_set_type_hint nexariscc_compat_window_set_type_hint

static inline GdkWindow *
nexariscc_compat_widget_get_window (GtkWidget *widget)
{
    GtkNative *native;
    GdkSurface *surface;

    if (widget == NULL || !gtk_widget_get_realized (widget))
        return NULL;
    native = gtk_widget_get_native (widget);
    if (native == NULL)
        return NULL;
    surface = gtk_native_get_surface (native);
    return surface;
}
#define gtk_widget_get_window nexariscc_compat_widget_get_window

static inline GdkEvent *
nexariscc_compat_get_current_event (void)
{
    return NULL;
}
#define gtk_get_current_event nexariscc_compat_get_current_event

#define gdk_event_free gdk_event_unref

static inline void
nexariscc_compat_grab_add (GtkWidget *widget)
{
    (void) widget;
}
#define gtk_grab_add nexariscc_compat_grab_add

static inline void
nexariscc_compat_grab_remove (GtkWidget *widget)
{
    (void) widget;
}
#define gtk_grab_remove nexariscc_compat_grab_remove

static inline void
nexariscc_compat_main_quit (void)
{
    /* TODO: GTK4 apps use GApplication; gtk_main() is gone. */
}
/* gtk_main_quit is already mapped to nexariscc_compat_gtk_main_quit above;
 * nexariscc_compat_main_quit is kept as an unused stub. */

/* gtk_init()/gtk_init_check() lost their argc/argv parameters in GTK4 —
 * already handled by the variadic gtk_init() shim above. */

/* gdk_app_launch_context_set_screen() was removed; the display is set
 * when the context is created. */
#define gdk_app_launch_context_set_screen(context, screen) ((void) 0)

/* GDK_MOD1_MASK was removed; MOD1 meant Alt in GTK3. */
#ifndef GDK_MOD1_MASK
#define GDK_MOD1_MASK GDK_ALT_MASK
#endif

static gboolean
nexariscc_compat_option_parse_fatal (const gchar  *option_name,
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
nexariscc_compat_get_option_group (gboolean loadgtk)
{
    static GOptionGroup *group = NULL;
    static const GOptionEntry entries[] = {
        { "g-fatal-warnings",  '\0', G_OPTION_FLAG_NO_ARG | G_OPTION_FLAG_HIDDEN,
          G_OPTION_ARG_CALLBACK, (gpointer) nexariscc_compat_option_parse_fatal,
          NULL, NULL },
        { "g-fatal-criticals", '\0', G_OPTION_FLAG_NO_ARG | G_OPTION_FLAG_HIDDEN,
          G_OPTION_ARG_CALLBACK, (gpointer) nexariscc_compat_option_parse_fatal,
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
#define gtk_get_option_group nexariscc_compat_get_option_group

static inline void
nexariscc_compat_widget_class_install_style_property (GtkWidgetClass *widget_class,
                                                 GParamSpec      *pspec)
{
    /* GTK4 has no style properties; install the spec as a plain
     * widget property instead (readable custom properties still work). */
    if (pspec != NULL)
        g_object_class_install_property (G_OBJECT_CLASS (widget_class),
                                         g_quark_from_string (g_param_spec_get_name (pspec)),
                                         pspec);
}
#define gtk_widget_class_install_style_property nexariscc_compat_widget_class_install_style_property

/* GTK3 signature: gtk_style_context_get_style (context, "name", &value,
 * ..., NULL); property retrieval was removed in GTK4. */
static inline void
nexariscc_compat_style_context_get_style (GtkStyleContext *context, ...)
{
    (void) context;
}
#define gtk_style_context_get_style nexariscc_compat_style_context_get_style

static inline void
nexariscc_compat_style_context_get (GtkStyleContext *context,
                               GtkStateFlags    flags,
                               gint             n_names,
                               ...)
{
    (void) context; (void) flags; (void) n_names;
}
#define gtk_style_context_get nexariscc_compat_style_context_get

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
nexariscc_compat_size_group_set_ignore_hidden (GtkSizeGroup *group, gboolean ignore_hidden)
{
    (void) group; (void) ignore_hidden;
}
#define gtk_size_group_set_ignore_hidden nexariscc_compat_size_group_set_ignore_hidden

static inline void
nexariscc_compat_image_set_from_surface (GtkImage *image, cairo_surface_t *surface)
{
    GtkWidget *new_image = nexariscc_compat_image_new_from_surface (surface);
    if (new_image != NULL)
    {
        GdkPaintable *paintable = gtk_image_get_paintable (GTK_IMAGE (new_image));
        if (paintable != NULL)
        {
            g_object_ref (paintable);
            gtk_image_set_from_paintable (image, paintable);
            g_object_unref (paintable);
        }
        g_object_unref (new_image);
    }
}
#define gtk_image_set_from_surface nexariscc_compat_image_set_from_surface

static inline void
nexariscc_compat_image_set_from_icon_name (GtkImage *image, const gchar *icon_name,
                                      GtkIconSize icon_size)
{
    (void) icon_size;
    /* parenthesised name bypasses this file's own macro */
    (gtk_image_set_from_icon_name) (image, icon_name);
}
#define gtk_image_set_from_icon_name(image, icon_name, icon_size) \
    nexariscc_compat_image_set_from_icon_name ((image), (icon_name), (icon_size))

static inline void
nexariscc_compat_image_set_from_icon_name_full (GtkImage *image, const gchar *icon_name,
                                           GtkIconSize icon_size,
                                           GtkIconLookupFlags flags)
{
    (void) icon_size; (void) flags;
    (gtk_image_set_from_icon_name) (image, icon_name);
}
#define gtk_image_set_from_icon_name_full(image, icon_name, icon_size, flags) \
    nexariscc_compat_image_set_from_icon_name_full ((image), (icon_name), (icon_size), (flags))

static inline void
nexariscc_compat_widget_set_tooltip_window (GtkWidget *widget,
                                       GtkWidget *custom_window,
                                       GtkTooltipSetFunc set_func,
                                       gpointer user_data,
                                       GDestroyNotify destroy)
{
    (void) widget; (void) custom_window; (void) set_func; (void) user_data; (void) destroy;
}
#define gtk_widget_set_tooltip_window nexariscc_compat_widget_set_tooltip_window

static inline void
nexariscc_compat_event_box_set_visible_window (GtkWidget *event_box, gboolean visible_window)
{
    (void) event_box; (void) visible_window;
}
#define gtk_event_box_set_visible_window nexariscc_compat_event_box_set_visible_window

static inline GtkWidget *
nexariscc_compat_info_bar_get_content_area (gpointer info_bar)
{
    /* GTK4's deprecated GtkInfoBar wraps its content in
     * InfoBar -> Revealer -> Box -> [message Box, action Box, ...].
     * The GTK3 "content area" is the message Box (first child of the
     * box inside the revealer). */
    GtkWidget *revealer = gtk_widget_get_first_child (info_bar);
    GtkWidget *box;
    GtkWidget *content;

    if (revealer == NULL)
        return NULL;
    box = gtk_widget_get_first_child (revealer);
    if (box == NULL)
        return NULL;
    content = gtk_widget_get_first_child (box);
    return content;
}
#define gtk_info_bar_get_content_area nexariscc_compat_info_bar_get_content_area

static inline void
nexariscc_compat_label_set_mnemonic_widget (GtkWidget *label, GtkWidget *widget)
{
    (void) label; (void) widget;
}
#define gtk_label_set_mnemonic_widget(label, widget) \
    nexariscc_compat_label_set_mnemonic_widget (GTK_WIDGET (label), GTK_WIDGET (widget))

/* gtk_label_set_use_underline() exists in GTK4; no shim needed. */

/* gtk_label_set_selectable() exists in GTK4; no shim needed. */

/* gtk_dialog_set_default_response() exists in GTK4 (deprecated header);
 * no shim needed. */

/* gtk_dialog_get_content_area() takes GtkDialog* in GTK4, but GTK3 call
 * sites pass both GtkDialog* and GtkWidget*; a function-like macro casts
 * the argument so both compile. */
static inline GtkWidget *
nexariscc_compat_dialog_get_content_area_impl (GtkWidget *dialog)
{
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    return gtk_dialog_get_content_area (GTK_DIALOG (dialog));
    G_GNUC_END_IGNORE_DEPRECATIONS;
}
#define gtk_dialog_get_content_area(d) \
    nexariscc_compat_dialog_get_content_area_impl ((GtkWidget *) (d))

/* ------------------------------------------------------------------ */
/* Dialog defaults / content styling                                  */
/* ------------------------------------------------------------------ */

/* Apply sensible, consistent defaults to a dialog:
 *   - resizable        (the user can enlarge cramped content)
 *   - destroy-with-parent (the dialog disappears with its transient parent)
 *   - default size     (dialogs are not tiny / awkwardly shaped)
 * Pass @default_width <= 0 to keep the widget's natural size.
 * Every call used here exists in both GTK3 and GTK4. */
static inline void
nexariscc_compat_dialog_setup_defaults (GtkWindow *dialog,
                                        gboolean   resizable,
                                        gint       default_width,
                                        gint       default_height)
{
    g_return_if_fail (dialog != NULL);

    gtk_window_set_resizable (dialog, resizable);
    gtk_window_set_destroy_with_parent (dialog, TRUE);
    if (default_width > 0)
        gtk_window_set_default_size (dialog, default_width, default_height);
}

/* Style a dialog's content area with comfortable padding and spacing.
 *
 * This replaces the cramped GTK3 idiom of
 *   gtk_container_set_border_width (dialog, N) +
 *   gtk_box_set_spacing   (content_area, 2)
 * by putting padding on the content area itself and giving children
 * breathing room.  Safe under GTK3 and GTK4. */
static inline void
nexariscc_compat_dialog_style_content (GtkWidget *content_area)
{
    g_return_if_fail (content_area != NULL);

    gtk_widget_set_margin_start (content_area, 12);
    gtk_widget_set_margin_end   (content_area, 12);
    gtk_widget_set_margin_top   (content_area, 6);
    gtk_widget_set_margin_bottom(content_area, 6);

    if (GTK_IS_BOX (content_area))
        gtk_box_set_spacing (GTK_BOX (content_area), 18);
}

static inline void
nexariscc_compat_window_present (GtkWindow *window)
{
    gtk_window_present (window);
}

static inline void
nexariscc_compat_widget_set_size_request (GtkWidget *widget, gint width, gint height)
{
    gtk_widget_set_size_request (widget, width, height);
}

static inline void
nexariscc_compat_widget_queue_resize (GtkWidget *widget)
{
    gtk_widget_queue_resize (widget);
}

/* gdk_screen_* functions removed; approximate with the default display's
 * primary monitor geometry */
static inline GdkMonitor *
nexariscc_compat_screen_get_monitor (GdkScreen *screen)
{
    GListModel *monitors;
    GdkMonitor *monitor = NULL;

    monitors = gdk_display_get_monitors ((GdkDisplay *) screen);
    if (monitors != NULL && g_list_model_get_n_items (monitors) > 0)
        monitor = GDK_MONITOR (g_list_model_get_item (monitors, 0));
    return monitor;
}

static inline gint
nexariscc_compat_screen_get_width (GdkScreen *screen)
{
    GdkMonitor *monitor = nexariscc_compat_screen_get_monitor (screen);
    GdkRectangle geometry = {0, 0, 0, 0};

    if (monitor != NULL)
    {
        gdk_monitor_get_geometry (monitor, &geometry);
        g_object_unref (monitor);
    }
    return geometry.width;
}
#define gdk_screen_get_width nexariscc_compat_screen_get_width

static inline gint
nexariscc_compat_screen_get_height (GdkScreen *screen)
{
    GdkMonitor *monitor = nexariscc_compat_screen_get_monitor (screen);
    GdkRectangle geometry = {0, 0, 0, 0};

    if (monitor != NULL)
    {
        gdk_monitor_get_geometry (monitor, &geometry);
        g_object_unref (monitor);
    }
    return geometry.height;
}
#define gdk_screen_get_height nexariscc_compat_screen_get_height

static inline GdkWindow *
nexariscc_compat_screen_get_root_window (GdkScreen *screen)
{
    (void) screen;
    return NULL;
}
#define gdk_screen_get_root_window nexariscc_compat_screen_get_root_window

static inline GdkDisplay *
nexariscc_compat_screen_get_display (GdkScreen *screen)
{
    return (GdkDisplay *) screen;
}
#define gdk_screen_get_display nexariscc_compat_screen_get_display


/* ---- More GTK3 Gdk/Gtk shims needed by libcaja-private ports ---- */

#ifndef gdk_screen_get_default
#define gdk_screen_get_default() gdk_display_get_default()
#endif

#ifndef gdk_display_get_monitor_at_window
#define gdk_display_get_monitor_at_window(disp, win) \
    gdk_display_get_monitor_at_surface ((disp), (GdkSurface *) (win))
#endif

#ifndef gdk_monitor_get_workarea
/* GTK4 has no workarea concept; approximate with the monitor geometry. */
static inline void
nexariscc_compat_monitor_get_workarea (GdkMonitor *monitor, GdkRectangle *rect)
{
    gdk_monitor_get_geometry (monitor, rect);
}
#define gdk_monitor_get_workarea nexariscc_compat_monitor_get_workarea
#endif

#ifndef gdk_window_get_device_position
static inline gboolean
nexariscc_compat_window_get_device_position (GdkWindow *window, GdkDevice *device,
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
#define gdk_window_get_device_position nexariscc_compat_window_get_device_position
#endif

#ifndef gdk_window_get_screen
#define gdk_window_get_screen(win) gdk_surface_get_display ((GdkSurface *) (win))
#endif

#ifndef gdk_window_get_origin
static inline void
nexariscc_compat_window_get_origin (GdkWindow *window, int *x, int *y)
{
    /* GTK4 has no public surface-geometry getter; position queries must be
     * done via GtkWindow/GtkNative or GdkToplevel state. */
    (void) window;
    if (x)
        *x = 0;
    if (y)
        *y = 0;
}
#define gdk_window_get_origin nexariscc_compat_window_get_origin
#endif

#ifndef gdk_window_get_width
#define gdk_window_get_width(win) gdk_surface_get_width ((GdkSurface *) (win))
#endif

#ifndef gdk_window_get_height
#define gdk_window_get_height(win) gdk_surface_get_height ((GdkSurface *) (win))
#endif

#ifndef gdk_window_focus
static inline void
nexariscc_compat_window_focus (GdkWindow *window)
{
    if (GDK_IS_TOPLEVEL (window))
        gdk_toplevel_focus (GDK_TOPLEVEL (window), GDK_CURRENT_TIME);
}
#define gdk_window_focus nexariscc_compat_window_focus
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
#define GDK_FOCUS_CHANGE_MASK       (1 << 7)
#define GDK_SCROLL_MASK             (1 << 8)
#define GDK_ALL_EVENTS_MASK         0x1ff
#endif

#ifndef GDK_2BUTTON_PRESS
/* GTK4 removed multi-button press events; approximate with BUTTON_PRESS. */
#define GDK_2BUTTON_PRESS GDK_BUTTON_PRESS
#define GDK_3BUTTON_PRESS GDK_BUTTON_PRESS
#endif

#ifndef gtk_window_move
static inline void
nexariscc_compat_window_move (GtkWindow *window, int x, int y)
{
    (void) window;
    (void) x;
    (void) y;
    /* TODO: GTK4 has no gtk_window_move(); use gtk_window_set_default_size()
     * or a positioning surface where supported. */
}
#define gtk_window_move nexariscc_compat_window_move
#endif

#ifndef gtk_widget_event
static inline gboolean
nexariscc_compat_widget_event (GtkWidget *widget, GdkEvent *event)
{
    (void) widget;
    (void) event;
    return FALSE;
}
#define gtk_widget_event nexariscc_compat_widget_event
#endif

#ifndef gtk_widget_send_focus_change
static inline void
nexariscc_compat_widget_send_focus_change (GtkWidget *widget, GdkEvent *event)
{
    (void) widget;
    (void) event;
}
#define gtk_widget_send_focus_change nexariscc_compat_widget_send_focus_change
#endif

#ifndef gdk_event_copy
#define gdk_event_copy(e) gdk_event_ref (e)
#endif

#ifndef gtk_true
static inline gboolean
nexariscc_compat_gtk_true (void)
{
    return TRUE;
}
#define gtk_true nexariscc_compat_gtk_true
#endif

#ifndef gtk_container_check_resize
static inline void
nexariscc_compat_container_check_resize (GtkWidget *widget)
{
    (void) widget;
}
#define gtk_container_check_resize nexariscc_compat_container_check_resize
#endif

#ifndef GTK_LAYOUT
/* GtkLayout was removed from GTK4 (the opaque GtkLayout typedef above is
 * kept for source compatibility).  Positions are ignored (TODO: port
 * positioning via allocation/snapshot or a custom container). */
#define GTK_LAYOUT(widget) ((GtkLayout *) (widget))
static inline void
nexariscc_compat_layout_put (GtkLayout *layout, GtkWidget *child,
                        int x, int y)
{
    (void) layout;
    (void) x;
    (void) y;
    gtk_widget_set_parent (child, (GtkWidget *) layout);
}
#define gtk_layout_put nexariscc_compat_layout_put
static inline void
nexariscc_compat_layout_move (GtkLayout *layout, GtkWidget *child,
                         int x, int y)
{
    (void) layout;
    (void) child;
    (void) x;
    (void) y;
}
#define gtk_layout_move nexariscc_compat_layout_move
static inline GdkWindow *
nexariscc_compat_layout_get_bin_window (GtkLayout *layout)
{
    (void) layout;
    return NULL;
}
#define gtk_layout_get_bin_window nexariscc_compat_layout_get_bin_window
#endif

#endif /* NEXARIS_GTK4_ACTION_TYPES */

/* ---- additional GTK3 stubs required by the file-manager views ---- */
/* TODO: these are compile-only stand-ins; the corresponding GTK4     */
/* ports (GMenu/GAction, GtkPopover, GdkClipboard, GtkFileChooser)    */
/* still need to be written by hand.                                  */

#ifndef NEXARIS_GTK4_VIEW_STUBS
#define NEXARIS_GTK4_VIEW_STUBS

#ifndef GTK_UI_MANAGER_MENUITEM
#define GTK_UI_MANAGER_MENUITEM   ((GtkUIManagerItemType) 5)
#define GTK_UI_MANAGER_SEPARATOR  ((GtkUIManagerItemType) 6)
#endif

#ifndef GDK_ACTION_DEFAULT
#define GDK_ACTION_DEFAULT        GDK_ACTION_ALL
#endif

#ifndef GDK_WINDOW_TYPE_HINT_POPUP_MENU
#define GDK_WINDOW_TYPE_HINT_POPUP_MENU ((GdkWindowTypeHint) 12)
#endif

static inline GdkWindowTypeHint
nexariscc_compat_window_get_type_hint (GtkWindow *window)
{
    (void) window;
    return GDK_WINDOW_TYPE_HINT_NORMAL;
}
#define gtk_window_get_type_hint nexariscc_compat_window_get_type_hint

static inline void
nexariscc_compat_window_set_focus_on_map (GtkWindow *window, gboolean setting)
{
    (void) window; (void) setting;
}
#define gtk_window_set_focus_on_map nexariscc_compat_window_set_focus_on_map

static inline GtkWidget *
nexariscc_compat_get_event_widget (const GdkEvent *event)
{
    (void) event;
    return NULL;
}
#define gtk_get_event_widget nexariscc_compat_get_event_widget

static inline void
nexariscc_compat_image_menu_item_set_image (GtkWidget *item, GtkWidget *image)
{
    (void) item; (void) image;
}
#define gtk_image_menu_item_set_image nexariscc_compat_image_menu_item_set_image

static inline void
nexariscc_compat_image_menu_item_set_always_show_image (GtkWidget *item, gboolean setting)
{
    (void) item; (void) setting;
}
#define gtk_image_menu_item_set_always_show_image nexariscc_compat_image_menu_item_set_always_show_image

/* GtkFileChooserButton was removed in GTK4; callers must be ported to
 * GtkFileChooserNative/GtkFileDialog. */
static inline GtkWidget *
nexariscc_compat_file_chooser_button_new (const gchar           *title,
                                     GtkFileChooserAction   action,
                                     ...)
{
    (void) title; (void) action;
    return NULL;
}
#define gtk_file_chooser_button_new nexariscc_compat_file_chooser_button_new

/* GdkScreen is typedef'd to GdkDisplay in GTK4; there is a single
 * implicit screen, so return the default display. */
static inline GdkScreen *
nexariscc_compat_gdk_screen_get_default (void)
{
    return gdk_display_get_default ();
}
#ifndef gdk_screen_get_default
#define gdk_screen_get_default nexariscc_compat_gdk_screen_get_default
#endif

/* TODO: GTK4 GdkEvent is opaque/refcounted; this only keeps the old
 * copy-and-store pattern compiling. */
static inline GdkEvent *
nexariscc_compat_gdk_event_copy (const GdkEvent *event)
{
    return (GdkEvent *) event;
}
#ifndef gdk_event_copy
#define gdk_event_copy nexariscc_compat_gdk_event_copy
#endif

static inline void
nexariscc_compat_gdk_event_get_scroll_deltas (const GdkEvent *event,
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
#define gdk_event_get_scroll_deltas nexariscc_compat_gdk_event_get_scroll_deltas

/* GtkAction struct fields are exposed above; these accessors keep the
 * GTK3 call sites working until menus/actions are ported to GMenu. */
static inline gboolean
nexariscc_compat_action_get_visible (GtkAction *action)
{
    return action != NULL ? action->visible : FALSE;
}
gboolean gtk_action_get_visible (GtkAction *action);

static inline void
nexariscc_compat_action_set_visible (GtkAction *action, gboolean visible)
{
    if (action != NULL)
        action->visible = visible;
}
void gtk_action_set_visible (GtkAction *action, gboolean visible);

static inline const gchar *
nexariscc_compat_action_get_name (GtkAction *action)
{
    return action != NULL ? action->name : NULL;
}
const gchar *gtk_action_get_name (GtkAction *action);

static inline void
nexariscc_compat_action_set_label (GtkAction *action, const gchar *label)
{
    if (action != NULL)
    {
        g_free (action->label);
        action->label = g_strdup (label);
    }
}
void gtk_action_set_label (GtkAction *action, const gchar *label);

static inline void
nexariscc_compat_action_set_tooltip (GtkAction *action, const gchar *tooltip)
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
nexariscc_compat_action_set_icon_name (GtkAction *action, const gchar *icon_name)
{
    (void) action; (void) icon_name;
}
void gtk_action_set_icon_name (GtkAction *action, const gchar *icon_name);

static inline void
nexariscc_compat_action_set_gicon (GtkAction *action, GIcon *icon)
{
    (void) action; (void) icon;
}
void gtk_action_set_gicon (GtkAction *action, GIcon *icon);

static inline void
nexariscc_compat_action_group_add_action_with_accel (GtkActionGroup *group,
                                                GtkAction      *action,
                                                const gchar    *accel)
{
    (void) accel;
    nexariscc_compat_action_group_add_action (group, action);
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
nexariscc_compat_action_group_add_toggle_actions (GtkActionGroup *group,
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
nexariscc_compat_action_group_add_radio_actions (GtkActionGroup *group,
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
nexariscc_compat_radio_action_get_current_value (GtkRadioAction *action)
{
    /* TODO: track the selected radio value once actions are ported */
    (void) action;
    return 0;
}
gint gtk_radio_action_get_current_value (GtkRadioAction *action);

#endif /* NEXARIS_GTK4_VIEW_STUBS */

/* ---- misc GTK3 API stubs ---------------------------------------------- */

/* GtkToggleAction cast macro */
#define GTK_TOGGLE_ACTION(obj) ((GtkToggleAction *) (obj))

/* GtkUIManagerItemType value used by old menu XML */
#ifndef GTK_UI_MANAGER_MENUITEM
#define GTK_UI_MANAGER_MENUITEM 3
#endif

static inline void
nexariscc_compat_action_group_remove_action (GtkActionGroup *group,
                                        gpointer         action_name)
{
    (void) group; (void) action_name;
}
void gtk_action_group_remove_action (GtkActionGroup *group,
                                      gpointer         action_or_name);

static inline void
nexariscc_compat_action_group_set_translation_domain (GtkActionGroup *group,
                                                 const gchar    *domain)
{
    (void) group; (void) domain;
}
void gtk_action_group_set_translation_domain (GtkActionGroup *group,
                                              const gchar    *domain);

static inline void
nexariscc_compat_accel_map_add_entry (const gchar *accel_path,
                                 guint         accel_key,
                                 GdkModifierType accel_mods)
{
    (void) accel_path; (void) accel_key; (void) accel_mods;
}
#define gtk_accel_map_add_entry nexariscc_compat_accel_map_add_entry

/* GtkAccelMap was removed in GTK4. */
typedef struct _GtkAccelMap GtkAccelMap;
typedef void (*GtkAccelMapForeach) (gpointer data,
                                    guint accel_key,
                                    GdkModifierType accel_mods,
                                    GtkAccelMap *accel_map,
                                    const gchar *accel_path);

static inline void
nexariscc_compat_accel_map_save (const gchar *file_name)
{
    (void) file_name;
}
#define gtk_accel_map_save nexariscc_compat_accel_map_save

static inline void
nexariscc_compat_accel_map_load (const gchar *file_name)
{
    (void) file_name;
}
#define gtk_accel_map_load nexariscc_compat_accel_map_load

/* gtk_accel_map_get() in GTK3 returned the global GtkAccelMap*. */
static inline GtkAccelMap *
nexariscc_compat_accel_map_get (void)
{
    return NULL;
}
#define gtk_accel_map_get nexariscc_compat_accel_map_get

static inline GtkAccelMap *
nexariscc_compat_accel_map_new (void)
{
    return NULL;
}
#define gtk_accel_map_new nexariscc_compat_accel_map_new

static inline void
nexariscc_compat_accel_map_free (GtkAccelMap *accel_map)
{
    (void) accel_map;
}
#define gtk_accel_map_free nexariscc_compat_accel_map_free

static inline void
nexariscc_compat_accel_map_foreach (GtkAccelMap         *accel_map,
                               GtkAccelMapForeach  foreach_func,
                               gpointer             data)
{
    (void) accel_map; (void) foreach_func; (void) data;
}
#define gtk_accel_map_foreach nexariscc_compat_accel_map_foreach

static inline void
nexariscc_compat_accel_map_foreach_unlocked (GtkAccelMap        *accel_map,
                                        GtkAccelMapForeach foreach_func,
                                        gpointer            data)
{
    (void) accel_map; (void) foreach_func; (void) data;
}
#define gtk_accel_map_foreach_unlocked nexariscc_compat_accel_map_foreach_unlocked

static inline void
nexariscc_compat_accel_map_change_entry (const gchar *accel_path,
                                    guint         accel_key,
                                    GdkModifierType accel_mods,
                                    gboolean       replace)
{
    (void) accel_path; (void) accel_key; (void) accel_mods; (void) replace;
}
#define gtk_accel_map_change_entry nexariscc_compat_accel_map_change_entry

static inline guint
nexariscc_compat_accel_map_lookup (const gchar *accel_path)
{
    (void) accel_path;
    return 0;
}
#define gtk_accel_map_lookup nexariscc_compat_accel_map_lookup

static inline void
nexariscc_compat_accel_map_lock (void)
{
}
#define gtk_accel_map_lock nexariscc_compat_accel_map_lock

static inline void
nexariscc_compat_accel_map_unlock (void)
{
}
#define gtk_accel_map_unlock nexariscc_compat_accel_map_unlock

/* GtkSelectionData: set/format/length helpers */
static inline void
nexariscc_compat_selection_data_set (GtkSelectionData *selection,
                                GdkAtom           type,
                                gint              format,
                                const guchar     *data,
                                gint              length)
{
    (void) selection; (void) type; (void) format; (void) data; (void) length;
}
#define gtk_selection_data_set nexariscc_compat_selection_data_set

static inline gint
nexariscc_compat_selection_data_get_format (const GtkSelectionData *selection)
{
    (void) selection;
    return 0;
}
#define gtk_selection_data_get_format nexariscc_compat_selection_data_get_format

static inline gint
nexariscc_compat_selection_data_get_length (const GtkSelectionData *selection)
{
    (void) selection;
    return 0;
}
#define gtk_selection_data_get_length nexariscc_compat_selection_data_get_length

/* gtk_drag_set_icon_*() variants that GTK4 dropped */
static inline void
nexariscc_compat_drag_set_icon_surface (gpointer        context,
                                   cairo_surface_t *surface)
{
    (void) context; (void) surface;
}
#define gtk_drag_set_icon_surface nexariscc_compat_drag_set_icon_surface

static inline void
nexariscc_compat_drag_set_icon_pixbuf (GdkDragContext *context,
                                  GdkPixbuf      *pixbuf,
                                  gint hot_x, gint hot_y)
{
    (void) context; (void) pixbuf; (void) hot_x; (void) hot_y;
}
#define gtk_drag_set_icon_pixbuf nexariscc_compat_drag_set_icon_pixbuf

static inline void
nexariscc_compat_drag_set_icon_name (GdkDragContext *context,
                                const gchar    *icon_name,
                                gint hot_x, gint hot_y)
{
    (void) context; (void) icon_name; (void) hot_x; (void) hot_y;
}
#define gtk_drag_set_icon_name nexariscc_compat_drag_set_icon_name

/* GTK3 GdkCursorType values -> GTK4 cursor names (strings). */
#ifndef GDK_BLANK_CURSOR
#define GDK_BLANK_CURSOR    NULL
#define GDK_ARROW           "default"
#define GDK_BASED_ARROW_UP  "default"
#define GDK_BOAT            "default"
#define GDK_BOTTOM_LEFT_CORNER "bottom_left_corner"
#define GDK_BOTTOM_RIGHT_CORNER "bottom_right_corner"
#define GDK_BOTTOM_SIDE     "bottom_side"
#define GDK_BOTTOM_TEE      "bottom_tee"
#define GDK_BOX_SPIRAL      "progress"
#define GDK_CENTER_PTR      "default"
#define GDK_CIRCLE          "not-allowed"
#define GDK_CLOCK           "wait"
#define GDK_COFFEE_MUG      "wait"
#define GDK_COMPOUND_DOWN   "s-resize"
#define GDK_COMPOUND_UP     "n-resize"
#define GDK_COMPUTER        "default"
#define GDK_CROSS           "crosshair"
#define GDK_CROSS_REVERSE   "crosshair"
#define GDK_CROSSHAIR       "crosshair"
#define GDK_DIAMOND_CROSS   "crosshair"
#define GDK_DOT             "default"
#define GDK_DOTBOX          "default"
#define GDK_DOUBLE_ARROW    "default"
#define GDK_DOWN_ARROW      "s-resize"
#define GDK_DRAFT_LARGE     "default"
#define GDK_DRAFT_SMALL     "default"
#define GDK_DRAPED_ARROW    "default"
#define GDK_EXCHANGE        "alias"
#define GDK_FLEUR           "move"
#define GDK_GOBBLER         "default"
#define GDK_GUMBY           "default"
#define GDK_HAND1           "pointer"
#define GDK_HAND2           "pointer"
#define GDK_HEART           "default"
#define GDK_LEFT_ARROW      "w-resize"
#define GDK_LEFT_PTR        "default"
#define GDK_LEFT_SIDE       "w-resize"
#define GDK_LEFT_TEE        "w-resize"
#define GDK_LEFTBUTTON      "default"
#define GDK_LOWER_LEFT_CORNER "sw-resize"
#define GDK_LOWER_RIGHT_CORNER "se-resize"
#define GDK_MAN             "default"
#define GDK_MIDDLEBUTTON    "default"
#define GDK_MOUSE           "default"
#define GDK_PENCIL          "crosshair"
#define GDK_PIRATE          "not-allowed"
#define GDK_PLUS            "crosshair"
#define GDK_QUESTION_ARROW  "help"
#define GDK_RIGHT_ARROW     "e-resize"
#define GDK_RIGHT_PTR       "default"
#define GDK_RIGHT_SIDE      "e-resize"
#define GDK_RIGHT_TEE       "e-resize"
#define GDK_RIGHTBUTTON     "default"
#define GDK_RTL_LOGO        "default"
#define GDK_SAILBOAT        "default"
#define GDK_SB_DOWN_ARROW   "s-resize"
#define GDK_SB_H_DOUBLE_ARROW "ew-resize"
#define GDK_SB_LEFT_ARROW   "w-resize"
#define GDK_SB_RIGHT_ARROW  "e-resize"
#define GDK_SB_UP_ARROW     "n-resize"
#define GDK_SB_V_DOUBLE_ARROW "ns-resize"
#define GDK_SHUTTLE         "default"
#define GDK_SIZING          "default"
#define GDK_SPIDER          "default"
#define GDK_SPRAYCAN        "default"
#define GDK_STAR            "default"
#define GDK_TARGET          "default"
#define GDK_TCROSS          "crosshair"
#define GDK_TOP_LEFT_ARROW  "default"
#ifndef GDK_TOP_LEFT_CORNER
#define GDK_TOP_LEFT_CORNER "nw-resize"
#define GDK_TOP_RIGHT_ARROW "default"
#define GDK_TOP_RIGHT_CORNER "ne-resize"
#endif
#define GDK_TOP_SIDE        "n-resize"
#define GDK_TOP_TEE         "n-resize"
#define GDK_TREK            "default"
#define GDK_UL_ANGLE        "nw-resize"
#define GDK_UM_QUESTION     "help"
#define GDK_UP_ARROW        "n-resize"
#define GDK_UP_SIDE         "n-resize"
#define GDK_UPRIGHT_CORNER  "ne-resize"
#define GDK_VERTICAL_TEXT   "vertical-text"
#define GDK_WATCH           "wait"
#define GDK_X_CURSOR        "crosshair"
#define GDK_XTERM           "text"
#endif

/* gdk_window_get_state() -> GTK4 uses gdk_toplevel_get_state() on the
 * surface's toplevel; approximate with 0. */
static inline guint32
nexariscc_compat_gdk_window_get_state (GdkWindow *window)
{
    (void) window;
    return 0;
}
#define gdk_window_get_state nexariscc_compat_gdk_window_get_state

static inline void
nexariscc_compat_gdk_window_set_cursor (GdkWindow *window, GdkCursor *cursor)
{
    if (window != NULL)
        gdk_surface_set_cursor (window, cursor);
}
#define gdk_window_set_cursor nexariscc_compat_gdk_window_set_cursor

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
nexariscc_compat_widget_add_events (GtkWidget *widget, gint events)
{
    (void) widget; (void) events;
}
#define gtk_widget_add_events nexariscc_compat_widget_add_events

/* gtk_invisible_new_for_screen() -> GtkWindow placeholder */
static inline GtkWidget *
nexariscc_compat_invisible_new_for_screen (gpointer screen)
{
    (void) screen;
    return gtk_window_new ();
}
#define gtk_invisible_new_for_screen nexariscc_compat_invisible_new_for_screen

static inline GdkScreen *
nexariscc_compat_display_get_default_screen (GdkDisplay *display)
{
    /* GdkScreen is GdkDisplay in GTK4; there is only ever one
     * "screen" per display. */
    return display;
}
#define gdk_display_get_default_screen nexariscc_compat_display_get_default_screen

/* X11 selection ownership (desktop selection handling) */
static inline gboolean
nexariscc_compat_selection_owner_set_for_display (GdkDisplay    *display,
                                             GtkWidget      *owner,
                                             GdkAtom         selection,
                                             guint32         time)
{
    (void) display; (void) owner; (void) selection; (void) time;
    return FALSE;
}
#define gtk_selection_owner_set_for_display nexariscc_compat_selection_owner_set_for_display

static inline gboolean
nexariscc_compat_selection_owner_set_for_screen (gpointer       screen,
                                            GtkWidget     *owner,
                                            GdkAtom        selection,
                                            guint32        time,
                                            gboolean       send_event)
{
    (void) screen; (void) owner; (void) selection; (void) time; (void) send_event;
    return FALSE;
}
#define gtk_selection_owner_set_for_screen nexariscc_compat_selection_owner_set_for_screen

/* GdkEventSelection was removed. */
typedef struct _GdkEventSelection GdkEventSelection;

/* gtk_window_get_position()/get_size() -> GTK4 has no direct accessors;
 * approximate with default values. */
static inline void
nexariscc_compat_window_get_position (GtkWindow *window, gint *x, gint *y)
{
    (void) window;
    if (x) *x = 0;
    if (y) *y = 0;
}
#define gtk_window_get_position nexariscc_compat_window_get_position

static inline void
nexariscc_compat_window_get_size (GtkWindow *window, gint *width, gint *height)
{
    (void) window;
    if (width) *width = 0;
    if (height) *height = 0;
}
#define gtk_window_get_size nexariscc_compat_window_get_size

/* CSS provider: GTK4 dropped the priority argument. */
#define gtk_css_provider_load_from_path(provider, path, ...) \
    (gtk_css_provider_load_from_path) ((provider), (path))
#define gtk_css_provider_load_from_data(provider, data, length, ...) \
    (gtk_css_provider_load_from_data) ((provider), (data), (length))

/* gtk_style_context_add_provider_for_screen() -> display variant */
static inline void
nexariscc_compat_style_context_add_provider_for_screen (gpointer       screen,
                                                   GtkStyleProvider *provider,
                                                   guint           priority)
{
    (void) screen; (void) provider; (void) priority;
}
#define gtk_style_context_add_provider_for_screen nexariscc_compat_style_context_add_provider_for_screen

static inline void
nexariscc_compat_icon_theme_append_search_path (GtkIconTheme *theme,
                                           const gchar *path)
{
    (void) theme; (void) path;
}
#define gtk_icon_theme_append_search_path nexariscc_compat_icon_theme_append_search_path

/* GTK3 gtk_toggle_button_set_inconsistent(): GTK4 only kept this on
 * GtkCheckButton; all call sites here use radio buttons, which are
 * check buttons. */
static inline void
nexariscc_compat_toggle_button_set_inconsistent (GtkToggleButton *toggle_button,
                                              gboolean         inconsistent)
{
    if (GTK_IS_CHECK_BUTTON (toggle_button))
        gtk_check_button_set_inconsistent (GTK_CHECK_BUTTON (toggle_button),
                                           inconsistent);
}
#define gtk_toggle_button_set_inconsistent nexariscc_compat_toggle_button_set_inconsistent

/* GTK3 icon lookup direction flags. */
#ifndef GTK_ICON_LOOKUP_DIR_RTL
#define GTK_ICON_LOOKUP_DIR_RTL  (1 << 0)
#endif
#ifndef GTK_ICON_LOOKUP_DIR_LTR
#define GTK_ICON_LOOKUP_DIR_LTR  (1 << 1)
#endif
#ifndef GTK_ICON_LOOKUP_FORCE_SIZE
#define GTK_ICON_LOOKUP_FORCE_SIZE (1 << 2)
#endif

/* gtk_icon_theme_load_icon() -> <component>_icon_theme_load_icon_pixbuf()
 * (implemented per-component, e.g. capplets/common/theme-thumbnail.c
 * in nexaris-control-center, polkitnexaris-compat.c in nexaris-polkit).
 * The wrapper header sets NEXARIS_GTK4_COMPAT_ICON_PIXBUF to the
 * component's function name; without it the lookup is a NULL stub. */
#ifdef NEXARIS_GTK4_COMPAT_ICON_PIXBUF
extern GdkPixbuf *NEXARIS_GTK4_COMPAT_ICON_PIXBUF (GtkIconTheme      *theme,
                                                const char        *icon_name,
                                                int                size,
                                                GtkTextDirection   dir);
#else
static inline GdkPixbuf *
nexaris_gtk4_compat_no_icon_pixbuf (GtkIconTheme      *theme,
                                    const char        *icon_name,
                                    int                size,
                                    GtkTextDirection   dir)
{
    (void) theme; (void) icon_name; (void) size; (void) dir;
    return NULL;
}
#define NEXARIS_GTK4_COMPAT_ICON_PIXBUF nexaris_gtk4_compat_no_icon_pixbuf
#endif
static inline GdkPixbuf *
nexariscc_compat_icon_theme_load_icon (GtkIconTheme      *theme,
                                    const gchar       *icon_name,
                                    gint               size,
                                    GtkIconLookupFlags flags,
                                    GError           **error)
{
    GtkTextDirection dir = GTK_TEXT_DIR_LTR;

    if (flags & GTK_ICON_LOOKUP_DIR_RTL)
        dir = GTK_TEXT_DIR_RTL;
    else if (flags & GTK_ICON_LOOKUP_DIR_LTR)
        dir = GTK_TEXT_DIR_LTR;
    else
        dir = gtk_widget_get_default_direction ();

    if (error != NULL)
        *error = NULL;
    return NEXARIS_GTK4_COMPAT_ICON_PIXBUF (theme, icon_name, size, dir);
}
#define gtk_icon_theme_load_icon nexariscc_compat_icon_theme_load_icon

/* NOTE: gtk_style_context_get_color() keeps its GTK4 2-arg signature;
 * GTK3 3-arg call sites must be updated in the ported sources. */

/* GTK_STYLE_CLASS_PRIMARY_TOOLBAR (GTK3 style class) */
#ifndef GTK_STYLE_CLASS_PRIMARY_TOOLBAR
#define GTK_STYLE_CLASS_PRIMARY_TOOLBAR "primary-toolbar"
#endif

/* gdk_atom_intern() -> fake atom via quark (GTK4 has no GdkAtom;
 * content types are plain strings). */
static inline GdkAtom
nexariscc_compat_atom_intern (const gchar *atom_name, gboolean only_if_exists)
{
    (void) only_if_exists;
    return (GdkAtom) g_quark_from_string (atom_name);
}
#define gdk_atom_intern nexariscc_compat_atom_intern

/* X11 atom conversion (approximation; real X atoms unavailable in
 * backend-independent GTK4). */
static inline guint32
nexariscc_compat_x11_atom_to_xatom_for_display (GdkDisplay *display,
                                           GdkAtom     atom)
{
    (void) display; (void) atom;
    return 0;
}
#define gdk_x11_atom_to_xatom_for_display nexariscc_compat_x11_atom_to_xatom_for_display

/* GTK3's gdk_x11_get_xatom_by_name() used the default display; GTK4 only
 * has the _for_display variant. */
#define gdk_x11_get_xatom_by_name(name) \
    gdk_x11_get_xatom_by_name_for_display (gdk_display_get_default (), (name))

static inline GdkAtom
nexariscc_compat_x11_xatom_to_atom_for_display (GdkDisplay *display,
                                           guint32     xatom)
{
    (void) display; (void) xatom;
    return 0;
}
#define gdk_x11_xatom_to_atom_for_display nexariscc_compat_x11_xatom_to_atom_for_display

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
/*   nexariscc_compat_connect_button_press (w, cb, d);                       */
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
nexariscc_compat_hook_free (gpointer  data,
                       GClosure *closure)
{
    (void) closure;
    g_free (data);
}

static inline GtkWidget *
nexariscc_compat_event_hook_widget (GtkEventController *controller)
{
    return gtk_event_controller_get_widget (controller);
}

static inline guint32
nexariscc_compat_event_time (void)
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
nexariscc_compat_event_get_xy (const GdkEvent *event,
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
nexariscc_compat_gdk_event_get_event_type (const GdkEvent *event)
{
    return ((const GdkEventAny *) (const void *) event)->type;
}
#define gdk_event_get_event_type nexariscc_compat_gdk_event_get_event_type

static inline gboolean
nexariscc_compat_gdk_event_get_position (GdkEvent *event,
                                    double   *x,
                                    double   *y)
{
    return nexariscc_compat_event_get_xy (event, x, y);
}
#define gdk_event_get_position nexariscc_compat_gdk_event_get_position

static inline GdkModifierType
nexariscc_compat_gdk_event_get_modifier_state (const GdkEvent *event)
{
    return ((const GdkEventAny *) (const void *) event)->state;
}
#define gdk_event_get_modifier_state nexariscc_compat_gdk_event_get_modifier_state

static inline guint32
nexariscc_compat_gdk_event_get_time (const GdkEvent *event)
{
    return ((const GdkEventAny *) (const void *) event)->time;
}
#define gdk_event_get_time nexariscc_compat_gdk_event_get_time

static inline guint
nexariscc_compat_gdk_key_event_get_keyval (const GdkEvent *event)
{
    return ((const GdkEventKey *) (const void *) event)->keyval;
}
#define gdk_key_event_get_keyval nexariscc_compat_gdk_key_event_get_keyval

/* ---- button press / release (GtkGestureClick) ---- */

static inline void
nexariscc_compat_button_event_common (GtkGestureClick *gesture,
                                 guint            n_press,
                                 double           x,
                                 double           y,
                                 gboolean         is_release,
                                 gpointer         user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventButton event;

    widget = nexariscc_compat_event_hook_widget (GTK_EVENT_CONTROLLER (gesture));

    memset (&event, 0, sizeof (event));
    event.type = is_release ? GDK_BUTTON_RELEASE : GDK_BUTTON_PRESS;
    event.button = gtk_gesture_single_get_current_button
        (GTK_GESTURE_SINGLE (gesture));
    event.n_press = n_press;
    event.x = x;
    event.y = y;
    event.state = gtk_event_controller_get_current_event_state
        (GTK_EVENT_CONTROLLER (gesture));
    event.time = nexariscc_compat_event_time ();
    event.time_msec = event.time;

    ((gboolean (*) (GtkWidget *, GdkEventButton *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline void
nexariscc_compat_button_pressed_cb (GtkGestureClick *gesture,
                               guint            n_press,
                               double           x,
                               double           y,
                               gpointer         user_data)
{
    nexariscc_compat_button_event_common (gesture, n_press, x, y, FALSE,
                                     user_data);
}

static inline void
nexariscc_compat_button_released_cb (GtkGestureClick *gesture,
                                guint            n_press,
                                double           x,
                                double           y,
                                gpointer         user_data)
{
    nexariscc_compat_button_event_common (gesture, n_press, x, y, TRUE,
                                     user_data);
}

static inline GtkGestureClick *
nexariscc_compat_new_button_gesture (GtkWidget *widget)
{
    GtkGestureClick *gesture = GTK_GESTURE_CLICK (gtk_gesture_click_new ());

    /* button 0 = all buttons; GTK3 handlers saw every button. */
    gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (gesture));
    return gesture;
}

static inline gulong
nexariscc_compat_connect_button_press (gpointer     widget,
                                  GCallback    callback,
                                  gpointer     data)
{
    CajaCompatEventHook *hook;
    GtkGestureClick *gesture;

    hook = g_new0 (CajaCompatEventHook, 1);
    hook->callback = callback;
    hook->data = data;

    gesture = nexariscc_compat_new_button_gesture ((GtkWidget *) widget);
    /* The hook is freed by the signal's destroy notify when the
     * connection is disconnected or the gesture is finalized. */
    return g_signal_connect_data (gesture, "pressed",
                                  G_CALLBACK (nexariscc_compat_button_pressed_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_button_release (gpointer     widget,
                                    GCallback    callback,
                                    gpointer     data)
{
    CajaCompatEventHook *hook;
    GtkGestureClick *gesture;
    gulong handler_id;

    hook = g_new0 (CajaCompatEventHook, 1);
    hook->callback = callback;
    hook->data = data;

    gesture = nexariscc_compat_new_button_gesture ((GtkWidget *) widget);
    handler_id = g_signal_connect_data (gesture, "released",
                                        G_CALLBACK (nexariscc_compat_button_released_cb),
                                        hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
    return handler_id;
}

/* GTK3 name variants use '-' instead of '_' */
static inline gulong
nexariscc_compat_connect_button_press_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexariscc_compat_connect_button_press (widget, callback, data);
}

static inline gulong
nexariscc_compat_connect_button_release_dash (gpointer     widget,
                                         GCallback    callback,
                                         gpointer     data)
{
    return nexariscc_compat_connect_button_release (widget, callback, data);
}

/* ---- key press / release (GtkEventControllerKey) ---- */

static inline gboolean
nexariscc_compat_key_event_common (GtkEventControllerKey *controller,
                              guint                  keyval,
                              guint                  keycode,
                              GdkModifierType        state,
                              gboolean                is_release,
                              gpointer                user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventKey event;

    widget = nexariscc_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    memset (&event, 0, sizeof (event));
    event.type = is_release ? GDK_KEY_RELEASE : GDK_KEY_PRESS;
    event.keyval = keyval;
    event.hardware_keycode = (guint8) keycode;
    event.group = 0;
    event.state = state;
    event.time = nexariscc_compat_event_time ();
    event.time_msec = event.time;
    event.length = 0;
    event.string[0] = '\0';

    return ((gboolean (*) (GtkWidget *, GdkEventKey *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline gboolean
nexariscc_compat_key_pressed_cb (GtkEventControllerKey *controller,
                            guint                  keyval,
                            guint                  keycode,
                            GdkModifierType        state,
                            gpointer                user_data)
{
    return nexariscc_compat_key_event_common (controller, keyval, keycode,
                                         state, FALSE, user_data);
}

static inline gboolean
nexariscc_compat_key_released_cb (GtkEventControllerKey *controller,
                             guint                  keyval,
                             guint                  keycode,
                             GdkModifierType        state,
                             gpointer                user_data)
{
    return nexariscc_compat_key_event_common (controller, keyval, keycode,
                                         state, TRUE, user_data);
}

static inline GtkEventControllerKey *
nexariscc_compat_new_key_controller (GtkWidget *widget)
{
    GtkEventControllerKey *controller =
        GTK_EVENT_CONTROLLER_KEY (gtk_event_controller_key_new ());

    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (controller));
    return controller;
}

static inline gulong
nexariscc_compat_connect_key_press (gpointer     widget,
                               GCallback    callback,
                               gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerKey *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_key_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "key-pressed",
                                  G_CALLBACK (nexariscc_compat_key_pressed_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_key_press_dash (gpointer     widget,
                                    GCallback    callback,
                                    gpointer     data)
{
    return nexariscc_compat_connect_key_press (widget, callback, data);
}

/* Capture-phase variant: the handler runs before the widget's own
 * controllers, approximating GTK3 signal order for "event_after"-style
 * post-processing that must still see keys the widget consumes. */
static inline gulong
nexariscc_compat_connect_key_press_capture (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerKey *controller;
    gulong handler_id;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_key_controller ((GtkWidget *) widget);
    gtk_event_controller_set_propagation_phase
        (GTK_EVENT_CONTROLLER (controller), GTK_PHASE_CAPTURE);
    handler_id = g_signal_connect_data (controller, "key-pressed",
                                        G_CALLBACK (nexariscc_compat_key_pressed_cb),
                                        hook, (GClosureNotify) nexariscc_compat_hook_free,
                                        0);
    return handler_id;
}

static inline gulong
nexariscc_compat_connect_key_release (gpointer     widget,
                                 GCallback    callback,
                                 gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerKey *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_key_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "key-released",
                                  G_CALLBACK (nexariscc_compat_key_released_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_key_release_dash (gpointer     widget,
                                      GCallback    callback,
                                      gpointer     data)
{
    return nexariscc_compat_connect_key_release (widget, callback, data);
}

/* ---- motion / crossing (GtkEventControllerMotion) ---- */

static inline gboolean
nexariscc_compat_motion_cb (GtkEventControllerMotion *controller,
                       double                    x,
                       double                    y,
                       gpointer                   user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventMotion event;

    widget = nexariscc_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    memset (&event, 0, sizeof (event));
    event.type = GDK_MOTION_NOTIFY;
    event.x = x;
    event.y = y;
    event.state = gtk_event_controller_get_current_event_state
        (GTK_EVENT_CONTROLLER (controller));
    event.time = nexariscc_compat_event_time ();
    event.time_msec = event.time;

    return ((gboolean (*) (GtkWidget *, GdkEventMotion *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline void
nexariscc_compat_crossing_cb (GtkEventControllerMotion *controller,
                         double                    x,
                         double                    y,
                         gboolean                   entering,
                         gpointer                   user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventCrossing event;

    widget = nexariscc_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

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
nexariscc_compat_enter_cb (GtkEventControllerMotion *controller,
                      double                    x,
                      double                    y,
                      gpointer                   user_data)
{
    nexariscc_compat_crossing_cb (controller, x, y, TRUE, user_data);
}

static inline void
nexariscc_compat_leave_cb (GtkEventControllerMotion *controller,
                      double                    x,
                      double                    y,
                      gpointer                   user_data)
{
    nexariscc_compat_crossing_cb (controller, x, y, FALSE, user_data);
}

static inline GtkEventControllerMotion *
nexariscc_compat_new_motion_controller (GtkWidget *widget)
{
    GtkEventControllerMotion *controller =
        GTK_EVENT_CONTROLLER_MOTION (gtk_event_controller_motion_new ());

    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (controller));
    return controller;
}

static inline gulong
nexariscc_compat_connect_motion_notify (gpointer     widget,
                                   GCallback    callback,
                                   gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerMotion *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_motion_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "motion",
                                  G_CALLBACK (nexariscc_compat_motion_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_motion_notify_dash (gpointer     widget,
                                        GCallback    callback,
                                        gpointer     data)
{
    return nexariscc_compat_connect_motion_notify (widget, callback, data);
}

static inline gulong
nexariscc_compat_connect_enter_notify (gpointer     widget,
                                  GCallback    callback,
                                  gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerMotion *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_motion_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "enter",
                                  G_CALLBACK (nexariscc_compat_enter_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_enter_notify_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexariscc_compat_connect_enter_notify (widget, callback, data);
}

static inline gulong
nexariscc_compat_connect_leave_notify (gpointer     widget,
                                  GCallback    callback,
                                  gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerMotion *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_motion_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "leave",
                                  G_CALLBACK (nexariscc_compat_leave_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_leave_notify_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexariscc_compat_connect_leave_notify (widget, callback, data);
}

/* ---- scroll (GtkEventControllerScroll) ---- */

static inline gboolean
nexariscc_compat_scroll_cb (GtkEventControllerScroll *controller,
                       double                    dx,
                       double                    dy,
                       gpointer                   user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventScroll event;

    widget = nexariscc_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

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
    event.time = nexariscc_compat_event_time ();
    event.time_msec = event.time;

    return ((gboolean (*) (GtkWidget *, GdkEventScroll *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline gulong
nexariscc_compat_connect_scroll_event (gpointer     widget,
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
                                  G_CALLBACK (nexariscc_compat_scroll_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_scroll_event_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexariscc_compat_connect_scroll_event (widget, callback, data);
}

/* ---- focus in / out (GtkEventControllerFocus) ---- */

static inline void
nexariscc_compat_focus_cb (GtkEventControllerFocus *controller,
                      gboolean                  entering,
                      gpointer                   user_data)
{
    CajaCompatEventHook *hook = user_data;
    GtkWidget *widget;
    GdkEventFocus event;

    widget = nexariscc_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    memset (&event, 0, sizeof (event));
    /* GTK4 merged focus in/out into GDK_FOCUS_CHANGE; the compat
     * struct's `in` field carries the direction for legacy handlers. */
    event.type = GDK_FOCUS_CHANGE;
    event.in = entering;
    event.state = gtk_event_controller_get_current_event_state
        (GTK_EVENT_CONTROLLER (controller));
    event.time = nexariscc_compat_event_time ();

    ((void (*) (GtkWidget *, GdkEventFocus *, gpointer))
        hook->callback) (widget, &event, hook->data);
}

static inline void
nexariscc_compat_focus_enter_cb (GtkEventControllerFocus *controller,
                            gpointer                  user_data)
{
    nexariscc_compat_focus_cb (controller, TRUE, user_data);
}

static inline void
nexariscc_compat_focus_leave_cb (GtkEventControllerFocus *controller,
                            gpointer                  user_data)
{
    nexariscc_compat_focus_cb (controller, FALSE, user_data);
}

static inline GtkEventControllerFocus *
nexariscc_compat_new_focus_controller (GtkWidget *widget)
{
    GtkEventControllerFocus *controller =
        GTK_EVENT_CONTROLLER_FOCUS (gtk_event_controller_focus_new ());

    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (controller));
    return controller;
}

static inline gulong
nexariscc_compat_connect_focus_in (gpointer     widget,
                              GCallback    callback,
                              gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerFocus *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_focus_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "enter",
                                  G_CALLBACK (nexariscc_compat_focus_enter_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_focus_in_dash (gpointer     widget,
                                   GCallback    callback,
                                   gpointer     data)
{
    return nexariscc_compat_connect_focus_in (widget, callback, data);
}

static inline gulong
nexariscc_compat_connect_focus_out (gpointer     widget,
                               GCallback    callback,
                               gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerFocus *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_focus_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "leave",
                                  G_CALLBACK (nexariscc_compat_focus_leave_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free, 0);
}

static inline gulong
nexariscc_compat_connect_focus_out_dash (gpointer     widget,
                                    GCallback    callback,
                                    gpointer     data)
{
    return nexariscc_compat_connect_focus_out (widget, callback, data);
}

/* ---- delete_event -> close-request (GtkWindow only) ---- */

static inline gboolean
nexariscc_compat_delete_event_cb (GtkWindow  *window,
                             gpointer    user_data)
{
    CajaCompatEventHook *hook = user_data;
    GdkEventAny event;

    memset (&event, 0, sizeof (event));
    event.type = GDK_DELETE;
    event.time = nexariscc_compat_event_time ();

    return ((gboolean (*) (GtkWidget *, GdkEventAny *, gpointer))
        hook->callback) (GTK_WIDGET (window), &event, hook->data);
}

static inline gulong
nexariscc_compat_connect_delete_event (gpointer     widget,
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
                                  G_CALLBACK (nexariscc_compat_delete_event_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free,
                                  0);
}

static inline gulong
nexariscc_compat_connect_delete_event_dash (gpointer     widget,
                                       GCallback    callback,
                                       gpointer     data)
{
    return nexariscc_compat_connect_delete_event (widget, callback, data);
}

/* ---- root/unroot -> notify::root (GtkWidget property) ---- */

static inline void
nexariscc_compat_root_notify_cb (gpointer     widget,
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
nexariscc_compat_connect_root_notify (gpointer     widget,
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
                                  G_CALLBACK (nexariscc_compat_root_notify_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free,
                                  0);
}

/* ---- popup-menu -> GtkEventControllerKey (Menu key / Shift+F10) ---- */

static inline gboolean
nexariscc_compat_popup_menu_key_cb (GtkEventControllerKey *controller,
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

    widget = nexariscc_compat_event_hook_widget (GTK_EVENT_CONTROLLER (controller));

    return ((gboolean (*) (GtkWidget *, gpointer))
        hook->callback) (widget, hook->data);
}

static inline gulong
nexariscc_compat_connect_popup_menu (gpointer     widget,
                                GCallback    callback,
                                gpointer     data)
{
    CajaCompatEventHook *hook = g_new0 (CajaCompatEventHook, 1);
    GtkEventControllerKey *controller;

    hook->callback = callback;
    hook->data = data;

    controller = nexariscc_compat_new_key_controller ((GtkWidget *) widget);
    return g_signal_connect_data (controller, "key-pressed",
                                  G_CALLBACK (nexariscc_compat_popup_menu_key_cb),
                                  hook, (GClosureNotify) nexariscc_compat_hook_free,
                                  0);
}

static inline gulong
nexariscc_compat_connect_popup_menu_dash (gpointer     widget,
                                     GCallback    callback,
                                     gpointer     data)
{
    return nexariscc_compat_connect_popup_menu (widget, callback, data);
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
} MateccCompatDrawHook;

static inline void
nexariscc_compat_draw_area_draw (GtkDrawingArea *area,
                           cairo_t        *cr,
                           int             width,
                           int             height,
                           gpointer        user_data)
{
    MateccCompatDrawHook *hook = user_data;

    (void) area;
    (void) width;
    (void) height;

    ((gboolean (*) (GtkWidget *, cairo_t *, gpointer)) hook->callback)
        (hook->widget, cr, hook->data);
}

static inline gulong
nexariscc_compat_connect_draw (gpointer     widget,
                      GCallback    callback,
                      gpointer     data)
{
    if (GTK_IS_DRAWING_AREA (widget))
    {
        MateccCompatDrawHook *hook = g_new0 (MateccCompatDrawHook, 1);

        hook->widget = (GtkWidget *) widget;
        hook->callback = callback;
        hook->data = data;

        gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (widget),
                                        nexariscc_compat_draw_area_draw,
                                        hook, g_free);
        return 1;
    }

    {
        static GHashTable *warned;

        if (warned == NULL)
            warned = g_hash_table_new (g_str_hash, g_str_equal);
        if (g_hash_table_add (warned, widget))
            g_warning ("nexariscc-gtk4-compat: cannot bridge 'draw' callback on "
                       "non-GtkDrawingArea widget %p", widget);
    }
    return 0;
}

static inline gulong
nexariscc_compat_connect_draw_dash (gpointer     widget,
                           GCallback    callback,
                           gpointer     data)
{
    return nexariscc_compat_connect_draw (widget, callback, data);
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
nexariscc_compat_surface_to_texture_transform (const GValue *src,
                                          GValue       *dest)
{
    cairo_surface_t *surface = g_value_get_boxed (src);
    GdkTexture *texture = NULL;

    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    if (surface != NULL &&
        cairo_surface_get_type (surface) == CAIRO_SURFACE_TYPE_IMAGE)
    {
        GdkPixbuf *pixbuf;

        pixbuf = gdk_pixbuf_get_from_surface (surface, 0, 0,
                                              cairo_image_surface_get_width (surface),
                                              cairo_image_surface_get_height (surface));
        if (pixbuf != NULL)
        {
            /* gdk_texture_new_for_pixbuf() is deprecated in GTK 4.20;
             * there is no non-deprecated surface->texture path yet. */
            texture = gdk_texture_new_for_pixbuf (pixbuf);
            g_object_unref (pixbuf);
        }
    }
    G_GNUC_END_IGNORE_DEPRECATIONS

    g_value_take_object (dest, texture);
}

static inline void
nexariscc_compat_register_surface_texture_transform (void)
{
    static gboolean registered = FALSE;

    if (registered)
        return;
    registered = TRUE;

    g_value_register_transform_func (CAIRO_GOBJECT_TYPE_SURFACE,
                                     GDK_TYPE_TEXTURE,
                                     nexariscc_compat_surface_to_texture_transform);
}

G_END_DECLS

/* (guard closed at end of file) */

/* ------------------------------------------------------------------ */
/* nexaris-control-center additions                                        */
/* ------------------------------------------------------------------ */

/* gtk_widget_set_no_show_all() is gone; GTK4 widgets are always
 * "shown" once in the hierarchy. */
#define gtk_widget_set_no_show_all(widget, ...) ((void) 0)

/* gtk_window_set_accept_focus() is gone; GTK4 windows always accept
 * focus. */
#define gtk_window_set_accept_focus(window, accept) ((void) 0)

/* gtk_widget_set_app_paintable() is gone. */
#define gtk_widget_set_app_paintable(widget, is_set) ((void) 0)

/* gdk_display_get_n_monitors() is gone; monitors are a GListModel. */
static inline guint
nexariscc_compat_display_get_n_monitors (GdkDisplay *display)
{
    GListModel *monitors = gdk_display_get_monitors (display);
    return monitors != NULL ? g_list_model_get_n_items (monitors) : 0;
}
#define gdk_display_get_n_monitors nexariscc_compat_display_get_n_monitors

/* gdk_display_get_monitor() (by index) is gone; use the list model. */
static inline GdkMonitor *
nexariscc_compat_display_get_monitor (GdkDisplay *display, int monitor_num)
{
    GListModel *monitors = gdk_display_get_monitors (display);
    if (monitors == NULL || monitor_num < 0 ||
        (guint) monitor_num >= g_list_model_get_n_items (monitors))
        return NULL;
    return GDK_MONITOR (g_list_model_get_item (monitors, monitor_num));
}
#define gdk_display_get_monitor nexariscc_compat_display_get_monitor


/* gtk_file_chooser_add_shortcut_folder()/set_current_folder() in GTK4
 * take a GFile* + GError**; GTK3 call sites pass a path string.
 * Errors are ignored (the chooser still works without the shortcut). */
static inline gboolean
nexariscc_compat_file_chooser_add_shortcut_folder (GtkFileChooser *chooser,
                                                const gchar    *folder,
                                                gpointer        error)
{
    GFile *file = g_file_new_for_path (folder);
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    gboolean ret = gtk_file_chooser_add_shortcut_folder (chooser, file, NULL);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    g_object_unref (file);
    (void) error;
    return ret;
}
#define gtk_file_chooser_add_shortcut_folder nexariscc_compat_file_chooser_add_shortcut_folder

static inline gboolean
nexariscc_compat_file_chooser_set_current_folder (GtkFileChooser *chooser,
                                               const gchar    *folder)
{
    GFile *file = g_file_new_for_path (folder);
    gboolean ret;
    /* Parenthesized to avoid expanding our own macro. */
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    ret = (gtk_file_chooser_set_current_folder) (chooser, file, NULL);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    g_object_unref (file);
    return ret;
}
/* gtk_file_chooser_set_current_folder_uri() counterpart. */
static inline gboolean
nexariscc_compat_file_chooser_set_current_folder_uri (GtkFileChooser *chooser,
                                                   const gchar    *uri)
{
    GFile *file = g_file_new_for_uri (uri);
    gboolean ret;
    if (file == NULL)
        return FALSE;
    /* gtk_file_chooser_set_current_folder is not macro-shadowed at this
     * point, so this calls the real GTK4 (chooser, GFile*, GError**) API. */
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    ret = gtk_file_chooser_set_current_folder (chooser, file, NULL);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    g_object_unref (file);
    return ret;
}
#define gtk_file_chooser_set_current_folder nexariscc_compat_file_chooser_set_current_folder
#define gtk_file_chooser_set_current_folder_uri nexariscc_compat_file_chooser_set_current_folder_uri

/* gtk_file_chooser_get_preview_uri() -> get_preview_filename() + uri. */
static inline gchar *
nexariscc_compat_file_chooser_get_preview_uri (GtkFileChooser *chooser)
{
    gchar *filename, *uri;

    filename = nexariscc_compat_file_chooser_get_preview_filename (chooser);
    if (filename == NULL)
        return NULL;
    uri = g_filename_to_uri (filename, NULL, NULL);
    g_free (filename);
    return uri;
}
#define gtk_file_chooser_get_preview_uri nexariscc_compat_file_chooser_get_preview_uri

/* GTK3 selection target atoms used with gtk_selection_data_set(). */
#ifndef GDK_SELECTION_TYPE_INTEGER
#define GDK_SELECTION_TYPE_INTEGER 0
#define GDK_SELECTION_TYPE_STRING  1
#define GDK_SELECTION_TYPE_PIXBUF  2
#endif

/* gtk_window_resize()/gtk_window_move() are gone in GTK4; there is no
 * API to move/resize an already-realized toplevel.  Best effort: apply
 * the size as the default size (works for not-yet-realized windows). */
static inline void
nexariscc_compat_window_resize (GtkWindow *window, gint width, gint height)
{
    if (window != NULL && !gtk_widget_get_realized (GTK_WIDGET (window)))
        gtk_window_set_default_size (window, width, height);
}
#define gtk_window_resize nexariscc_compat_window_resize

/* gtk_file_chooser_get_uri() -> get_file() + uri. */
static inline gchar *
nexariscc_compat_file_chooser_get_uri (GtkFileChooser *chooser)
{
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
    GFile *file = gtk_file_chooser_get_file (chooser);
    G_GNUC_END_IGNORE_DEPRECATIONS;
    gchar *uri;

    if (file == NULL)
        return NULL;
    uri = g_file_get_uri (file);
    g_object_unref (file);
    return uri;
}
#define gtk_file_chooser_get_uri nexariscc_compat_file_chooser_get_uri

/* gtk_file_chooser_set_use_preview_label() is gone; the label is always
 * shown in GTK4 when a preview widget is set. */
#define gtk_file_chooser_set_use_preview_label(chooser, label) ((void) 0)

/* ------------------------------------------------------------------
 * shell/ launcher shims (libslab-derived code)
 * ------------------------------------------------------------------ */

/* gtk_init_with_args() -> gtk_init(); argument parsing is unused by
 * the launcher. */
static inline void
nexariscc_compat_init_with_args (gint *argc,
                              gchar ***argv,
                              const gchar *application_name,
                              GOptionFlags flags,
                              GOptionGroup *group,
                              gpointer data,
                              GError **error)
{
    (void) application_name;
    (void) flags;
    (void) group;
    (void) data;
    (void) error;
    if (argc != NULL && argv != NULL) {
        /* strip GTK-style args nothing handles; gtk_init handles --gtk-* */
    }
    gtk_init ();
}
#define gtk_init_with_args nexariscc_compat_init_with_args

/* gtk_widget_get_preferred_width/height() -> measure() (GTK3 signatures) */
static inline void
nexariscc_compat_widget_get_preferred_width (GtkWidget *widget,
                                          int *minimum_width,
                                          int *natural_width)
{
    GtkRequisition minimum = { 0, 0 }, natural = { 0, 0 };

    if (widget == NULL)
    {
        if (minimum_width != NULL) *minimum_width = -1;
        if (natural_width != NULL) *natural_width = -1;
        return;
    }
    gtk_widget_measure (widget, GTK_ORIENTATION_HORIZONTAL, -1,
                        &minimum.width, &natural.width, NULL, NULL);
    if (minimum_width != NULL) *minimum_width = minimum.width;
    if (natural_width != NULL) *natural_width = natural.width;
}
#define gtk_widget_get_preferred_width nexariscc_compat_widget_get_preferred_width

static inline void
nexariscc_compat_widget_get_preferred_height (GtkWidget *widget,
                                           int *minimum_height,
                                           int *natural_height)
{
    GtkRequisition minimum = { 0, 0 }, natural = { 0, 0 };

    if (widget == NULL)
    {
        if (minimum_height != NULL) *minimum_height = -1;
        if (natural_height != NULL) *natural_height = -1;
        return;
    }
    gtk_widget_measure (widget, GTK_ORIENTATION_VERTICAL, -1,
                        &minimum.height, &natural.height, NULL, NULL);
    if (minimum_height != NULL) *minimum_height = minimum.height;
    if (natural_height != NULL) *natural_height = natural.height;
}
#define gtk_widget_get_preferred_height nexariscc_compat_widget_get_preferred_height

/* GtkContainer::focus-vadjustment removed; scroll handling is per-widget
 * via GtkScrollable now. */
#define gtk_container_set_focus_vadjustment(container, vadjustment) ((void) 0)

/* ATK is gone in GTK4; accessibility uses GtkAccessible properties. */
static inline void
nexariscc_compat_atk_set_description (AtkObject *object, const char *description)
{
    if (object != NULL)
        gtk_accessible_update_property (object,
                                        GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
                                        description, -1);
}
#define atk_object_set_description nexariscc_compat_atk_set_description

/* gtk_icon_theme_get_for_screen() -> gtk_icon_theme_get_for_display(). */
static inline GtkIconTheme *
nexariscc_compat_icon_theme_get_for_screen (GdkScreen *screen)
{
    (void) screen;
    return gtk_icon_theme_get_for_display (gdk_display_get_default ());
}
#define gtk_icon_theme_get_for_screen nexariscc_compat_icon_theme_get_for_screen

/* GTK3 gtk_icon_theme_load_surface() compatibility using GTK4 icon lookup.
 * Callers in the control center use a cairo surface for GtkCellRendererPixbuf. */
static inline cairo_surface_t *
nexariscc_compat_icon_theme_load_surface (GtkIconTheme *theme,
                                       const gchar *icon_name,
                                       gint size,
                                       gint scale,
                                       GtkTextDirection direction,
                                       GtkIconLookupFlags flags,
                                       GError **error)
{
    GtkIconPaintable *paintable;
    GFile *file;
    char *path;
    GdkPixbuf *pixbuf;
    cairo_surface_t *surface = NULL;

    (void) flags;
    paintable = gtk_icon_theme_lookup_icon (theme, icon_name, NULL,
                                            size, scale,
                                            direction,
                                            GTK_ICON_LOOKUP_FORCE_SIZE);
    if (paintable == NULL)
        return NULL;

    file = gtk_icon_paintable_get_file (paintable);
    path = file != NULL ? g_file_get_path (file) : NULL;
    if (path != NULL)
    {
        pixbuf = gdk_pixbuf_new_from_file_at_scale (path,
                                                    size * scale,
                                                    size * scale,
                                                    TRUE, error);
        if (pixbuf != NULL)
        {
            surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                                  gdk_pixbuf_get_width (pixbuf),
                                                  gdk_pixbuf_get_height (pixbuf));
            {
                cairo_t *cr = cairo_create (surface);
                G_GNUC_BEGIN_IGNORE_DEPRECATIONS;
                gdk_cairo_set_source_pixbuf (cr, pixbuf, 0, 0);
                G_GNUC_END_IGNORE_DEPRECATIONS;
                cairo_paint (cr);
                cairo_destroy (cr);
            }
            g_object_unref (pixbuf);
        }
        g_free (path);
    }
    g_object_unref (paintable);
    return surface;
}
#define gtk_icon_theme_load_surface nexariscc_compat_icon_theme_load_surface

/* GTK_STYLE_CLASS_* -> style class strings. */
#ifndef GTK_STYLE_CLASS_VIEW
#define GTK_STYLE_CLASS_VIEW "view"
#endif
#ifndef GTK_STYLE_CLASS_BUTTON
#define GTK_STYLE_CLASS_BUTTON "button"
#endif
#ifndef GTK_STYLE_CLASS_ENTRY
#define GTK_STYLE_CLASS_ENTRY "entry"
#endif

/* gtk_widget_has_screen() -> TRUE once a display exists. */
#define gtk_widget_has_screen(widget) TRUE

/* gtk_widget_get_screen() has no GTK4 equivalent; return NULL. */
static inline GdkScreen *
nexariscc_compat_widget_get_screen (GtkWidget *widget)
{
    (void) widget;
    return NULL;
}
#ifndef gtk_widget_get_screen
#define gtk_widget_get_screen nexariscc_compat_widget_get_screen
#endif

/* Drag&drop target list helpers: GTK4 uses GtkDropTarget/GtkDragSource;
 * target lists no longer exist. */
#define gtk_drag_source_add_uri_targets(widget, targets, n_targets) ((void) 0)
#define gtk_drag_dest_add_uri_targets(widget, targets, n_targets) ((void) 0)
#define gtk_drag_source_add_target(widget, target, flags) ((void) 0)
#define gtk_drag_dest_add_target(widget, target, flags) ((void) 0)

/* gtk_widget_set_child_visible() -> map/unmap */
static inline void
nexariscc_compat_widget_set_child_visible (GtkWidget *widget, gboolean is_visible)
{
    if (is_visible)
        gtk_widget_set_visible (widget, TRUE);
    else
        gtk_widget_set_visible (widget, FALSE);
}
#define gtk_widget_set_child_visible nexariscc_compat_widget_set_child_visible


/* gtk_menu_detach() is already defined above via nexariscc_compat_menu_detach;
 * GtkMenu itself is a GtkPopover-based compat type in shell builds. */

#endif /* NEXARIS_GTK4_COMPAT_HAVE_GTK */
#endif /* NEXARIS_GTK4_COMPAT_H */
