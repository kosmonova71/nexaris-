#include <config.h>

#include <math.h>
#include <string.h>

#include "display-head.h"

static void
output_head_free (OutputHead *head)
{
    g_clear_pointer (&head->name, g_free);
    g_clear_pointer (&head->description, g_free);
    g_clear_pointer (&head->mirror_of, g_free);
    g_array_free (head->modes, TRUE);
    memset (head, 0, sizeof (*head));
}

void
display_heads_free (GArray *heads)
{
    guint i;

    if (heads == NULL)
        return;

    for (i = 0; i < heads->len; i++)
        output_head_free (&g_array_index (heads, OutputHead, i));
    g_array_free (heads, TRUE);
}

GArray *
display_heads_copy (GArray *heads)
{
    GArray *copy;
    guint i;

    copy = g_array_new (FALSE, FALSE, sizeof (OutputHead));

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *src = &g_array_index (heads, OutputHead, i);
        OutputHead *dst;

        g_array_append_val (copy, *src);
        dst = &g_array_index (copy, OutputHead, copy->len - 1);

        dst->name = g_strdup (src->name ? src->name : "");
        dst->description = g_strdup (src->description ? src->description : "");
        dst->mirror_of = src->mirror_of ? g_strdup (src->mirror_of) : NULL;
        dst->modes = g_array_new (FALSE, FALSE, sizeof (Mode));
        g_array_append_vals (dst->modes, src->modes->data, src->modes->len);
    }

    return copy;
}

static Mode *
find_mode (OutputHead *head, int width, int height, int rate)
{
    guint i;

    for (i = 0; i < head->modes->len; i++)
    {
        Mode *m = &g_array_index (head->modes, Mode, i);

        if (m->width == width && m->height == height && m->rate == rate)
            return m;
    }

    return NULL;
}

void
display_head_get_preferred_size (OutputHead *head, int *width, int *height)
{
    guint i;

    if (width)
        *width = 0;
    if (height)
        *height = 0;

    for (i = 0; i < head->modes->len; i++)
    {
        Mode *m = &g_array_index (head->modes, Mode, i);

        if (m->preferred)
        {
            if (width)
                *width = m->width;
            if (height)
                *height = m->height;
            return;
        }
    }

    if (head->modes->len > 0)
    {
        Mode *m = &g_array_index (head->modes, Mode, 0);

        if (width)
            *width = m->width;
        if (height)
            *height = m->height;
    }
}

gboolean
display_head_has_mode (OutputHead *head, int width, int height, int rate)
{
    return find_mode (head, width, height, rate) != NULL;
}

void
display_head_get_size (OutputHead *head, int *width, int *height)
{
    if (width)
        *width = head->width > 0 ? head->width : 0;
    if (height)
        *height = head->height > 0 ? head->height : 0;
}

void
display_head_get_logical_size (OutputHead *head, int *width, int *height)
{
    int w, h;

    display_head_get_size (head, &w, &h);

    if (head->transform == 1 || head->transform == 3)
    {
        int tmp = w;
        w = h;
        h = tmp;
    }

    if (width)
        *width = (int) round ((double) w / head->scale);
    if (height)
        *height = (int) round ((double) h / head->scale);
}

gboolean
display_heads_get_frame (GArray *heads, int *x, int *y, int *width, int *height)
{
    guint i;
    gboolean have = FALSE;
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);
        int hw, hh;

        if (!head->enabled)
            continue;

        display_head_get_logical_size (head, &hw, &hh);

        if (!have)
        {
            min_x = head->x;
            min_y = head->y;
            max_x = head->x + hw;
            max_y = head->y + hh;
            have = TRUE;
        }
        else
        {
            if (head->x < min_x)
                min_x = head->x;
            if (head->y < min_y)
                min_y = head->y;
            if (head->x + hw > max_x)
                max_x = head->x + hw;
            if (head->y + hh > max_y)
                max_y = head->y + hh;
        }
    }

    if (!have)
        return FALSE;

    *x = min_x;
    *y = min_y;
    *width = max_x - min_x;
    *height = max_y - min_y;
    return TRUE;
}

void
display_heads_place_disabled (GArray *heads)
{
    int frame_x, frame_y, frame_width, frame_height;
    int rightmost = 0;
    guint i;

    if (!display_heads_get_frame (heads, &frame_x, &frame_y, &frame_width, &frame_height))
        return;

    rightmost = frame_x + frame_width;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);

        if (head->enabled)
            continue;

        head->x = rightmost;
        head->y = frame_y;
        rightmost += 100;
    }
}

void
display_heads_place_turned_on (GArray *heads, OutputHead *head)
{
    int frame_x, frame_y, frame_width, frame_height;
    int rightmost = 0;
    guint i;

    if (!display_heads_get_frame (heads, &frame_x, &frame_y, &frame_width, &frame_height))
        return;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *other = &g_array_index (heads, OutputHead, i);

        if (!other->enabled || other == head)
            continue;

        int w, h;
        display_head_get_logical_size (other, &w, &h);
        if (other->x + w > rightmost)
            rightmost = other->x + w;
    }

    head->x = rightmost;
    head->y = frame_y;
}
