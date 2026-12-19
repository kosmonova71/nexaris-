/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2026 Nexaris Developers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#pragma once

#include <glib.h>

G_BEGIN_DECLS

/* Minimal client for the Wayfire JSON IPC socket (4-byte little-endian
 * length prefix + JSON payload, same framing used by nexaris-panel's
 * panel-force-quit.c and wncklet's xfw-lite shim).  Used to push
 * settings that Wayland compositors own — pointer/keyboard options,
 * keybindings — into the running compositor instead of X11.
 *
 * All functions are safe to call on any session type; they simply
 * fail when no Wayfire socket is present. */

/* Returns TRUE when a usable Wayfire IPC socket can be found. */
gboolean msd_wayfire_ipc_available (void);

/* Perform a synchronous IPC call.  @method is the method name
 * (e.g. "wayfire/set-config-options"), @data_json is a JSON object
 * string for the "data" member (use "{}" when empty).  Returns the
 * raw JSON response payload, or NULL on transport failure. */
gchar   *msd_wayfire_ipc_call (const gchar *method,
                               const gchar *data_json);

/* Convenience wrapper for the wayfire/set-config-options method.
 * @options_json must be a JSON object mapping full option names
 * (e.g. "input/kb_repeat_rate") to values, e.g.
 *   {"input/kb_repeat_rate":"30","input/left_handed_mode":"true"}
 * Returns TRUE when the compositor accepted the options. */
gboolean msd_wayfire_set_config_options (const gchar *options_json);

/* Escape @str for embedding in a JSON string literal. */
gchar   *msd_wayfire_json_escape (const gchar *str);

G_END_DECLS
