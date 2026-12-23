/*
 * Copyright © 2001 Havoc Pennington
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#ifndef TERMINAL_ACCELS_H
#define TERMINAL_ACCELS_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

void terminal_accels_init (void);

void terminal_accels_shutdown (void);

GSettings *terminal_accels_get_settings (void);

gboolean terminal_accels_lookup (const char  *action_name,
                                 const char **accel);

const char *terminal_accels_get_tab_switch_accel (guint tab_index);

void terminal_edit_keys_dialog_show (GtkWindow *transient_parent);

G_END_DECLS

#endif /* TERMINAL_ACCELS_H */
