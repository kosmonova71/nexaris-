NULL =

AM_CPPFLAGS = \
	-DDATADIR=\""$(datadir)"\"				\
	-DNexaris_SETTINGS_LOCALEDIR=\""$(datadir)/locale"\"	\
	-DLIBEXECDIR=\""$(libexecdir)"\" 			\
	-DNexaris_SETTINGS_PLUGINDIR=\""$(plugindir)"\"		\
	$(WARN_CFLAGS)						\
	$(DISABLE_DEPRECATED_CFLAGS)				\
	$(SETTINGS_DAEMON_CFLAGS)				\
	$(LIBNOTIFY_CFLAGS)						\
	$(NULL)

noinst_LTLIBRARIES = 			\
	libmsd-profile.la		\
	$(NULL)

libmsd_profile_la_SOURCES =		\
	mate-settings-profile.c	\
	nexaris-settings-profile.h	\
	$(NULL)

libmsd_profile_la_CPPFLAGS = 		\
	$(AM_CPPFLAGS)			\
	$(DISABLE_DEPRECATED_CFLAGS)	\
	$(NULL)

libmsd_profile_la_CFLAGS =		\
	$(SIMPLE_GREETER_CFLAGS)	\
	$(NULL)

libmsd_profile_la_LIBADD =		\
	$(NULL)

libmsd_profile_la_LDFLAGS = 	\
	-export-dynamic 	\
	$(NULL)

msddir = $(libexecdir)

msd_PROGRAMS = \
	nexaris-settings-daemon

apidir   = $(includedir)/mate-settings-daemon
api_DATA = 				\
	nexaris-settings-plugin.h

nexaris_settings_daemon_SOURCES =		\
	main.c				\
	mate-settings-bus.c	\
	nexaris-settings-bus.h	\
	mate-settings-manager.c	\
	nexaris-settings-manager.h	\
	mate-settings-plugin.c		\
	nexaris-settings-plugin.h		\
	mate-settings-plugin-info.c	\
	nexaris-settings-plugin-info.h	\
	mate-settings-module.c		\
	nexaris-settings-module.h		\
	$(NULL)

nexaris_settings_daemon_CPPFLAGS = \
	$(AM_CPPFLAGS) \
	$(GTK_LAYER_SHELL_CFLAGS)

nexaris_settings_daemon_CFLAGS = 		\
	$(MATE_DESKTOP_CFLAGS)          \
	$(AM_CFLAGS)

nexaris_settings_daemon_LDFLAGS = 	\
	$(AM_LDFLAGS)

nexaris_settings_daemon_LDADD = 		\
	libmsd-profile.la		\
	$(GTK_LAYER_SHELL_LIBS)	\
	$(SETTINGS_DAEMON_LIBS)	\
	$(MATE_DESKTOP_LIBS)    \
	$(LIBNOTIFY_LIBS)

-include $(top_srcdir)/git.mk

# vim: ts=8
