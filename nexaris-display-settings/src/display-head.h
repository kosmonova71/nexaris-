#ifndef DISPLAY_HEAD_H
#define DISPLAY_HEAD_H

#include <glib.h>

G_BEGIN_DECLS

typedef struct
{
    int       width;
    int       height;
    int       rate;
    gboolean  preferred;
} Mode;

typedef struct
{
    char             *name;
    char             *description;
    gboolean          enabled;
    int               x;
    int               y;
    int               transform;
    double            scale;
    int               adaptive_sync_supported;
    gboolean          adaptive_sync;
    int               width;
    int               height;
    int               rate;
    gboolean          preferred;
    GArray           *modes;
    gboolean          internal;
    gboolean          primary;
    char             *mirror_of;
} OutputHead;

void     display_heads_free              (GArray     *heads);
GArray  *display_heads_copy              (GArray     *heads);
void     display_head_get_preferred_size (OutputHead *head,
                                           int        *width,
                                           int        *height);
gboolean display_head_has_mode           (OutputHead *head,
                                           int         width,
                                           int         height,
                                           int         rate);
void     display_head_get_size           (OutputHead *head,
                                           int        *width,
                                           int        *height);
void     display_head_get_logical_size   (OutputHead *head,
                                           int        *width,
                                           int        *height);
gboolean display_heads_get_frame         (GArray     *heads,
                                           int        *x,
                                           int        *y,
                                           int        *width,
                                           int        *height);
void     display_heads_place_disabled    (GArray     *heads);
void     display_heads_place_turned_on   (GArray     *heads,
                                           OutputHead *head);

G_END_DECLS

#endif
