/* GTK4 compatibility helpers for nexaris-notification-daemon theme engines */
#ifndef MND_THEME_COMPAT_H
#define MND_THEME_COMPAT_H

#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

G_BEGIN_DECLS

/* gtk_image_*_from_pixbuf() are deprecated in GTK4; go through a
 * paintable memory texture instead. */
static inline GdkTexture *
mnd_texture_from_pixbuf (GdkPixbuf *pixbuf)
{
	GdkMemoryFormat format;
	gsize rowstride, size;
	guchar *copy;
	GBytes *bytes;
	GdkTexture *texture;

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
mnd_image_new_from_pixbuf (GdkPixbuf *pixbuf)
{
	GdkTexture *texture = mnd_texture_from_pixbuf (pixbuf);
	GtkWidget *image = texture ? gtk_image_new_from_paintable (GDK_PAINTABLE (texture))
	                           : gtk_image_new ();

	g_clear_pointer (&texture, g_object_unref);
	return image;
}
#define gtk_image_new_from_pixbuf mnd_image_new_from_pixbuf

static inline void
mnd_image_set_from_pixbuf (GtkImage *image, GdkPixbuf *pixbuf)
{
	GdkTexture *texture = mnd_texture_from_pixbuf (pixbuf);

	gtk_image_set_from_paintable (image,
	                              texture ? GDK_PAINTABLE (texture) : NULL);
	g_clear_pointer (&texture, g_object_unref);
}
#define gtk_image_set_from_pixbuf mnd_image_set_from_pixbuf

/* ---- display / monitor helpers ---- */

static inline GdkDisplay *
mnd_widget_get_display (GtkWidget *widget)
{
	GtkNative  *native;
	GdkSurface *surface;

	if (widget == NULL)
		return gdk_display_get_default ();

	native = gtk_widget_get_native (widget);
	if (native == NULL)
		return gdk_display_get_default ();

	surface = gtk_native_get_surface (native);
	if (surface == NULL)
		return gdk_display_get_default ();

	return gdk_surface_get_display (surface);
}

static inline GdkMonitor *
mnd_display_get_monitor_at_point (GdkDisplay *display, int x, int y)
{
	GListModel *monitors;
	guint       n, i;
	GdkMonitor *found = NULL;

	if (display == NULL)
		return NULL;

	monitors = gdk_display_get_monitors (display);
	if (monitors == NULL)
		return NULL;

	n = g_list_model_get_n_items (monitors);
	for (i = 0; i < n; i++)
	{
		GdkMonitor   *m = g_list_model_get_item (monitors, i);
		GdkRectangle  g;

		gdk_monitor_get_geometry (m, &g);
		if (x >= g.x && x < g.x + g.width &&
		    y >= g.y && y < g.y + g.height)
		{
			found = m;
			break;
		}
		g_object_unref (m);
	}

	return found;
}

/* ---- style helpers ----
 * GTK4 no longer exposes computed "background-color" through
 * GtkStyleContext.  Return fixed approximations of the classic Nexaris
 * notification colors (white body, bluish selected stripe). */

/* gtk_style_context_lookup_color() is deprecated in GTK4 but is still the
 * only way to resolve a theme's CSS colors for custom cairo drawing.
 * Callers set the desired state on the context beforehand, so the lookup
 * resolves the color for that state. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
static inline gboolean
mnd_style_context_lookup_color (GtkStyleContext *context,
                                const char      *color_name,
                                GdkRGBA         *color)
{
    return gtk_style_context_lookup_color (context, color_name, color);
}
#pragma GCC diagnostic pop

static inline void
mnd_get_background_color (GtkStyleContext *context,
                          GtkStateFlags    state,
                          GdkRGBA         *color)
{
	(void) state; /* the caller already applied it to the context */

	if (state & GTK_STATE_FLAG_SELECTED)
	{
		/* Prefer an accent color; otherwise the selected-state
		 * background (themes style :selected differently). */
		if (mnd_style_context_lookup_color (context, "accent-color", color) ||
		    mnd_style_context_lookup_color (context, "background-color", color))
			return;

		color->red   = 0.55;
		color->green = 0.70;
		color->blue  = 0.90;
		color->alpha = 1.0;
		return;
	}

	if (mnd_style_context_lookup_color (context, "background-color", color))
		return;

	color->red   = 1.0;
	color->green = 1.0;
	color->blue  = 1.0;
	color->alpha = 1.0;
}

/* ---- icon loading: GIcon/name -> GdkPixbuf ---- */

static inline GdkPixbuf *
mnd_icon_load_pixbuf (GIcon      *gicon,
                      const char *icon_name,
                      int         size)
{
	GtkIconTheme     *theme;
	GtkIconPaintable *paintable;
	GdkPaintable     *image;
	GdkTexture       *texture;
	GBytes           *bytes;
	GdkPixbuf        *pixbuf = NULL;

	theme = gtk_icon_theme_get_for_display (gdk_display_get_default ());

	if (gicon != NULL)
		paintable = gtk_icon_theme_lookup_by_gicon (theme, gicon, size, 1,
							    GTK_TEXT_DIR_LTR,
							    GTK_ICON_LOOKUP_PRELOAD);
	else if (icon_name != NULL)
		paintable = gtk_icon_theme_lookup_icon (theme, icon_name, NULL,
							size, 1, GTK_TEXT_DIR_LTR,
							GTK_ICON_LOOKUP_PRELOAD);
	else
		return NULL;

	if (paintable == NULL)
		return NULL;

	image = gdk_paintable_get_current_image (GDK_PAINTABLE (paintable));
	if (image != NULL && GDK_IS_TEXTURE (image))
	{
		int w, h;

		texture = GDK_TEXTURE (image);
		w = gdk_texture_get_width (texture);
		h = gdk_texture_get_height (texture);
		bytes = gdk_texture_save_to_png_bytes (texture);
		if (bytes != NULL)
			pixbuf = gdk_pixbuf_new_from_bytes (bytes, GDK_COLORSPACE_RGB,
							   TRUE, 8, w, h, w * 4);
	}

	g_object_unref (paintable);
	return pixbuf;
}

static inline GdkPixbuf *
mnd_icon_name_to_pixbuf (const char *icon_name, int size)
{
	return mnd_icon_load_pixbuf (NULL, icon_name, size);
}

/* ---- container helpers ---- */

static inline void
mnd_box_pack (GtkBox     *box,
              GtkWidget *child,
              gboolean   expand,
              gboolean   fill,
              guint      padding)
{
	gtk_box_append (box, child);

	/* GTK3 semantics: expand controls whether the child receives extra
	 * space; fill controls whether it fills that space or keeps its
	 * natural size aligned to the start. */
	gtk_widget_set_hexpand (child, expand);
	gtk_widget_set_vexpand (child, expand);
	gtk_widget_set_halign  (child, fill ? GTK_ALIGN_FILL : GTK_ALIGN_START);
	gtk_widget_set_valign  (child, fill ? GTK_ALIGN_FILL : GTK_ALIGN_START);

	if (padding > 0)
	{
		gtk_widget_set_margin_start  (child, padding);
		gtk_widget_set_margin_end    (child, padding);
		gtk_widget_set_margin_top    (child, padding);
		gtk_widget_set_margin_bottom (child, padding);
	}
}

#define gtk_box_pack_start mnd_box_pack
#define gtk_box_pack_end   mnd_box_pack

#define GTK_CONTAINER(w) ((GtkWidget *) (w))

static inline void
mnd_container_add (GtkWidget *container, GtkWidget *widget)
{
	if (GTK_IS_BOX (container))
		gtk_box_append (GTK_BOX (container), widget);
	else if (GTK_IS_WINDOW (container))
		gtk_window_set_child (GTK_WINDOW (container), widget);
	else if (GTK_IS_BUTTON (container))
		gtk_button_set_child (GTK_BUTTON (container), widget);
	else
		gtk_widget_set_parent (widget, container);
}

#define gtk_container_add mnd_container_add

static inline void
mnd_show_all (GtkWidget *widget)
{
	GtkWidget *child;

	/* Never force popovers (e.g. GtkDropDown popups) visible: mapping a
	 * grabbing popup before its toplevel is top-most triggers Gdk warnings
	 * and can leave the popup stuck open. */
	if (GTK_IS_POPOVER (widget))
		return;

	gtk_widget_set_visible (widget, TRUE);
	child = gtk_widget_get_first_child (widget);
	while (child != NULL)
	{
		mnd_show_all (child);
		child = gtk_widget_get_next_sibling (child);
	}
}

#define gtk_widget_show_all mnd_show_all

/* Remove and destroy all children of a container widget. */
static inline void
mnd_container_clear_children (GtkWidget *container)
{
	GtkWidget *child = gtk_widget_get_first_child (container);

	while (child != NULL)
	{
		GtkWidget *next = gtk_widget_get_next_sibling (child);
		gtk_widget_unparent (child);
		child = next;
	}
}

/* ---- misc ---- */

#define gtk_widget_destroy(w) \
	(GTK_IS_WINDOW (w) ? gtk_window_destroy (GTK_WINDOW (w)) \
	                   : gtk_widget_unparent (GTK_WIDGET (w)))

/* gtk_window_set_type_hint() has no GTK4 equivalent; positioning is
 * handled by gtk4-layer-shell on Wayland. */
#define gtk_window_set_type_hint(win, hint) ((void) 0)

/* GTK3 types/functions removed in GTK4 */
typedef graphene_point_t GdkPoint;
#define GTK_STYLE_CLASS_VIEW "view"

G_END_DECLS


/* ---- allocation helpers ---- */

static inline void
mnd_widget_get_allocation (GtkWidget *widget, GtkAllocation *allocation)
{
	allocation->x = 0;
	allocation->y = 0;
	allocation->width  = gtk_widget_get_width  (widget);
	allocation->height = gtk_widget_get_height (widget);
}

static inline void
mnd_widget_get_allocation_rel (GtkWidget *widget, GtkWidget *base,
                               GtkAllocation *allocation)
{
	graphene_rect_t bounds;

	if (gtk_widget_compute_bounds (widget, base, &bounds))
	{
		allocation->x      = (int) bounds.origin.x;
		allocation->y      = (int) bounds.origin.y;
		allocation->width  = (int) bounds.size.width;
		allocation->height = (int) bounds.size.height;
	}
	else
	{
		mnd_widget_get_allocation (widget, allocation);
	}
}

#define gtk_widget_get_allocation mnd_widget_get_allocation

/* ---- more GTK3 -> GTK4 shims ---- */

/* Window positioning is handled by gtk4-layer-shell on Wayland;
 * gtk_window_move() no longer exists. */
#define gtk_window_move(win, x, y) ((void) 0)
#define GTK_WINDOW_POPUP 0
#define GTK_WINDOW_TOPLEVEL 1

#define gtk_label_set_line_wrap(w, b)      gtk_label_set_wrap (GTK_LABEL (w), (b) ? PANGO_WRAP_WORD : PANGO_WRAP_NONE)
#define gtk_label_set_line_wrap_mode(l, m) gtk_label_set_wrap_mode (GTK_LABEL (l), (m))
#define gtk_button_set_relief(b, r)        ((void) 0)
#define GTK_RELIEF_NONE 0
#define GTK_ICON_SIZE_MENU   GTK_ICON_SIZE_NORMAL
#define GTK_ICON_SIZE_BUTTON GTK_ICON_SIZE_NORMAL
#define gtk_image_new_from_icon_name(n, s) gtk_image_new_from_icon_name (n)
#define gtk_button_new_from_icon_name(n, s) gtk_button_new_from_icon_name (n)
#define gtk_widget_queue_draw_area(w, x, y, ww, hh) gtk_widget_queue_draw (w)
#define gtk_container_set_border_width(c, w) ((void) 0)

/* GTK4 removed the GtkWidget "draw" signal.  GtkDrawingArea is the
 * only stock widget with a cairo draw hook; bridge legacy
 * (widget, cairo_t *, data) paint callbacks through
 * gtk_drawing_area_set_draw_func(). */
typedef struct
{
	GtkWidget *widget;
	GCallback  callback;
	gpointer   data;
} MndDrawHook;

static inline void
mnd_draw_area_draw (GtkDrawingArea *area,
		    cairo_t        *cr,
		    int             width,
		    int             height,
		    gpointer        user_data)
{
	MndDrawHook *hook = user_data;

	(void) area;
	(void) width;
	(void) height;

	((gboolean (*) (GtkWidget *, cairo_t *, gpointer)) hook->callback)
		(hook->widget, cr, hook->data);
}

static inline void
mnd_theme_connect_draw (GtkWidget *widget, GCallback callback, gpointer data)
{
	MndDrawHook *hook;

	if (!GTK_IS_DRAWING_AREA (widget))
	{
		g_warning_once ("mnd-theme-compat: cannot bridge 'draw' on non-GtkDrawingArea %p",
				widget);
		return;
	}

	hook = g_new0 (MndDrawHook, 1);
	hook->widget = widget;
	hook->callback = callback;
	hook->data = data;

	gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (widget),
					mnd_draw_area_draw, hook, g_free);
}

#define g_signal_connect_draw mnd_theme_connect_draw


/* GtkStyleContext state handling has no GTK4 replacement; the calls
 * are still needed for custom drawing, so wrap the deprecated APIs
 * once here instead of at every call site. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
static inline GtkStyleContext *
mnd_widget_get_style_context (GtkWidget *widget)
{
    return gtk_widget_get_style_context (widget);
}

static inline void
mnd_style_context_save (GtkStyleContext *context)
{
    gtk_style_context_save (context);
}

static inline void
mnd_style_context_restore (GtkStyleContext *context)
{
    gtk_style_context_restore (context);
}

static inline void
mnd_style_context_set_state (GtkStyleContext *context,
                                   GtkStateFlags    flags)
{
    gtk_style_context_set_state (context, flags);
}
#pragma GCC diagnostic pop
#define gtk_widget_get_style_context mnd_widget_get_style_context
#define gtk_style_context_save mnd_style_context_save
#define gtk_style_context_restore mnd_style_context_restore
#define gtk_style_context_set_state mnd_style_context_set_state

#define gtk_widget_shape_combine_region(w, r) ((void) 0)
#define gtk_widget_set_app_paintable(w, b)    ((void) 0)
#define gtk_style_context_get_color(c, s, col) gtk_style_context_get_color (c, col)

#endif /* MND_THEME_COMPAT_H */
