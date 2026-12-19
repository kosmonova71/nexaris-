/* -*- Mode: C; c-set-style: linux indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */
/* nexaris-ditem.h - nexaris  Desktop File Representation

   Copyright (C) 1999, 2000 Red Hat Inc.
   Copyright (C) 2001 Sid Vicious
   All rights reserved.

   This file is part of the nexaris  Library.

   The nexaris  Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   The nexaris  Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with the nexaris  Library; see the file COPYING.LIB.  If not,
   write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA  02110-1301, USA.  */
/*
  @NOTATION@
 */

#ifndef Nexaris_DITEM_H
#define Nexaris_DITEM_H

#include <glib.h>
#include <glib-object.h>

#include <gdk/gdk.h>
#include <gtk/gtk.h>

/* GTK4 compatibility: GdkScreen was removed in GTK4. */
#ifdef GDK_TYPE_SURFACE
typedef GdkDisplay GdkScreen;
#endif

G_BEGIN_DECLS

typedef enum {
	Nexaris_DESKTOP_ITEM_TYPE_NULL = 0 /* This means its NULL, that is, not
					   * set */,
	Nexaris_DESKTOP_ITEM_TYPE_OTHER /* This means it's not one of the below
					      strings types, and you must get the
					      Type attribute. */,

	/* These are the standard compliant types: */
	Nexaris_DESKTOP_ITEM_TYPE_APPLICATION,
	Nexaris_DESKTOP_ITEM_TYPE_LINK,
	Nexaris_DESKTOP_ITEM_TYPE_FSDEVICE,
	Nexaris_DESKTOP_ITEM_TYPE_MIME_TYPE,
	Nexaris_DESKTOP_ITEM_TYPE_DIRECTORY,
	Nexaris_DESKTOP_ITEM_TYPE_SERVICE,
	Nexaris_DESKTOP_ITEM_TYPE_SERVICE_TYPE
} NexarisDesktopItemType;

typedef enum {
        Nexaris_DESKTOP_ITEM_UNCHANGED = 0,
        Nexaris_DESKTOP_ITEM_CHANGED = 1,
        Nexaris_DESKTOP_ITEM_DISAPPEARED = 2
} NexarisDesktopItemStatus;

#define Nexaris_TYPE_DESKTOP_ITEM         (nexaris_desktop_item_get_type ())
GType nexaris_desktop_item_get_type       (void);

typedef struct _NexarisDesktopItem NexarisDesktopItem;

/* standard */
#define Nexaris_DESKTOP_ITEM_ENCODING	"Encoding" /* string */
#define Nexaris_DESKTOP_ITEM_VERSION	"Version"  /* numeric */
#define Nexaris_DESKTOP_ITEM_NAME		"Name" /* localestring */
#define Nexaris_DESKTOP_ITEM_GENERIC_NAME	"GenericName" /* localestring */
#define Nexaris_DESKTOP_ITEM_TYPE		"Type" /* string */
#define Nexaris_DESKTOP_ITEM_FILE_PATTERN "FilePattern" /* regexp(s) */
#define Nexaris_DESKTOP_ITEM_TRY_EXEC	"TryExec" /* string */
#define Nexaris_DESKTOP_ITEM_NO_DISPLAY	"NoDisplay" /* boolean */
#define Nexaris_DESKTOP_ITEM_COMMENT	"Comment" /* localestring */
#define Nexaris_DESKTOP_ITEM_EXEC		"Exec" /* string */
#define Nexaris_DESKTOP_ITEM_ACTIONS	"Actions" /* strings */
#define Nexaris_DESKTOP_ITEM_ICON		"Icon" /* string */
#define Nexaris_DESKTOP_ITEM_MINI_ICON	"MiniIcon" /* string */
#define Nexaris_DESKTOP_ITEM_HIDDEN	"Hidden" /* boolean */
#define Nexaris_DESKTOP_ITEM_PATH		"Path" /* string */
#define Nexaris_DESKTOP_ITEM_TERMINAL	"Terminal" /* boolean */
#define Nexaris_DESKTOP_ITEM_TERMINAL_OPTIONS "TerminalOptions" /* string */
#define Nexaris_DESKTOP_ITEM_SWALLOW_TITLE "SwallowTitle" /* string */
#define Nexaris_DESKTOP_ITEM_SWALLOW_EXEC	"SwallowExec" /* string */
#define Nexaris_DESKTOP_ITEM_MIME_TYPE	"MimeType" /* regexp(s) */
#define Nexaris_DESKTOP_ITEM_PATTERNS	"Patterns" /* regexp(s) */
#define Nexaris_DESKTOP_ITEM_DEFAULT_APP	"DefaultApp" /* string */
#define Nexaris_DESKTOP_ITEM_DEV		"Dev" /* string */
#define Nexaris_DESKTOP_ITEM_FS_TYPE	"FSType" /* string */
#define Nexaris_DESKTOP_ITEM_MOUNT_POINT	"MountPoint" /* string */
#define Nexaris_DESKTOP_ITEM_READ_ONLY	"ReadOnly" /* boolean */
#define Nexaris_DESKTOP_ITEM_UNMOUNT_ICON "UnmountIcon" /* string */
#define Nexaris_DESKTOP_ITEM_SORT_ORDER	"SortOrder" /* strings */
#define Nexaris_DESKTOP_ITEM_URL		"URL" /* string */
#define Nexaris_DESKTOP_ITEM_DOC_PATH	"X-nexaris-DocPath" /* string */

/* The vfolder proposal */
#define Nexaris_DESKTOP_ITEM_CATEGORIES	"Categories" /* string */
#define Nexaris_DESKTOP_ITEM_ONLY_SHOW_IN	"OnlyShowIn" /* string */

typedef enum {
	/* Use the TryExec field to determine if this should be loaded */
        Nexaris_DESKTOP_ITEM_LOAD_ONLY_IF_EXISTS = 1<<0,
        Nexaris_DESKTOP_ITEM_LOAD_NO_TRANSLATIONS = 1<<1
} NexarisDesktopItemLoadFlags;

typedef enum {
	/* Never launch more instances even if the app can only
	 * handle one file and we have passed many */
        Nexaris_DESKTOP_ITEM_LAUNCH_ONLY_ONE = 1<<0,
	/* Use current directory instead of home directory */
        Nexaris_DESKTOP_ITEM_LAUNCH_USE_CURRENT_DIR = 1<<1,
	/* Append the list of URIs to the command if no Exec
	 * parameter is specified, instead of launching the
	 * app without parameters. */
	Nexaris_DESKTOP_ITEM_LAUNCH_APPEND_URIS = 1<<2,
	/* Same as above but instead append local paths */
	Nexaris_DESKTOP_ITEM_LAUNCH_APPEND_PATHS = 1<<3,
	/* Don't automatically reap child process.  */
	Nexaris_DESKTOP_ITEM_LAUNCH_DO_NOT_REAP_CHILD = 1<<4
} NexarisDesktopItemLaunchFlags;

typedef enum {
	/* Don't check the kde directories */
        Nexaris_DESKTOP_ITEM_ICON_NO_KDE = 1<<0
} NexarisDesktopItemIconFlags;

typedef enum {
	Nexaris_DESKTOP_ITEM_ERROR_NO_FILENAME /* No filename set or given on save */,
	Nexaris_DESKTOP_ITEM_ERROR_UNKNOWN_ENCODING /* Unknown encoding of the file */,
	Nexaris_DESKTOP_ITEM_ERROR_CANNOT_OPEN /* Cannot open file */,
	Nexaris_DESKTOP_ITEM_ERROR_NO_EXEC_STRING /* Cannot launch due to no execute string */,
	Nexaris_DESKTOP_ITEM_ERROR_BAD_EXEC_STRING /* Cannot launch due to bad execute string */,
	Nexaris_DESKTOP_ITEM_ERROR_NO_URL /* No URL on a url entry*/,
	Nexaris_DESKTOP_ITEM_ERROR_NOT_LAUNCHABLE /* Not a launchable type of item */,
	Nexaris_DESKTOP_ITEM_ERROR_INVALID_TYPE /* Not of type application/x-nexaris-app-info */
} NexarisDesktopItemError;

/* Note that functions can also return the G_FILE_ERROR_* errors */

#define Nexaris_DESKTOP_ITEM_ERROR nexaris_desktop_item_error_quark ()
GQuark nexaris_desktop_item_error_quark (void);

/* Returned item from new*() and copy() methods have a refcount of 1 */
NexarisDesktopItem *      nexaris_desktop_item_new               (void);
NexarisDesktopItem *      nexaris_desktop_item_new_from_file     (const char                 *file,
							      NexarisDesktopItemLoadFlags   flags,
							      GError                    **error);
NexarisDesktopItem *      nexaris_desktop_item_new_from_uri      (const char                 *uri,
							      NexarisDesktopItemLoadFlags   flags,
							      GError                    **error);
NexarisDesktopItem *      nexaris_desktop_item_new_from_string   (const char                 *uri,
							      const char                 *string,
							      gssize                      length,
							      NexarisDesktopItemLoadFlags   flags,
							      GError                    **error);
NexarisDesktopItem *      nexaris_desktop_item_new_from_basename (const char                 *basename,
							      NexarisDesktopItemLoadFlags   flags,
							      GError                    **error);
NexarisDesktopItem *      nexaris_desktop_item_copy              (const NexarisDesktopItem     *item);

/* if under is NULL save in original location */
gboolean                nexaris_desktop_item_save              (NexarisDesktopItem           *item,
							      const char                 *under,
							      gboolean			  force,
							      GError                    **error);
NexarisDesktopItem *      nexaris_desktop_item_ref               (NexarisDesktopItem           *item);
void                    nexaris_desktop_item_unref             (NexarisDesktopItem           *item);
int			nexaris_desktop_item_launch	     (const NexarisDesktopItem     *item,
							      GList                      *file_list,
							      NexarisDesktopItemLaunchFlags flags,
							      GError                    **error);
int			nexaris_desktop_item_launch_with_env   (const NexarisDesktopItem     *item,
							      GList                      *file_list,
							      NexarisDesktopItemLaunchFlags flags,
							      char                      **envp,
							      GError                    **error);

int                     nexaris_desktop_item_launch_on_screen  (const NexarisDesktopItem       *item,
							      GList                        *file_list,
							      NexarisDesktopItemLaunchFlags   flags,
							      GdkScreen                    *screen,
							      int                           workspace,
							      GError                      **error);

/* A list of files or urls dropped onto an icon */
int                     nexaris_desktop_item_drop_uri_list     (const NexarisDesktopItem     *item,
							      const char                 *uri_list,
							      NexarisDesktopItemLaunchFlags flags,
							      GError                    **error);

int                     nexaris_desktop_item_drop_uri_list_with_env    (const NexarisDesktopItem     *item,
								      const char                 *uri_list,
								      NexarisDesktopItemLaunchFlags flags,
								      char                      **envp,
								      GError                    **error);

gboolean                nexaris_desktop_item_exists            (const NexarisDesktopItem     *item);

NexarisDesktopItemType	nexaris_desktop_item_get_entry_type    (const NexarisDesktopItem	 *item);
/* You could also just use the set_string on the TYPE argument */
void			nexaris_desktop_item_set_entry_type    (NexarisDesktopItem		 *item,
							      NexarisDesktopItemType	  type);

/* Get current location on disk */
const char *            nexaris_desktop_item_get_location      (const NexarisDesktopItem     *item);
void                    nexaris_desktop_item_set_location      (NexarisDesktopItem           *item,
							      const char                 *location);
void                    nexaris_desktop_item_set_location_file (NexarisDesktopItem           *item,
							      const char                 *file);
NexarisDesktopItemStatus  nexaris_desktop_item_get_file_status   (const NexarisDesktopItem     *item);

/*
 * Get the icon, this is not as simple as getting the Icon attr as it actually tries to find
 * it and returns %NULL if it can't
 */
char *                  nexaris_desktop_item_get_icon          (const NexarisDesktopItem     *item,
							      GtkIconTheme               *icon_theme);

char *                  nexaris_desktop_item_find_icon         (GtkIconTheme               *icon_theme,
							      const char                 *icon,
							      /* size is only a suggestion */
							      int                         desired_size,
							      int                         flags);

/*
 * Reading/Writing different sections, NULL is the standard section
 */
gboolean                nexaris_desktop_item_attr_exists       (const NexarisDesktopItem     *item,
							      const char                 *attr);

/*
 * String type
 */
const char *            nexaris_desktop_item_get_string        (const NexarisDesktopItem     *item,
							      const char		 *attr);

void                    nexaris_desktop_item_set_string        (NexarisDesktopItem           *item,
							      const char		 *attr,
							      const char                 *value);

const char *            nexaris_desktop_item_get_attr_locale   (const NexarisDesktopItem     *item,
							      const char		 *attr);

/*
 * LocaleString type
 */
const char *            nexaris_desktop_item_get_localestring  (const NexarisDesktopItem     *item,
							      const char		 *attr);
const char *            nexaris_desktop_item_get_localestring_lang (const NexarisDesktopItem *item,
								  const char		 *attr,
								  const char             *language);
/* use g_list_free only */
GList *                 nexaris_desktop_item_get_languages     (const NexarisDesktopItem     *item,
							      const char		 *attr);

void                    nexaris_desktop_item_set_localestring  (NexarisDesktopItem           *item,
							      const char		 *attr,
							      const char                 *value);
void                    nexaris_desktop_item_set_localestring_lang  (NexarisDesktopItem      *item,
								   const char		 *attr,
								   const char		 *language,
								   const char            *value);
void                    nexaris_desktop_item_clear_localestring(NexarisDesktopItem           *item,
							      const char		 *attr);

/*
 * Strings, Regexps types
 */

/* use nexaris_desktop_item_free_string_list */
char **                 nexaris_desktop_item_get_strings       (const NexarisDesktopItem     *item,
							      const char		 *attr);

void			nexaris_desktop_item_set_strings       (NexarisDesktopItem           *item,
							      const char                 *attr,
							      char                      **strings);

/*
 * Boolean type
 */
gboolean                nexaris_desktop_item_get_boolean       (const NexarisDesktopItem     *item,
							      const char		 *attr);

void                    nexaris_desktop_item_set_boolean       (NexarisDesktopItem           *item,
							      const char		 *attr,
							      gboolean                    value);

/*
 * Xserver time of user action that caused the application launch to start.
 */
void                    nexaris_desktop_item_set_launch_time   (NexarisDesktopItem           *item,
							      guint32                     timestamp);

/*
 * Clearing attributes
 */
#define                 nexaris_desktop_item_clear_attr(item,attr) \
				nexaris_desktop_item_set_string(item,attr,NULL)
void			nexaris_desktop_item_clear_section     (NexarisDesktopItem           *item,
							      const char                 *section);

G_END_DECLS

#endif /* Nexaris_DITEM_H */
