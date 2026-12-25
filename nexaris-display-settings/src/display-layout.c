#include <config.h>

#include <math.h>

#include "display-head.h"
#include "display-layout.h"

gboolean
display_heads_have_size (GArray *heads, int *width, int *height)
{
    guint i;
    int total_w = 0, total_h = 0;
    gboolean have = FALSE;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);
        int hw, hh;

        if (!head->enabled)
            continue;

        display_head_get_logical_size (head, &hw, &hh);
        total_w = MAX (total_w, head->x + hw);
        total_h = MAX (total_h, head->y + hh);
        have = TRUE;
    }

    if (!have)
        return FALSE;

    if (width)
        *width = total_w;
    if (height)
        *height = total_h;
    return TRUE;
}

gboolean
display_heads_get_clone_size (GArray *heads, int *width, int *height)
{
    guint i;
    int best_w = 0, best_h = 0;
    gboolean have = FALSE;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);
        int hw, hh;

        if (!head->enabled)
            continue;

        display_head_get_logical_size (head, &hw, &hh);

        if (!have || hw * hh < best_w * best_h)
        {
            best_w = hw;
            best_h = hh;
            have = TRUE;
        }
    }

    if (!have)
        return FALSE;

    if (width)
        *width = best_w;
    if (height)
        *height = best_h;
    return TRUE;
}

void
display_heads_mirror (GArray *heads, int width, int height)
{
    guint i;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);

        if (!head->enabled)
            continue;

        head->x = 0;
        head->y = 0;
        head->width = width;
        head->height = height;
        head->transform = 0;
        head->scale = 1.0;
    }
}

void
display_heads_unmirror (GArray *heads)
{
    int frame_x, frame_y, frame_width, frame_height;
    int x = 0;
    guint i;

    if (!display_heads_get_frame (heads, &frame_x, &frame_y, &frame_width, &frame_height))
        return;

    x = frame_x + frame_width;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);

        if (!head->enabled)
            continue;

        head->x = x;
        head->y = frame_y;
        x += 100;
    }
}

void
display_layout_tidy (GArray *heads, OutputHead *exclude)
{
    int frame_x, frame_y, frame_width, frame_height;
    int x, y;
    guint i;

    if (!display_heads_get_frame (heads, &frame_x, &frame_y, &frame_width, &frame_height))
        return;

    x = frame_x;
    y = frame_y;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);

        if (head == exclude || !head->enabled)
            continue;

        head->x = x;
        head->y = y;
        x += 100;
    }
}

void
display_layout_move (GArray *heads, OutputHead *head, int x, int y, int snap)
{
    (void) heads;

    head->x = x;
    head->y = y;
}

void
display_layout_resized (GArray *heads, OutputHead *head, int old_width, int old_height)
{
    (void) heads;
    (void) old_width;
    (void) old_height;
}

void
display_layout_normalize (GArray *heads)
{
    guint i;
    gboolean primary_set = FALSE;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);

        if (head->enabled && head->primary)
            primary_set = TRUE;
    }

    if (!primary_set)
    {
        for (i = 0; i < heads->len; i++)
        {
            OutputHead *head = &g_array_index (heads, OutputHead, i);

            if (head->enabled)
            {
                head->primary = TRUE;
                break;
            }
        }
    }
}
