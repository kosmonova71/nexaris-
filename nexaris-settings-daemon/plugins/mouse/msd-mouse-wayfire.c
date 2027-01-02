/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2026 Nexaris Developers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include "config.h"

#include "msd-mouse-wayfire.h"
#include "../common/msd-wayfire-ipc.h"

#define KEY_LEFT_HANDED                  "left-handed"
#define KEY_MOTION_ACCELERATION           "motion-acceleration"
#define KEY_ACCEL_PROFILE                 "accel-profile"
#define KEY_MIDDLE_BUTTON_EMULATION       "middle-button-enabled"
#define KEY_MOUSE_NATURAL_SCROLL          "natural-scroll"
#define KEY_TOUCHPAD_DISABLE_W_TYPING     "disable-while-typing"
#define KEY_TOUCHPAD_TWO_FINGER_CLICK     "two-finger-click"
#define KEY_TOUCHPAD_THREE_FINGER_CLICK   "three-finger-click"
#define KEY_TOUCHPAD_NATURAL_SCROLL       "natural-scroll"
#define KEY_TOUCHPAD_TAP_TO_CLICK         "tap-to-click"
#define KEY_VERT_EDGE_SCROLL              "vertical-edge-scrolling"
#define KEY_HORIZ_EDGE_SCROLL             "horizontal-edge-scrolling"
#define KEY_VERT_TWO_FINGER_SCROLL        "vertical-two-finger-scrolling"
#define KEY_HORIZ_TWO_FINGER_SCROLL       "horizontal-two-finger-scrolling"

enum {
        TOUCHPAD_HANDEDNESS_RIGHT,
        TOUCHPAD_HANDEDNESS_LEFT,
        TOUCHPAD_HANDEDNESS_MOUSE
};

enum {
        ACCEL_PROFILE_DEFAULT,
        ACCEL_PROFILE_ADAPTIVE,
        ACCEL_PROFILE_FLAT
};

static gfloat
nexaris_accel_to_wayfire (gdouble motion_acceleration)
{
        if (motion_acceleration == -1.0)
                return 0.0f;
        return (gfloat) ((motion_acceleration - 1.0) * 2.0 / 9.0 - 1);
}

static const gchar *
accel_profile_to_wayfire (gint profile)
{
        switch (profile) {
        case ACCEL_PROFILE_ADAPTIVE:
                return "adaptive";
        case ACCEL_PROFILE_FLAT:
                return "flat";
        case ACCEL_PROFILE_DEFAULT:
        default:
                return "default";
        }
}

void
msd_mouse_wayfire_apply_settings (GSettings *mouse,
                                  GSettings *touchpad)
{
        GString *opts;
        gboolean mouse_lh, tp_lh;
        gint tp_handedness, tp_two_fg, tp_three_fg;
        gint tp_v_edge, tp_h_edge, tp_v_2fg, tp_h_2fg;
        const char *scroll_method, *click_method;
        gchar *cursor_theme;

        if (mouse == NULL || touchpad == NULL)
                return;

        opts = g_string_new ("{");

        /* Wayfire exposes one left-handed option for all libinput devices. */
        mouse_lh = g_settings_get_boolean (mouse, KEY_LEFT_HANDED);
        tp_handedness = g_settings_get_enum (touchpad, KEY_LEFT_HANDED);
        tp_lh = (tp_handedness == TOUCHPAD_HANDEDNESS_LEFT) ||
                (tp_handedness == TOUCHPAD_HANDEDNESS_MOUSE && mouse_lh);

        g_string_append_printf (opts, "\"input/left_handed_mode\":\"%s\",",
                                (mouse_lh || tp_lh) ? "true" : "false");
        g_string_append_printf (opts, "\"input/middle_emulation\":\"%s\",",
                                g_settings_get_boolean (mouse, KEY_MIDDLE_BUTTON_EMULATION) ? "true" : "false");
        g_string_append_printf (opts, "\"input/mouse_natural_scroll\":\"%s\",",
                                g_settings_get_boolean (mouse, KEY_MOUSE_NATURAL_SCROLL) ? "true" : "false");
        g_string_append_printf (opts, "\"input/natural_scroll\":\"%s\",",
                                g_settings_get_boolean (touchpad, KEY_TOUCHPAD_NATURAL_SCROLL) ? "true" : "false");

        g_string_append_printf (opts, "\"input/mouse_cursor_speed\":\"%.3f\",",
                                nexaris_accel_to_wayfire (g_settings_get_double (mouse, KEY_MOTION_ACCELERATION)));
        g_string_append_printf (opts, "\"input/touchpad_cursor_speed\":\"%.3f\",",
                                nexaris_accel_to_wayfire (g_settings_get_double (touchpad, KEY_MOTION_ACCELERATION)));
        g_string_append_printf (opts, "\"input/mouse_accel_profile\":\"%s\",",
                                accel_profile_to_wayfire (g_settings_get_enum (mouse, KEY_ACCEL_PROFILE)));
        g_string_append_printf (opts, "\"input/touchpad_accel_profile\":\"%s\",",
                                accel_profile_to_wayfire (g_settings_get_enum (touchpad, KEY_ACCEL_PROFILE)));

        g_string_append_printf (opts, "\"input/disable_touchpad_while_typing\":\"%s\",",
                                g_settings_get_boolean (touchpad, KEY_TOUCHPAD_DISABLE_W_TYPING) ? "true" : "false");
        g_string_append_printf (opts, "\"input/tap_to_click\":\"%s\",",
                                g_settings_get_boolean (touchpad, KEY_TOUCHPAD_TAP_TO_CLICK) ? "true" : "false");

        cursor_theme = g_settings_get_string (mouse, "cursor-theme");
        {
                gchar *escaped_theme =
                        msd_wayfire_json_escape (cursor_theme[0] != '\0' ?
                                                 cursor_theme : "default");
                g_string_append_printf (opts, "\"input/cursor_theme\":%s,",
                                        escaped_theme);
                g_free (escaped_theme);
        }
        g_free (cursor_theme);

        g_string_append_printf (opts, "\"input/cursor_size\":\"%d\",",
                                g_settings_get_int (mouse, "cursor-size"));

        tp_v_2fg = g_settings_get_boolean (touchpad, KEY_VERT_TWO_FINGER_SCROLL);
        tp_h_2fg = g_settings_get_boolean (touchpad, KEY_HORIZ_TWO_FINGER_SCROLL);
        tp_v_edge = g_settings_get_boolean (touchpad, KEY_VERT_EDGE_SCROLL);
        tp_h_edge = g_settings_get_boolean (touchpad, KEY_HORIZ_EDGE_SCROLL);

        /* Wayfire selects one scroll method; prefer two-finger scrolling. */
        if (tp_v_2fg || tp_h_2fg)
                scroll_method = "two-finger";
        else if (tp_v_edge || tp_h_edge)
                scroll_method = "edge";
        else
                scroll_method = "none";

        g_string_append_printf (opts, "\"input/scroll_method\":\"%s\",",
                                scroll_method);

        /* Wayfire only distinguishes clickfinger from the default method. */
        tp_two_fg = g_settings_get_int (touchpad, KEY_TOUCHPAD_TWO_FINGER_CLICK);
        tp_three_fg = g_settings_get_int (touchpad, KEY_TOUCHPAD_THREE_FINGER_CLICK);
        click_method = (tp_two_fg > 0 || tp_three_fg > 0) ? "clickfinger" : "default";

        g_string_append_printf (opts, "\"input/click_method\":\"%s\"",
                                click_method);
        g_string_append_c (opts, '}');

        if (!msd_wayfire_set_config_options (opts->str))
                g_debug ("mouse: failed to push settings to wayfire IPC");

        g_string_free (opts, TRUE);
}
