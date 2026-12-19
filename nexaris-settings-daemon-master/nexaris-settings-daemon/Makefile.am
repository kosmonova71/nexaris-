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
	nexaris-settings-profile.c	\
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

apidir   = $(includedir)/nexaris-settings-daemon
api_DATA = 				\
	nexaris-settings-plugin.h

nexaris_settings_daemon_SOURCES =		\
	main.c				\
	nexaris-settings-bus.c	\
	nexaris-settings-bus.h	\
	nexaris-settings-manager.c	\
	nexaris-settings-manager.h	\
	nexaris-settings-plugin.c		\
	nexaris-settings-plugin.h		\
	nexaris-settings-plugin-info.c	\
	nexaris-settings-plugin-info.h	\
	nexaris-settings-module.c		\
	nexaris-settings-module.h		\
	$(NULL)

nexaris_settings_daemon_CPPFLAGS = \
	$(AM_CPPFLAGS) \
	$(GTK_LAYER_SHELL_CFLAGS)

nexaris_settings_daemon_CFLAGS = 		\
	$(Nexaris_DESKTOP_CFLAGS)          \
	$(AM_CFLAGS)

nexaris_settings_daemon_LDFLAGS = 	\
	$(AM_LDFLAGS)

nexaris_settings_daemon_LDADD = 		\
	libmsd-profile.la		\
	$(GTK_LAYER_SHELL_LIBS)	\
	$(SETTINGS_DAEMON_LIBS)	\
	$(Nexaris_DESKTOP_LIBS)    \
	$(LIBNOTIFY_LIBS)

-include $(top_srcdir)/git.mk

# vim: ts=8
