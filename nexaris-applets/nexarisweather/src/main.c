/* $Id$ */

/*
 *  Papadimitriou Spiros <spapadim+@cs.cmu.edu>
 *
 *  This code released under the GNU GPL.
 *  Read the file COPYING for more information.
 *
 *  Main applet widget
 *
 */

#include <glib.h>
#include <config.h>
#include <gtk/gtk.h>
#include <gio/gio.h>
#include <nexaris-panel-applet.h>
#include <nexaris-panel-applet-gsettings.h>

#define NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE

#include <libnexaris-weather/nexarisweather-prefs.h>

#include "nexarisweather.h"
#include "nexarisweather-pref.h"
#include "nexarisweather-dialog.h"
#include "nexarisweather-applet.h"

static gboolean nexarisweather_applet_new(NexarisPanelApplet* applet, const gchar* iid, gpointer data)
{
	NexarisWeatherApplet* gw_applet;

	gw_applet = g_new0(NexarisWeatherApplet, 1);

	gw_applet->applet = applet;
	gw_applet->nexarisweather_info = NULL;
	gw_applet->settings = nexaris_panel_applet_settings_new (applet, "org.nexaris.weather");

	nexarisweather_applet_create(gw_applet);

	nexarisweather_prefs_load(&gw_applet->nexarisweather_pref, gw_applet->settings);

	nexarisweather_update(gw_applet);

	return TRUE;
}

static gboolean nexarisweather_applet_factory(NexarisPanelApplet* applet, const gchar* iid, gpointer data)
{
	gboolean retval = FALSE;

	retval = nexarisweather_applet_new(applet, iid, data);

	return retval;
}

PANEL_APPLET_FACTORY("NexarisWeatherAppletFactory", PANEL_TYPE_APPLET, "nexarisweather", nexarisweather_applet_factory, NULL)
