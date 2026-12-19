/*
 * nexaris-thumbnail.h: Utilities for handling thumbnails
 *
 * Copyright (C) 2002 Red Hat, Inc.
 *
 * This file is part of the nexaris  Library.
 *
 * The nexaris  Library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * The nexaris  Library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with the nexaris  Library; see the file COPYING.LIB.  If not,
 * write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA  02110-1301, USA.
 *
 * Author: Alexander Larsson <alexl@redhat.com>
 */

#ifndef Nexaris_DESKTOP_THUMBNAIL_H
#define Nexaris_DESKTOP_THUMBNAIL_H

#ifndef Nexaris_DESKTOP_USE_UNSTABLE_API
#error    NexarisDesktopThumbnail is unstable API. You must define Nexaris_DESKTOP_USE_UNSTABLE_API before including nexaris-desktop-thumbnail.h
#endif

#include <glib.h>
#include <glib-object.h>
#include <time.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

G_BEGIN_DECLS

typedef enum {
  Nexaris_DESKTOP_THUMBNAIL_SIZE_NORMAL,
  Nexaris_DESKTOP_THUMBNAIL_SIZE_LARGE
} NexarisDesktopThumbnailSize;

#define Nexaris_DESKTOP_TYPE_THUMBNAIL_FACTORY    (nexaris_desktop_thumbnail_factory_get_type ())
#define Nexaris_DESKTOP_THUMBNAIL_FACTORY(obj)    (G_TYPE_CHECK_INSTANCE_CAST ((obj), Nexaris_DESKTOP_TYPE_THUMBNAIL_FACTORY, NexarisDesktopThumbnailFactory))
#define Nexaris_DESKTOP_THUMBNAIL_FACTORY_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), Nexaris_DESKTOP_TYPE_THUMBNAIL_FACTORY, NexarisDesktopThumbnailFactoryClass))
#define Nexaris_DESKTOP_IS_THUMBNAIL_FACTORY(obj)    (G_TYPE_INSTANCE_CHECK_TYPE ((obj), Nexaris_DESKTOP_TYPE_THUMBNAIL_FACTORY))
#define Nexaris_DESKTOP_IS_THUMBNAIL_FACTORY_CLASS(klass)    (G_TYPE_CLASS_CHECK_CLASS_TYPE ((klass), Nexaris_DESKTOP_TYPE_THUMBNAIL_FACTORY))

typedef struct _NexarisDesktopThumbnailFactory        NexarisDesktopThumbnailFactory;
typedef struct _NexarisDesktopThumbnailFactoryClass   NexarisDesktopThumbnailFactoryClass;
typedef struct _NexarisDesktopThumbnailFactoryPrivate NexarisDesktopThumbnailFactoryPrivate;

struct _NexarisDesktopThumbnailFactory {
    GObject parent;

    NexarisDesktopThumbnailFactoryPrivate *priv;
};

struct _NexarisDesktopThumbnailFactoryClass {
    GObjectClass parent;
};

GType      nexaris_desktop_thumbnail_factory_get_type (void);
NexarisDesktopThumbnailFactory *nexaris_desktop_thumbnail_factory_new      (NexarisDesktopThumbnailSize     size);

char *     nexaris_desktop_thumbnail_factory_lookup   (NexarisDesktopThumbnailFactory *factory,
                                                    const char                  *uri,
                                                    time_t                       mtime);

gboolean   nexaris_desktop_thumbnail_factory_has_valid_failed_thumbnail (NexarisDesktopThumbnailFactory *factory,
                                                                      const char                  *uri,
                                                                      time_t                       mtime);
gboolean   nexaris_desktop_thumbnail_factory_can_thumbnail (NexarisDesktopThumbnailFactory *factory,
                                                         const char                  *uri,
                                                         const char                  *mime_type,
                                                         time_t                       mtime);
GdkPixbuf *  nexaris_desktop_thumbnail_factory_generate_thumbnail (NexarisDesktopThumbnailFactory *factory,
                                                                const char                  *uri,
                                                                const char                  *mime_type);
void       nexaris_desktop_thumbnail_factory_save_thumbnail (NexarisDesktopThumbnailFactory *factory,
                                                          GdkPixbuf                   *thumbnail,
                                                          const char                  *uri,
                                                          time_t                       original_mtime);
void       nexaris_desktop_thumbnail_factory_create_failed_thumbnail (NexarisDesktopThumbnailFactory *factory,
                                                                   const char                  *uri,
                                                                   time_t                       mtime);

/* Thumbnailing utils: */
gboolean   nexaris_desktop_thumbnail_has_uri           (GdkPixbuf          *pixbuf,
                                                     const char         *uri);
gboolean   nexaris_desktop_thumbnail_is_valid          (GdkPixbuf          *pixbuf,
                                                     const char         *uri,
                                                     time_t              mtime);
char *     nexaris_desktop_thumbnail_path_for_uri      (const char         *uri,
                                                     NexarisDesktopThumbnailSize  size);

G_END_DECLS

#endif /* Nexaris_DESKTOP_THUMBNAIL_H */
