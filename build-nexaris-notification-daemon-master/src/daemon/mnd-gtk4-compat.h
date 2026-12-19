/* GTK4 compatibility helpers for nexaris-notification-daemon */
#ifndef MND_GTK4_COMPAT_H
#define MND_GTK4_COMPAT_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

/* Load an icon by name or GIcon into a GdkPixbuf for theme use.
 * GTK4 icon loading returns GdkPaintable; this rasterizes it. */
GdkPixbuf *mnd_icon_load_pixbuf (GIcon      *gicon,
                                 const char *icon_name,
                                 int         size);

G_END_DECLS

#endif /* MND_GTK4_COMPAT_H */
