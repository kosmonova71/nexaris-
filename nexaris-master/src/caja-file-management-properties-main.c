/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* caja-file-management-properties-main.c - Start the caja-file-management preference dialog.

   Copyright (C) 2002 Jan Arne Petersen

   The Nexaris Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   The Nexaris Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with the Nexaris Library; see the file COPYING.LIB.  If not,
   write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA 02110-1301, USA.

   Authors: Jan Arne Petersen <jpetersen@uni-bonn.de>
*/

#include <config.h>

#include <gtk/gtk.h>
#include "caja-gtk4-compat.h"
#include <glib/gi18n.h>

#include <libcaja-private/caja-global-preferences.h>
#include <libcaja-private/caja-module.h>

#include "caja-file-management-properties.h"

static void
caja_file_management_properties_main_close_callback (GtkDialog *dialog,
        int response_id)
{
    if (response_id == GTK_RESPONSE_CLOSE)
    {
        g_application_quit (g_application_get_default ());
    }
}

static void
on_activate (GApplication *app,
             gpointer      user_data)
{
    caja_compat_register_surface_texture_transform ();

    caja_global_preferences_init ();

    caja_module_setup ();

    caja_file_management_properties_dialog_show (G_CALLBACK (caja_file_management_properties_main_close_callback), NULL);
}

int
main (int argc, char *argv[])
{
    GtkApplication *app;
    int             status;

#ifdef ENABLE_NLS
    bindtextdomain (GETTEXT_PACKAGE, NEXARISLOCALEDIR);
    bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
    textdomain (GETTEXT_PACKAGE);
#endif /* ENABLE_NLS */

    app = gtk_application_new ("org.nexaris.CajaFileManagementProperties",
                               G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect (app, "activate", G_CALLBACK (on_activate), NULL);
    status = g_application_run (G_APPLICATION (app), argc, argv);
    g_object_unref (app);

    return status;
}
