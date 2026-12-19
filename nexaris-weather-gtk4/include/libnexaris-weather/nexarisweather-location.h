/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 4 -*- */
/* nexarisweather-location.h - Location-handling code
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

#ifndef __NexarisWEATHER_LOCATIONS_H__
#define __NexarisWEATHER_LOCATIONS_H__

#ifndef NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE
#error "libnexaris-weather should only be used if you understand that it's subject to change, and is not supported as a fixed API/ABI or as part of the platform"
#endif

#include <glib.h>
#include <libnexaris-weather/nexarisweather-timezone.h>
#include <libnexaris-weather/weather.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _NexarisWeatherLocation NexarisWeatherLocation;

typedef enum { /*< underscore_name=nexarisweather_location_level >*/
    NexarisWEATHER_LOCATION_WORLD,
    NexarisWEATHER_LOCATION_REGION,
    NexarisWEATHER_LOCATION_COUNTRY,
    /* ADM1 = first-order administrative division = state/province, etc */
    NexarisWEATHER_LOCATION_ADM1,
    /* ADM2 = second-order division = county, etc */
    NexarisWEATHER_LOCATION_ADM2,
    NexarisWEATHER_LOCATION_CITY,
    NexarisWEATHER_LOCATION_WEATHER_STATION
} NexarisWeatherLocationLevel;

GType nexarisweather_location_get_type (void);
#define NexarisWEATHER_TYPE_LOCATION (nexarisweather_location_get_type ())

NexarisWeatherLocation      *nexarisweather_location_new_world      (gboolean           use_regions);
NexarisWeatherLocation      *nexarisweather_location_ref            (NexarisWeatherLocation  *loc);
void                   nexarisweather_location_unref          (NexarisWeatherLocation  *loc);

const char            *nexarisweather_location_get_name       (NexarisWeatherLocation  *loc);
const char            *nexarisweather_location_get_sort_name  (NexarisWeatherLocation  *loc);
NexarisWeatherLocationLevel  nexarisweather_location_get_level      (NexarisWeatherLocation  *loc);
NexarisWeatherLocation      *nexarisweather_location_get_parent     (NexarisWeatherLocation  *loc);

NexarisWeatherLocation     **nexarisweather_location_get_children   (NexarisWeatherLocation  *loc);
void                   nexarisweather_location_free_children  (NexarisWeatherLocation  *loc,
							 NexarisWeatherLocation **children);

gboolean               nexarisweather_location_has_coords     (NexarisWeatherLocation  *loc);
void                   nexarisweather_location_get_coords     (NexarisWeatherLocation  *loc,
							 double            *latitude,
							 double            *longitude);
double                 nexarisweather_location_get_distance   (NexarisWeatherLocation  *loc,
							 NexarisWeatherLocation  *loc2);

const char            *nexarisweather_location_get_country    (NexarisWeatherLocation  *loc);

NexarisWeatherTimezone      *nexarisweather_location_get_timezone   (NexarisWeatherLocation  *loc);
NexarisWeatherTimezone     **nexarisweather_location_get_timezones  (NexarisWeatherLocation  *loc);
void                   nexarisweather_location_free_timezones (NexarisWeatherLocation  *loc,
							 NexarisWeatherTimezone **zones);

const char            *nexarisweather_location_get_code       (NexarisWeatherLocation  *loc);
char                  *nexarisweather_location_get_city_name  (NexarisWeatherLocation  *loc);

WeatherInfo           *nexarisweather_location_get_weather    (NexarisWeatherLocation  *loc);

#ifdef __cplusplus
}
#endif

#endif /* __NexarisWEATHER_LOCATIONS_H__ */
