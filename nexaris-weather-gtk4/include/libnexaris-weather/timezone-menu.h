/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 4 -*- */
/* timezone-menu.h - Timezone-selecting menu
 *
 * Copyright 2008, Red Hat, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public License
 * as published by the Free Software Foundation; either version 2.1 of
 * the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see
 * <http://www.gnu.org/licenses/>.
 */

#ifndef NexarisWEATHER_TIMEZONE_MENU_H
#define NexarisWEATHER_TIMEZONE_MENU_H 1

#include <gtk/gtk.h>
#include <libnexaris-weather/nexarisweather-location.h>

#define NexarisWEATHER_TYPE_TIMEZONE_MENU            (nexarisweather_timezone_menu_get_type ())
#define NexarisWEATHER_TIMEZONE_MENU(object)         (G_TYPE_CHECK_INSTANCE_CAST ((object), NexarisWEATHER_TYPE_TIMEZONE_MENU, NexarisWeatherTimezoneMenu))
#define NexarisWEATHER_TIMEZONE_MENU_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), NexarisWEATHER_TYPE_TIMEZONE_MENU, NexarisWeatherTimezoneMenuClass))
#define NexarisWEATHER_IS_TIMEZONE_MENU(object)      (G_TYPE_CHECK_INSTANCE_TYPE ((object), NexarisWEATHER_TYPE_TIMEZONE_MENU))
#define NexarisWEATHER_IS_TIMEZONE_MENU_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), NexarisWEATHER_TYPE_TIMEZONE_MENU))
#define NexarisWEATHER_TIMEZONE_MENU_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), NexarisWEATHER_TYPE_TIMEZONE_MENU, NexarisWeatherTimezoneMenuClass))

typedef struct {
    GtkBox parent;

    /*< private >*/
    GtkWidget *dropdown;
    NexarisWeatherTimezone *zone;
    guint last_selected;
    guint updating : 1;
} NexarisWeatherTimezoneMenu;

typedef struct {
    GtkBoxClass parent_class;

} NexarisWeatherTimezoneMenuClass;

GType       nexarisweather_timezone_menu_get_type         (void);

GtkWidget  *nexarisweather_timezone_menu_new              (NexarisWeatherLocation     *top);

void        nexarisweather_timezone_menu_set_tzid         (NexarisWeatherTimezoneMenu *menu,
						     const char           *tzid);
const char *nexarisweather_timezone_menu_get_tzid         (NexarisWeatherTimezoneMenu *menu);

#endif
