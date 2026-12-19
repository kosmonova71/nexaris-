/* GTK4 compatibility helpers for nexaris-notification-daemon */
#include "config.h"
#include "mnd-gtk4-compat.h"

#include <gdk/gdk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

static GdkPixbuf *
paintable_to_pixbuf (GdkPaintable *paintable)
{
	GdkPaintable *image;
	GBytes       *bytes;
	GdkPixbuf    *pixbuf = NULL;
	int           width, height;

	image = gdk_paintable_get_current_image (paintable);
	if (image == NULL)
		return NULL;

	if (GDK_IS_TEXTURE (image))
	{
		GdkTexture *texture = GDK_TEXTURE (image);

		width = gdk_texture_get_width (texture);
		height = gdk_texture_get_height (texture);
		bytes = gdk_texture_save_to_png_bytes (texture);
		if (bytes != NULL)
			pixbuf = gdk_pixbuf_new_from_bytes (bytes, GDK_COLORSPACE_RGB,
							   TRUE, 8, width, height,
							   width * 4);
	}

	return pixbuf;
}

GdkPixbuf *
mnd_icon_load_pixbuf (GIcon      *gicon,
                      const char *icon_name,
                      int         size)
{
	GtkIconTheme    *theme;
	GtkIconPaintable *paintable;
	GdkPaintable    *base;
	GdkPixbuf       *pixbuf = NULL;

	theme = gtk_icon_theme_get_for_display (gdk_display_get_default ());

	if (gicon != NULL)
	{
		paintable = gtk_icon_theme_lookup_by_gicon (theme, gicon, size, 1,
							    GTK_TEXT_DIR_LTR,
							    GTK_ICON_LOOKUP_PRELOAD);
	}
	else if (icon_name != NULL)
	{
		paintable = gtk_icon_theme_lookup_icon (theme, icon_name, NULL,
							size, 1, GTK_TEXT_DIR_LTR,
							GTK_ICON_LOOKUP_PRELOAD);
	}
	else
	{
		return NULL;
	}

	if (paintable != NULL)
	{
		base = gdk_paintable_get_current_image (GDK_PAINTABLE (paintable));
		if (base != NULL)
			pixbuf = paintable_to_pixbuf (base);
		g_object_unref (paintable);
	}

	return pixbuf;
}
