/* -*- Mode: C; indent-tabs-mode: nil; c-basic-offset: 8; tab-width: 8 -*-
 *
 * Copyright (C) 2004-2006 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2012-2021 nexaris  Developers
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * Authors: William Jon McCann <mccann@jhu.edu>
 *
 */

#include "config.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include "nexaris-screensaver.h"
#include "gs-monitor.h"
#include "gs-debug.h"

void nexaris_screensaver_quit(void)
{
	gtk_main_quit();
}

int main(int argc, char **argv)
{
	GSMonitor* monitor;
	GError* error = NULL;

	static gboolean show_version = FALSE;
	static gboolean no_daemon = TRUE;
	static gboolean debug = FALSE;

	static GOptionEntry entries[] = {
		{"version", 0, 0, G_OPTION_ARG_NONE, &show_version, N_("Version of this application"), NULL},
		{"no-daemon", 0, 0, G_OPTION_ARG_NONE, &no_daemon, N_("Don't become a daemon"), NULL},
		{"debug", 0, 0, G_OPTION_ARG_NONE, &debug, N_("Enable debugging code"), NULL},
		{NULL, 0, 0, G_OPTION_ARG_NONE, NULL, NULL, NULL}
	};

	#ifdef ENABLE_NLS
		bindtextdomain(GETTEXT_PACKAGE, NEXARISLOCALEDIR);
		#ifdef HAVE_BIND_TEXTDOMAIN_CODESET
			bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
		#endif
		textdomain(GETTEXT_PACKAGE);
	#endif

	GOptionContext *context;

	context = g_option_context_new (NULL);
	g_option_context_add_main_entries (context, entries, GETTEXT_PACKAGE);
	g_option_context_add_group (context, gtk_get_option_group (FALSE));
	if (!g_option_context_parse (context, &argc, &argv, &error))
	{
		if (error)
		{
			g_warning("%s", error->message);
			g_error_free(error);
		}
		else
		{
			g_warning("Unable to initialize GTK+");
		}

		g_option_context_free (context);
		exit(1);
	}
	g_option_context_free (context);

	gtk_init ();

	if (show_version)
	{
		g_print("%s %s\n", argv[0], VERSION);
		exit(1);
	}

	/* debug to a file if in deamon mode */
	gs_debug_init(debug, FALSE);
	gs_debug("initializing nexaris-screensaver %s", VERSION);

	monitor = gs_monitor_new();

	if (monitor == NULL)
	{
		exit (1);
	}

	error = NULL;

	if (!gs_monitor_start(monitor, &error))
	{
		if (error)
		{
			g_warning("%s", error->message);
			g_error_free(error);
		}
		else
		{
			g_warning("Unable to start screensaver");
		}

		exit(1);
	}

	gtk_main();

	g_object_unref(monitor);

	gs_debug("nexaris-screensaver finished");

	gs_debug_shutdown();

	return 0;
}
