#ifndef __NexarisWEATHER_H__
#define __NexarisWEATHER_H__

/*
 *  todd kulesza <fflewddur@dropline.net>
 *
 *  This code released under the GNU GPL.
 *  Read the file COPYING for more information.
 *
 * main header file
 *
 */
#include <glib/gi18n-lib.h>

#include <gio/gio.h>

#include <nexaris-panel-applet.h>

#include <libnexaris-weather/nexarisweather-prefs.h>

/* Radar map on by default. */
#define RADARMAP

G_BEGIN_DECLS

typedef struct _NexarisWeatherApplet {
	NexarisPanelApplet* applet;
	WeatherInfo* nexarisweather_info;

	GSettings* settings;

	GtkWidget* container;
	GtkWidget* box;
	GtkWidget* label;
	GtkWidget* image;

	NexarisPanelAppletOrient orient;
	guint size;
	guint timeout_tag;
	guint suncalc_timeout_tag;

	/* preferences  */
	NexarisWeatherPrefs nexarisweather_pref;

	GtkWidget* pref_dialog;

	/* dialog stuff */
	GtkWidget* details_dialog;
} NexarisWeatherApplet;

G_END_DECLS

#endif
