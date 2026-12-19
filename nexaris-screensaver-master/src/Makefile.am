## We require new-style dependency handling.
AUTOMAKE_OPTIONS = 1.7

NULL =

saverdir = $(pkglibexecdir)
themesdir = $(pkgdatadir)/themes

AM_CPPFLAGS =							\
	-I.							\
	-I$(srcdir)						\
	-DNEXARISMENU_I_KNOW_THIS_IS_UNSTABLE			\
	$(Nexaris_SCREENSAVER_CFLAGS)				\
	$(Nexaris_SCREENSAVER_DIALOG_CFLAGS)			\
	$(Nexaris_SCREENSAVER_CAPPLET_CFLAGS)			\
	$(DISABLE_DEPRECATED_CFLAGS)				\
	-DPREFIX=\""$(prefix)"\"				\
	-DBINDIR=\""$(bindir)"\"				\
	-DLIBDIR=\""$(libdir)"\"				\
	-DLIBEXECDIR=\""$(libexecdir)"\"			\
	-DDATADIR=\""$(datadir)"\"				\
	-DSYSCONFDIR=\""$(sysconfdir)"\"			\
	-DNEXARISLOCALEDIR=\""$(datadir)/locale"\"			\
	-DPKGLIBEXECDIR=\""$(pkglibexecdir)"\"			\
	-DSAVERDIR=\""$(saverdir)"\"				\
	-DTHEMESDIR=\""$(themesdir)"\"				\
	-DGTKBUILDERDIR=\"$(pkgdatadir)\"			\
	-DPAM_SERVICE_NAME=\""nexaris-screensaver"\"		\
	$(WARN_CFLAGS)						\
	$(AUTH_CFLAGS)						\
	$(DEBUG_CFLAGS)						\
	$(DBUS_CFLAGS)						\
	$(LIBNEXARISKBDUI_CFLAGS)					\
	$(LIBNOTIFY_CFLAGS)					\
	$(SYSTEMD_CFLAGS)					\
	$(LIBELOGIND_CFLAGS)					\
	$(NULL)

bin_PROGRAMS = \
	nexaris-screensaver		\
	nexaris-screensaver-command	\
	nexaris-screensaver-preferences	\
	$(NULL)

bin_SCRIPTS = \
	nexaris-screensaver-configure	\
	$(NULL)

libexec_PROGRAMS = \
	$(NULL)

noinst_PROGRAMS = 	\
	test-fade	\
	test-passwd	\
	test-watcher	\
	test-window	\
	$(NULL)

desktopdir = $(sysconfdir)/xdg/autostart
desktop_in_files = nexaris-screensaver.desktop.in
desktop_DATA = $(desktop_in_files:.desktop.in=.desktop)
$(desktop_DATA): $(desktop_in_files)
	$(AM_V_GEN) $(MSGFMT) --desktop --keyword= --keyword=Name --keyword=Comment --keyword=Keywords --template $< -d $(top_srcdir)/po -o $@

nexaris_screensaver_command_SOURCES = 	\
	nexaris-screensaver-command.c	\
	$(NULL)

nexaris_screensaver_command_LDADD =	\
	$(Nexaris_SCREENSAVER_COMMAND_LIBS)	\
	$(NULL)

AUTH_SOURCES = 			\
	gs-auth.h		\
	gs-auth-pam.h		\
	gs-auth-@AUTH_SCHEME@.c	\
	$(NULL)

test_fade_SOURCES = 			\
	test-fade.c 			\
	gs-fade.c	 		\
	gs-fade.h	 		\
	gs-debug.c			\
	gs-debug.h			\
	$(NULL)

test_fade_LDADD =			\
	$(Nexaris_SCREENSAVER_LIBS)	\
	$(SAVER_LIBS)			\
	$(NULL)

test_passwd_SOURCES = 			\
	test-passwd.c 			\
	$(AUTH_SOURCES)			\
	setuid.c			\
	setuid.h			\
	subprocs.c			\
	subprocs.h			\
	$(NULL)

test_passwd_LDADD =			\
	$(Nexaris_SCREENSAVER_DIALOG_LIBS)\
	$(AUTH_LIBS)			\
	$(NULL)

if HAVE_PASSWD_HELPER
test_passwd_LDADD +=	\
	../helper/libhelper-proto.a
endif

test_watcher_SOURCES =			\
	test-watcher.c			\
	gs-watcher.h			\
	$(if $(HAVE_WAYLAND),\n			gs-watcher-wayland.c	,\n			gs-watcher-x11.c	)\
	gs-marshal.c 			\
	gs-marshal.h			\
	gs-debug.c			\
	gs-debug.h			\
	$(NULL)

test_watcher_LDADD =			\
	$(Nexaris_SCREENSAVER_LIBS)	\
	$(SAVER_LIBS)			\
	$(NULL)

test_window_SOURCES =			\
	test-window.c			\
	gs-window.h			\
	gs-window-x11.c			\
	gs-grab-x11.c			\
	gs-grab.h			\
	gs-marshal.c 			\
	gs-marshal.h			\
	gs-debug.c			\
	gs-debug.h			\
	subprocs.c			\
	subprocs.h			\
	$(NULL)

test_window_LDADD =			\
	$(Nexaris_SCREENSAVER_LIBS)	\
	$(SAVER_LIBS)			\
	$(NULL)

BUILT_SOURCES = 		\
	gs-marshal.c 		\
	gs-marshal.h		\
	$(NULL)

gs-marshal.c: gs-marshal.list
	echo "#include \"gs-marshal.h\"" > $@ && \
	@GLIB_GENMARSHAL@ $< --prefix=gs_marshal --body >> $@

gs-marshal.h: gs-marshal.list
	@GLIB_GENMARSHAL@ $< --prefix=gs_marshal --header > $@

nexaris_screensaver_SOURCES =	\
	nexaris-screensaver.c	\
	nexaris-screensaver.h	\
	gs-monitor.c		\
	gs-monitor.h		\
	gs-watcher.h		\
	gs-listener-dbus.c	\
	gs-listener-dbus.h	\
	gs-manager.c		\
	gs-manager.h		\
	gs-window.h		\
	gs-prefs.c		\
	gs-prefs.h		\
	gs-theme-manager.c	\
	gs-theme-manager.h	\
	gs-job.c		\
	gs-job.h		\
	gs-debug.c		\
	gs-debug.h		\
	subprocs.c		\
	subprocs.h		\
	gs-grab.h		\
	gs-fade.c		\
	gs-fade.h		\
	$(BUILT_SOURCES)	\
	$(NULL)

nexaris_screensaver_LDADD =		\
	$(Nexaris_SCREENSAVER_LIBS)	\
	$(SAVER_LIBS)			\
	$(SYSTEMD_LIBS)			\
	$(LIBELOGIND_LIBS)		\
	$(NULL)

nexaris_screensaver_LDFLAGS = -export-dynamic

nexaris-screensaver-preferences-resources.h nexaris-screensaver-preferences-resources.c: $(srcdir)/../data/org.nexaris.screensaver.gresource.xml Makefile $(shell $(GLIB_COMPILE_RESOURCES) --generate-dependencies --sourcedir $(srcdir)/../data $(srcdir)/../data/org.nexaris.screensaver.gresource.xml)
	$(AM_V_GEN) XMLLINT=$(XMLLINT) $(GLIB_COMPILE_RESOURCES) --target $@ --sourcedir $(srcdir)/../data --generate --c-name screensaver $<

nodist_nexaris_screensaver_preferences_SOURCES = \
	nexaris-screensaver-preferences-resources.h \
	nexaris-screensaver-preferences-resources.c \
	$(NULL)
nexaris_screensaver_preferences_SOURCES =	\
	nexaris-screensaver-preferences.c	\
	copy-theme-dialog.c		\
	copy-theme-dialog.h		\
	gs-theme-manager.c		\
	gs-theme-manager.h		\
	gs-job.c			\
	gs-job.h			\
	gs-debug.c			\
	gs-debug.h			\
	subprocs.c			\
	subprocs.h			\
	$(NULL)

nexaris_screensaver_preferences_LDADD =	\
	$(Nexaris_SCREENSAVER_CAPPLET_LIBS)	\
	$(NULL)

EXTRA_DIST =				\
	debug-screensaver.sh		\
	gs-marshal.list			\
	nexaris-screensaver.desktop.in	\
	nexaris-screensaver-configure	\
	$(NULL)

CLEANFILES = 				\
	$(desktop_DATA) 		\
	nexaris-screensaver.desktop.in	\
	nexaris-screensaver-preferences-resources.h \
	nexaris-screensaver-preferences-resources.c \
	$(BUILT_SOURCES)

MAINTAINERCLEANFILES =			\
	*~				\
	Makefile.in

-include $(top_srcdir)/git.mk
