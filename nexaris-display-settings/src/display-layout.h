#ifndef DISPLAY_LAYOUT_H
#define DISPLAY_LAYOUT_H

#include "display-head.h"

G_BEGIN_DECLS

gboolean display_heads_have_size         (GArray     *heads,
                                           int        *width,
                                           int        *height);
gboolean display_heads_get_clone_size    (GArray     *heads,
                                           int        *width,
                                           int        *height);
void     display_heads_mirror            (GArray     *heads,
                                           int         width,
                                           int         height);
void     display_heads_unmirror          (GArray     *heads);
void     display_layout_tidy             (GArray     *heads,
                                           OutputHead *exclude);
void     display_layout_move             (GArray     *heads,
                                           OutputHead *head,
                                           int         x,
                                           int         y,
                                           int         snap);
void     display_layout_resized          (GArray     *heads,
                                           OutputHead *head,
                                           int         old_width,
                                           int         old_height);
void     display_layout_normalize        (GArray     *heads);

G_END_DECLS

#endif
