/* nexaris-panel-compat.h
 *
 * Compatibility wrappers for GTK/GDK APIs that are deprecated in recent
 * GTK 4.x releases but have no drop-in replacement, either because the
 * X11 backend accessors have no successor yet (deprecated in GTK 4.18)
 * or because the blessed replacement is a substantially different API
 * that does not fit a mechanical port.
 *
 * Do not add new uses of these wrappers; prefer the modern APIs
 * documented in each wrapper's comment.
 */

#pragma once

#include <gtk/gtk.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

/* gdk_x11_* display/surface accessors were deprecated in GTK 4.18 with
 * no replacement; nexaris-panel still supports running on X11, so the
 * underlying calls are still required there.
 */
#if defined(GDK_WINDOWING_X11)
#include <gdk/x11/gdkx.h>
#else
/* Fallback for builds without X11 backend */
#ifndef GDK_IS_X11_DISPLAY
#define GDK_IS_X11_DISPLAY(object)  (!G_TYPE_CHECK_INSTANCE_TYPE ((object), GDK_TYPE_WAYLAND_DISPLAY))
#endif
#endif

/* gdk_texture_new_for_pixbuf() and gdk_cairo_set_source_pixbuf() were
 * deprecated in GTK 4.20.  Convert pixbufs manually: memory textures
 * for paintables, premultiplied ARGB32 image surfaces for cairo.
 */
static inline cairo_surface_t *
panel_pixbuf_to_cairo_surface (const GdkPixbuf *pixbuf)
{
  cairo_surface_t *surface;
  const guchar *src;
  guchar *dst;
  int sw, sh, src_stride, dst_stride, row, col;
  gboolean has_alpha;

  if (pixbuf == NULL)
    return NULL;
  sw = gdk_pixbuf_get_width (pixbuf);
  sh = gdk_pixbuf_get_height (pixbuf);
  if (sw <= 0 || sh <= 0)
    return NULL;
  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, sw, sh);
  dst = cairo_image_surface_get_data (surface);
  dst_stride = cairo_image_surface_get_stride (surface);
  src = gdk_pixbuf_get_pixels (pixbuf);
  src_stride = gdk_pixbuf_get_rowstride (pixbuf);
  has_alpha = gdk_pixbuf_get_has_alpha (pixbuf);
  for (row = 0; row < sh; row++)
    {
      const guchar *sp = src + row * src_stride;
      guint32 *dp = (guint32 *) (dst + row * dst_stride);
      for (col = 0; col < sw; col++)
        {
          const guchar *px = sp + col * gdk_pixbuf_get_n_channels (pixbuf);
          guint a = has_alpha ? px[3] : 255;
          dp[col] = (a << 24) | (((guint) px[0] * a / 255) << 16) |
                    (((guint) px[1] * a / 255) << 8) | ((guint) px[2] * a / 255);
        }
    }
  cairo_surface_mark_dirty (surface);
  return surface;
}
static inline GdkTexture *
panel_gdk_texture_new_for_pixbuf (GdkPixbuf *pixbuf)
{
  GBytes *bytes;
  GdkTexture *texture;
  gsize size;

  if (pixbuf == NULL)
    return NULL;

  size = (gsize) gdk_pixbuf_get_rowstride (pixbuf) *
         gdk_pixbuf_get_height (pixbuf);
  bytes = g_bytes_new (gdk_pixbuf_get_pixels (pixbuf), size);
  texture = gdk_memory_texture_new (gdk_pixbuf_get_width (pixbuf),
                                    gdk_pixbuf_get_height (pixbuf),
                                    gdk_pixbuf_get_has_alpha (pixbuf) ? GDK_MEMORY_R8G8B8A8
                                                                      : GDK_MEMORY_R8G8B8,
                                    bytes,
                                    gdk_pixbuf_get_rowstride (pixbuf));
  g_bytes_unref (bytes);
  return texture;
}

static inline void
panel_gdk_cairo_set_source_pixbuf (cairo_t         *cr,
                                   const GdkPixbuf *pixbuf,
                                   double           pixbuf_x,
                                   double           pixbuf_y)
{
  cairo_surface_t *surface = panel_pixbuf_to_cairo_surface (pixbuf);

  cairo_set_source_surface (cr, surface, pixbuf_x, pixbuf_y);
  cairo_surface_destroy (surface);
}

static inline void
panel_image_set_from_pixbuf (GtkImage    *image,
                             GdkPixbuf   *pixbuf)
{
  if (pixbuf == NULL)
    {
      gtk_image_set_from_paintable (image, NULL);
      return;
    }

  {
    GdkTexture *texture = panel_gdk_texture_new_for_pixbuf (pixbuf);
    gtk_image_set_from_paintable (image, GDK_PAINTABLE (texture));
    g_object_unref (texture);
  }
}

/* gdk_surface_create_similar_surface() was deprecated in GTK 4.12 and
 * has no replacement; still needed for the X11 icon snapshot path.
 */
static inline cairo_surface_t *
panel_gdk_surface_create_similar_surface (GdkSurface    *surface,
                                          cairo_content_t content,
                                          int            width,
                                          int            height)
{
  return gdk_surface_create_similar_surface (surface, content, width, height);
}

/* GtkStyleContext accessors that have no GTK4 replacement.  CSS class
 * manipulation should use gtk_widget_add_css_class() and friends, and
 * providers should use gtk_style_context_add_provider_for_display();
 * the functions below only cover what is still needed for custom
 * drawing and style queries.
 */
#include <gtk/gtk.h>

static inline GtkStyleContext *
panel_widget_get_style_context (GtkWidget *widget)
{
  return gtk_widget_get_style_context (widget);
}

static inline void
panel_style_context_get_padding (GtkStyleContext *context,
                                 GtkBorder        *padding)
{
  gtk_style_context_get_padding (context, padding);
}

static inline void
panel_style_context_get_color (GtkStyleContext *context,
                               GdkRGBA         *color)
{
  gtk_style_context_get_color (context, color);
}

static inline void
panel_style_context_save (GtkStyleContext *context)
{
  gtk_style_context_save (context);
}

static inline void
panel_style_context_restore (GtkStyleContext *context)
{
  gtk_style_context_restore (context);
}

static inline void
panel_style_context_set_state (GtkStyleContext *context,
                               GtkStateFlags    flags)
{
  gtk_style_context_set_state (context, flags);
}

static inline GtkStateFlags
panel_style_context_get_state (GtkStyleContext *context)
{
  return gtk_style_context_get_state (context);
}

static inline void
panel_gtk_render_handle (GtkStyleContext *context,
                         cairo_t         *cr,
                         double           x,
                         double           y,
                         double           width,
                         double           height)
{
  gtk_render_handle (context, cr, x, y, width, height);
}

#pragma GCC diagnostic pop
