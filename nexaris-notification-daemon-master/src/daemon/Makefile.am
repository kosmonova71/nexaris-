libexec_PROGRAMS = nexaris-notification-daemon

nexaris_notification_daemon_SOURCES = \
	$(nexaris_notification_daemon_built_sources) \
	../common/constants.h \
	daemon.c \
	daemon.h \
	engines.c \
	engines.h \
	mnd-gtk4-compat.c \
	mnd-gtk4-compat.h \
	stack.c \
	stack.h \
	sound.c \
	sound.h \
	mnd-daemon.c

if ENABLE_WAYLAND
nexaris_notification_daemon_SOURCES += \
	wayland.h \
	wayland.c
endif

nexaris_notification_daemon_LDADD = $(NOTIFICATION_DAEMON_LIBS)

nexaris_notification_daemon_CFLAGS = $(WARN_CFLAGS)

nexaris_notification_daemon_built_sources =	\
	mnd-dbus-generated.h	\
	mnd-dbus-generated.c	\
	$(NULL)

$(nexaris_notification_daemon_built_sources) : Makefile.am $(srcdir)/notificationdaemon.xml
	$(AM_V_GEN) gdbus-codegen \
		--interface-prefix org.freedesktop. \
		--c-namespace NotifyDaemon \
		--generate-c-code mnd-dbus-generated \
		$(srcdir)/notificationdaemon.xml

AM_CPPFLAGS = \
	-I$(top_srcdir) \
	-I$(top_srcdir)/src/common \
	$(NOTIFICATION_DAEMON_CFLAGS) \
	-DENGINES_DIR=\"$(libdir)/nexaris-notification-daemon/engines\"

EXTRA_DIST = notificationdaemon.xml
DISTCLEANFILES = \
	$(nexaris_notification_daemon_built_sources)

-include $(top_srcdir)/git.mk
