define generate_resources_deps
	$(shell $(GLIB_COMPILE_RESOURCES) --generate-dependencies --sourcedir $(srcdir) $(srcdir)/$(1))
endef

bin_PROGRAMS = nexaris-notification-properties

if ENABLE_APPLET
if ENABLE_IN_PROCESS
pkglib_LTLIBRARIES = libmate-notification-applet.la
else
libexec_PROGRAMS = mate-notification-applet
endif
endif
NULL =

nexaris_notification_properties_CFLAGS = \
	-I$(top_srcdir) \
	-I$(top_srcdir)/src/common \
	-I$(top_srcdir)/src/daemon \
	$(NOTIFICATION_CAPPLET_CFLAGS) \
	-DENGINES_DIR=\"$(libdir)/mate-notification-daemon/engines\" \
	-DNOTIFICATION_LOCALEDIR=\"$(datadir)/locale\" \
	$(WARN_CFLAGS) \
	$(NULL)

nexaris_notification_properties_LDADD = \
	$(NOTIFICATION_CAPPLET_LIBS) \
	$(NULL)

nexaris_notification_properties_resources_xml   = org.mate.notifications.properties.gresource.xml
nexaris_notification_properties_resources_deps  = $(call generate_resources_deps $(nexaris_notification_properties_resources_xml))
nexaris_notification_properties_resources_files = mate-notification-properties-resources.h mate-notification-properties-resources.c
$(nexaris_notification_properties_resources_files): $(nexaris_notification_properties_resources_xml) Makefile $(nexaris_notification_properties_resources_deps)
	$(AM_V_GEN) XMLLINT=$(XMLLINT) $(GLIB_COMPILE_RESOURCES) $< \
		--target $@ --sourcedir $(srcdir) --generate --c-name notification_properties
nexaris_notification_properties_SOURCES = \
	$(nexaris_notification_properties_resources_files) \
	../common/constants.h \
	mate-notification-properties.c \
	$(NULL)

man_MANS = mate-notification-properties.1

if ENABLE_APPLET
if ENABLE_IN_PROCESS

libmate_notification_applet_la_SOURCES = \
	$(mate_notification_applet_resources_files) \
	../common/constants.h \
	mate-notification-applet.c \
	mate-notification-applet-dbus.h \
	mate-notification-applet-dbus.c \
	mate-notification-applet-history.h \
	mate-notification-applet-history.c \
	$(NULL)

libmate_notification_applet_la_CFLAGS = \
	-I$(top_srcdir)/src/common \
	$(NOTIFICATION_APPLET_CFLAGS) \
	-DMATELOCALEDIR=\"$(datadir)/locale\" \
	-DRESOURCE_PATH=\""/org/mate/panel/applet/notifications/"\" \
	$(WARN_CFLAGS) \
	$(NULL)

libmate_notification_applet_la_LIBADD = \
	$(NOTIFICATION_APPLET_LIBS) \
	$(NULL)

else
mate_notification_applet_SOURCES = \
	$(mate_notification_applet_resources_files) \
	../common/constants.h \
	mate-notification-applet.c \
	mate-notification-applet-dbus.h \
	mate-notification-applet-dbus.c \
	mate-notification-applet-history.h \
	mate-notification-applet-history.c \
	$(NULL)

mate_notification_applet_CFLAGS = \
	-I$(top_srcdir)/src/common \
	$(NOTIFICATION_APPLET_CFLAGS) \
	-DMATELOCALEDIR=\"$(datadir)/locale\" \
	-DRESOURCE_PATH=\""/org/mate/panel/applet/notifications/"\" \
	$(WARN_CFLAGS) \
	$(NULL)

mate_notification_applet_LDADD = \
	$(NOTIFICATION_APPLET_LIBS) \
	$(NULL)

endif
endif

mate_notification_applet_resources_xml   = org.mate.panel.applet.notifications.gresource.xml
mate_notification_applet_resources_deps  = $(call generate_resources_deps $(mate_notification_applet_resources_xml))
mate_notification_applet_resources_files = mate-notification-applet-resources.h mate-notification-applet-resources.c
$(mate_notification_applet_resources_files): $(mate_notification_applet_resources_xml) Makefile $(mate_notification_applet_resources_deps)
	$(AM_V_GEN) XMLLINT=$(XMLLINT) $(GLIB_COMPILE_RESOURCES) $< \
		--target $@ --sourcedir $(srcdir) --generate --c-name notification_applet


BUILT_SOURCES = \
	$(nexaris_notification_properties_resources_files) \
	$(mate_notification_applet_resources_files) \
	$(NULL)

CLEANFILES = \
	$(BUILT_SOURCES) \
	$(NULL)

EXTRA_DIST = \
	$(man_MANS) \
	$(pixmap_DATA) \
	$(mate_notification_applet_resources_xml) \
	$(nexaris_notification_properties_resources_xml) \
	mate-notification-applet-menu.xml \
	mate-notification-properties.ui \
	mate-notification-applet-dbus.h \
	mate-notification-applet-history.h \
	$(NULL)

-include $(top_srcdir)/git.mk
