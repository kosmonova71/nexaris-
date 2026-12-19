/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 4 -*- */
/* location-entry.h - Location-selecting text entry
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

#ifndef NexarisWEATHER_LOCATION_ENTRY_H
#define NexarisWEATHER_LOCATION_ENTRY_H 1

#include <gtk/gtk.h>
#include <libnexaris-weather/nexarisweather-location.h>

#define NexarisWEATHER_TYPE_LOCATION_ENTRY            (nexarisweather_location_entry_get_type ())
#define NexarisWEATHER_LOCATION_ENTRY(object)         (G_TYPE_CHECK_INSTANCE_CAST ((object), NexarisWEATHER_TYPE_LOCATION_ENTRY, NexarisWeatherLocationEntry))
#define NexarisWEATHER_LOCATION_ENTRY_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST ((klass), NexarisWEATHER_TYPE_LOCATION_ENTRY, NexarisWeatherLocationEntryClass))
#define NexarisWEATHER_IS_LOCATION_ENTRY(object)      (G_TYPE_CHECK_INSTANCE_TYPE ((object), NexarisWEATHER_TYPE_LOCATION_ENTRY))
#define NexarisWEATHER_IS_LOCATION_ENTRY_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((klass), NexarisWEATHER_TYPE_LOCATION_ENTRY))
#define NexarisWEATHER_LOCATION_ENTRY_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), NexarisWEATHER_TYPE_LOCATION_ENTRY, NexarisWeatherLocationEntryClass))

typedef struct {
    GtkEntry parent;

    /*< private >*/
    NexarisWeatherLocation *location, *top;
    GListStore          *model;
    GtkFilterListModel  *filter_model;
    GtkSingleSelection  *selection;
    GtkCustomFilter     *filter;
    GtkWidget           *popup;
    GtkListView         *list_view;
    guint                popup_shown : 1;
    guint                suppress_popup : 1;
    guint                custom_text : 1;
} NexarisWeatherLocationEntry;

typedef struct {
    GtkEntryClass parent_class;

} NexarisWeatherLocationEntryClass;

GType             nexarisweather_location_entry_get_type     (void);

GtkWidget        *nexarisweather_location_entry_new          (NexarisWeatherLocation      *top);

void              nexarisweather_location_entry_set_location (NexarisWeatherLocationEntry *entry,
							NexarisWeatherLocation      *loc);
NexarisWeatherLocation *nexarisweather_location_entry_get_location (NexarisWeatherLocationEntry *entry);

gboolean          nexarisweather_location_entry_has_custom_text (NexarisWeatherLocationEntry *entry);

gboolean          nexarisweather_location_entry_set_city     (NexarisWeatherLocationEntry *entry,
							const char            *city_name,
							const char            *code);

#endif
