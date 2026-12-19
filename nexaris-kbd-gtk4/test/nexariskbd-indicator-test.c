/*
 * Copyright (C) 2006 Sergey V. Udaltsov <svu@gnome.org>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"

#include "libxklavier/xklavier.h"
#include "libnexaris-kbd/nexariskbd-indicator.h"

#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>

#include <gdk/gdk.h>

#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include "X11/XKBlib.h"

int main(int argc, char** argv)
{
	GtkWidget* gki;
	GtkWidget* mainwin;
	GtkWidget* vbox;

	bindtextdomain(GETTEXT_PACKAGE, NexarisLOCALEDIR);
	bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
	textdomain(GETTEXT_PACKAGE);

	/* Different data dir defs in g-a and g-c-c */
	gtk_init ();

	mainwin = gtk_window_new();

	gki = nexariskbd_indicator_new();
	nexariskbd_indicator_set_tooltips_format(_("Keyboard Indicator Test (%s)"));
	nexariskbd_indicator_set_parent_tooltips(NexarisKBD_INDICATOR (gki), TRUE);

	gtk_window_set_default_size (GTK_WINDOW (mainwin), 250, 250);
	vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_margin_top (vbox, 12);
	gtk_widget_set_margin_bottom (vbox, 12);
	gtk_widget_set_margin_start (vbox, 12);
	gtk_widget_set_margin_end (vbox, 12);
	gtk_window_set_child (GTK_WINDOW (mainwin), vbox);
	gtk_box_append (GTK_BOX (vbox), gtk_label_new(_("Indicator:")));
	gtk_box_append (GTK_BOX (vbox), gki);

	gtk_window_present(GTK_WINDOW(mainwin));

	{
		GMainLoop *loop = g_main_loop_new (NULL, FALSE);
		g_signal_connect (mainwin, "destroy", G_CALLBACK (g_main_loop_quit), loop);
		g_main_loop_run (loop);
		g_main_loop_unref (loop);
	}

	return 0;
}
