/* $Id$ */

/*
 *  Papadimitriou Spiros <spapadim+@cs.cmu.edu>
 *
 *  This code released under the GNU GPL.
 *  Read the file COPYING for more information.
 *
 *  Preferences dialog
 *
 */

#ifndef __NexarisWEATHER_PREF_H_
#define __NexarisWEATHER_PREF_H_

#include <gtk/gtk.h>

#define NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE

#include "nexarisweather.h"

G_BEGIN_DECLS

#define NexarisWEATHER_TYPE_PREF		(nexarisweather_pref_get_type ())
#define NexarisWEATHER_PREF(obj)		(G_TYPE_CHECK_INSTANCE_CAST ((obj), NexarisWEATHER_TYPE_PREF, NexarisWeatherPref))
#define NexarisWEATHER_PREF_CLASS(klass)	(G_TYPE_CHECK_CLASS_CAST ((klass), NexarisWEATHER_TYPE_PREF, NexarisWeatherPrefClass))
#define NexarisWEATHER_IS_PREF(obj)		(G_TYPE_CHECK_INSTANCE_TYPE ((obj), NexarisWEATHER_TYPE_PREF))
#define NexarisWEATHER_IS_PREF_CLASS(klass)	(G_TYPE_CHECK_CLASS_TYPE ((klass), NexarisWEATHER_TYPE_PREF))
#define NexarisWEATHER_PREF_GET_CLASS(obj)	(G_TYPE_INSTANCE_GET_CLASS ((obj), NexarisWEATHER_TYPE_PREF, NexarisWeatherPrefClass))

typedef struct _NexarisWeatherPref NexarisWeatherPref;
typedef struct _NexarisWeatherPrefPrivate NexarisWeatherPrefPrivate;
typedef struct _NexarisWeatherPrefClass NexarisWeatherPrefClass;

struct _NexarisWeatherPref
{
	GtkDialog parent;

	/* private */
	NexarisWeatherPrefPrivate *priv;
};

struct _NexarisWeatherPrefClass
{
	GtkDialogClass parent_class;
};

GType		 nexarisweather_pref_get_type	(void);
GtkWidget	*nexarisweather_pref_new	(NexarisWeatherApplet *applet);

void set_access_namedesc (GtkWidget *widget, const gchar *name, const gchar *desc);

G_END_DECLS

#endif /* __NexarisWEATHER_PREF_H */

