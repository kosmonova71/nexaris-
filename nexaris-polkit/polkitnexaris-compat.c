/*
 * polkitnexaris-compat.c
 *
 * GTK4 helpers used by the nexariscc-compat-style shim header
 * (polkitnexaris-gtk4-compat.h).  Provides gtk_icon_theme_load_icon()
 * replacement: GTK4 removed the pixbuf-returning icon theme API, so
 * icons are looked up as GtkIconPaintable and rasterized through the
 * Cairo GSK renderer.
 */

#include "config.h"

#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <graphene.h>

static GskRenderer *polkitnexaris_renderer = NULL;

static GskRenderer *
polkitnexaris_get_renderer (void)
{
  if (polkitnexaris_renderer == NULL)
    {
      GError *error = NULL;

      polkitnexaris_renderer = gsk_cairo_renderer_new ();
      if (!gsk_renderer_realize_for_display (polkitnexaris_renderer,
                                             gdk_display_get_default (),
                                             &error))
        {
          g_warning ("polkitnexaris: failed to realize GSK renderer: %s",
                     error != NULL ? error->message : "unknown error");
          g_clear_error (&error);
        }
    }

  return polkitnexaris_renderer;
}

/* Convert a downloaded GdkTexture to a GdkPixbuf.  The Cairo renderer
 * produces premultiplied BGRA on little-endian hosts; swap to RGBA and
 * unpremultiply. */
static void
polkitnexaris_texture_pixels_to_pixbuf (GdkTexture *texture,
                                     guchar     *data,
                                     int         width,
                                     int         height,
                                     gsize       stride)
{
  GdkMemoryFormat format;
  gboolean premultiplied, bgra;
  int x, y;

  format = gdk_texture_get_format (texture);
  premultiplied = (format == GDK_MEMORY_B8G8R8A8_PREMULTIPLIED ||
                   format == GDK_MEMORY_A8R8G8B8_PREMULTIPLIED ||
                   format == GDK_MEMORY_R8G8B8A8_PREMULTIPLIED);
  bgra = (format == GDK_MEMORY_B8G8R8A8_PREMULTIPLIED ||
          format == GDK_MEMORY_B8G8R8A8 ||
          format == GDK_MEMORY_A8B8G8R8 ||
          format == GDK_MEMORY_A8B8G8R8_PREMULTIPLIED ||
          format == GDK_MEMORY_X8B8G8R8 ||
          format == GDK_MEMORY_B8G8R8X8);
  /* The Cairo renderer emits B8G8R8A8_PREMULTIPLIED on LE; treat
   * anything unexpected as BGRA premultiplied. */
  if (format == GDK_MEMORY_R8G8B8A8_PREMULTIPLIED ||
      format == GDK_MEMORY_R8G8B8A8)
    bgra = FALSE;

  for (y = 0; y < height; y++)
    {
      guchar *p = data + y * stride;

      for (x = 0; x < width; x++, p += 4)
        {
          guchar c0 = p[0], c1 = p[1], c2 = p[2], a = p[3];
          guchar r, g, b;

          if (bgra)
            {
              b = c0; g = c1; r = c2;
            }
          else
            {
              r = c0; g = c1; b = c2;
            }

          if (premultiplied && a != 0)
            {
              r = (guchar) MIN (255, (r * 255 + a / 2) / a);
              g = (guchar) MIN (255, (g * 255 + a / 2) / a);
              b = (guchar) MIN (255, (b * 255 + a / 2) / a);
            }

          p[0] = r; p[1] = g; p[2] = b; p[3] = a;
        }
    }
}

static GdkPixbuf *
polkitnexaris_texture_to_pixbuf (GdkTexture *texture)
{
  int width, height;
  gsize stride;
  guchar *data;
  GdkPixbuf *pixbuf;

  if (texture == NULL)
    return NULL;

  width = gdk_texture_get_width (texture);
  height = gdk_texture_get_height (texture);
  stride = (gsize) width * 4;

  data = g_malloc (stride * height);
  gdk_texture_download (texture, data, stride);
  polkitnexaris_texture_pixels_to_pixbuf (texture, data, width, height, stride);

  pixbuf = gdk_pixbuf_new_from_data (data,
                                     GDK_COLORSPACE_RGB,
                                     TRUE,
                                     8,
                                     width, height, stride,
                                     (GdkPixbufDestroyNotify) g_free,
                                     NULL);
  return pixbuf;
}

static GdkPixbuf *
polkitnexaris_snapshot_to_pixbuf (GtkSnapshot *snapshot,
                               int          width,
                               int          height)
{
  GskRenderNode *node;
  GskRenderer *renderer;
  graphene_rect_t viewport;
  GdkTexture *texture = NULL;

  node = gtk_snapshot_to_node (snapshot);
  if (node == NULL)
    return NULL;

  renderer = polkitnexaris_get_renderer ();
  graphene_rect_init (&viewport, 0, 0, width, height);
  texture = gsk_renderer_render_texture (renderer, node, &viewport);
  gsk_render_node_unref (node);

  return polkitnexaris_texture_to_pixbuf (texture);
}

static GdkPixbuf *
polkitnexaris_paintable_to_pixbuf (GdkPaintable *paintable,
                                int           width,
                                int           height)
{
  GtkSnapshot *snapshot;
  GdkPixbuf *pixbuf;

  snapshot = gtk_snapshot_new ();
  gdk_paintable_snapshot (paintable, (GdkSnapshot *) snapshot,
                          width, height);
  pixbuf = polkitnexaris_snapshot_to_pixbuf (snapshot, width, height);
  g_object_unref (snapshot);

  return pixbuf;
}

GdkPixbuf *
polkitnexaris_icon_theme_load_icon_pixbuf (GtkIconTheme      *theme,
                                        const char        *icon_name,
                                        int                size,
                                        GtkTextDirection   dir)
{
  GtkIconPaintable *paintable;
  GdkPixbuf *pixbuf = NULL;

  if (theme == NULL)
    return NULL;

  paintable = gtk_icon_theme_lookup_icon (theme,
                                          icon_name,
                                          NULL,
                                          size,
                                          1,
                                          dir,
                                          GTK_ICON_LOOKUP_NONE);
  if (paintable != NULL)
    {
      pixbuf = polkitnexaris_paintable_to_pixbuf (GDK_PAINTABLE (paintable),
                                               size, size);
      g_object_unref (paintable);
    }

  return pixbuf;
}
