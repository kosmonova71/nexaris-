#ifndef __NexarisWEATHER_APPLET_H_
#define __NexarisWEATHER_APPLET_H_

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

#define NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE

#include "nexarisweather.h"

G_BEGIN_DECLS

extern void nexarisweather_applet_create(NexarisWeatherApplet *gw_applet);
extern gint timeout_cb (gpointer data);
extern gint suncalc_timeout_cb (gpointer data);
extern void nexarisweather_update (NexarisWeatherApplet *applet);

G_END_DECLS

#endif /* __NexarisWEATHER_APPLET_H_ */

