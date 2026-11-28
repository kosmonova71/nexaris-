/* mate-panel-compat.h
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
 * no replacement; mate-panel still supports running on X11, so the
 * underlying calls are still required there.
 */
#if defined(GDK_WINDOWING_X11)
#include <gdk/x11/gdkx.h>

static inline Display *
panel_x11_display_get_xdisplay (GdkDisplay *display)
{
  return gdk_x11_display_get_xdisplay (display);
}

static inline Window
panel_x11_surface_get_xid (GdkSurface *surface)
{
  return gdk_x11_surface_get_xid (surface);
}

static inline Window
panel_x11_display_get_xrootwindow (GdkDisplay *display)
{
  return gdk_x11_display_get_xrootwindow (display);
}

static inline Screen *
panel_x11_display_get_xscreen (GdkDisplay *display)
{
  return gdk_x11_display_get_xscreen (display);
}

static inline guint32
panel_x11_display_get_user_time (GdkDisplay *display)
{
  return gdk_x11_display_get_user_time (display);
}

static inline GdkX11Screen *
panel_x11_display_get_screen (GdkDisplay *display)
{
  return gdk_x11_display_get_screen (display);
}

static inline int
panel_x11_screen_get_screen_number (GdkX11Screen *screen)
{
  return gdk_x11_screen_get_screen_number (screen);
}

static inline gboolean
panel_x11_screen_supports_net_wm_hint (GdkX11Screen *screen,
                                       const char   *hint)
{
  return gdk_x11_screen_supports_net_wm_hint (screen, hint);
}

static inline GdkMonitor *
panel_x11_display_get_primary_monitor (GdkDisplay *display)
{
  return gdk_x11_display_get_primary_monitor (display);
}

static inline void
panel_x11_display_error_trap_push (GdkDisplay *display)
{
  gdk_x11_display_error_trap_push (display);
}

static inline void
panel_x11_display_error_trap_pop_ignored (GdkDisplay *display)
{
  gdk_x11_display_error_trap_pop_ignored (display);
}

static inline void
panel_x11_set_sm_client_id (const char *sm_client_id)
{
  gdk_x11_set_sm_client_id (sm_client_id);
}

static inline void
panel_x11_surface_set_user_time (GdkSurface *surface,
                                 guint32     timestamp)
{
  gdk_x11_surface_set_user_time (surface, timestamp);
}

static inline void
panel_x11_surface_set_skip_taskbar_hint (GdkSurface *surface,
                                         gboolean    skip_taskbar_hint)
{
  gdk_x11_surface_set_skip_taskbar_hint (surface, skip_taskbar_hint);
}

#endif /* GDK_WINDOWING_X11 */

/* gdk_texture_new_for_pixbuf() and gdk_cairo_set_source_pixbuf() were
 * deprecated in GTK 4.20.  The modern replacement for displaying a
 * GdkPixbuf is a GdkPaintable/GdkTexture produced by one of the
 * gdk_texture_new_from_*() loaders; for code that already holds a
 * GdkPixbuf there is no non-deprecated conversion yet.
 */
static inline GdkTexture *
panel_gdk_texture_new_for_pixbuf (GdkPixbuf *pixbuf)
{
  return gdk_texture_new_for_pixbuf (pixbuf);
}

static inline void
panel_gdk_cairo_set_source_pixbuf (cairo_t         *cr,
                                   const GdkPixbuf *pixbuf,
                                   double           pixbuf_x,
                                   double           pixbuf_y)
{
  gdk_cairo_set_source_pixbuf (cr, pixbuf, pixbuf_x, pixbuf_y);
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
