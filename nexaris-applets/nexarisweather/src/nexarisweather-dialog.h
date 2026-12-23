#ifndef __NexarisWEATHER_DIALOG_H_
#define __NexarisWEATHER_DIALOG_H_

/* $Id$ */

/*
 *  Papadimitriou Spiros <spapadim+@cs.cmu.edu>
 *
 *  This code released under the GNU GPL.
 *  Read the file COPYING for more information.
 *
 *  Main status dialog
 *
 */

#include <gtk/gtk.h>

#define NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE

#include "nexarisweather.h"

G_BEGIN_DECLS

#define NexarisWEATHER_TYPE_DIALOG nexarisweather_dialog_get_type ()
G_DECLARE_FINAL_TYPE (NexarisWeatherDialog, nexarisweather_dialog,
                      NexarisWEATHER, DIALOG, GtkDialog)

GtkWidget        *nexarisweather_dialog_new                (NexarisWeatherApplet *applet);
void              nexarisweather_dialog_update             (NexarisWeatherDialog *dialog);

G_END_DECLS

#endif /* __NexarisWEATHER_DIALOG_H_ */

