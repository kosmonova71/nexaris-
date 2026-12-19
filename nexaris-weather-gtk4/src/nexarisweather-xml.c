/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 4 -*- */
/* nexarisweather-xml.c - Locations.xml loading code
 *
 * Copyright (C) 2005 Ryan Lortie, 2004 Gareth Owen
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see
 * <http://www.gnu.org/licenses/>.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#define NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE
#include "nexarisweather-xml.h"

/**
 * SECTION:nexarisweather-xml
 * @Title: nexarisweather-xml
 */

/**
 * nexarisweather_xml_load_locations:
 *
 * Loads the location hierarchy from Locations.xml.
 *
 * The GTK3 version of this function returned a #GtkTreeModel of
 * #WeatherLocation<!-- -->s for the old nexarisweather applet. In GTK4
 * the natural representation is the #NexarisWeatherLocation tree itself;
 * use nexarisweather_location_get_weather() to get a #WeatherInfo for
 * any node.
 *
 * Return value: (transfer full) (allow-none): the world
 * #NexarisWeatherLocation, or %NULL if Locations.xml could not be found
 * or parsed.
 **/
NexarisWeatherLocation *
nexarisweather_xml_load_locations (void)
{
    return nexarisweather_location_new_world (TRUE);
}

/**
 * nexarisweather_xml_free_locations:
 * @locations: (allow-none): a #NexarisWeatherLocation returned by
 * nexarisweather_xml_load_locations()
 *
 * Releases @locations.
 **/
void
nexarisweather_xml_free_locations (NexarisWeatherLocation *locations)
{
    if (locations)
	nexarisweather_location_unref (locations);
}
