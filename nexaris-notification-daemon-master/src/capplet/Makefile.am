define generate_resources_deps
	$(shell $(GLIB_COMPILE_RESOURCES) --generate-dependencies --sourcedir $(srcdir) $(srcdir)/$(1))
endef

bin_PROGRAMS = nexaris-notification-properties

if ENABLE_APPLET
if ENABLE_IN_PROCESS
pkglib_LTLIBRARIES = libnexaris-notification-applet.la
else
libexec_PROGRAMS = nexaris-notification-applet
endif
endif
NULL =

nexaris_notification_properties_CFLAGS = \
	-I$(top_srcdir) \
	-I$(top_srcdir)/src/common \
	-I$(top_srcdir)/src/daemon \
	$(NOTIFICATION_CAPPLET_CFLAGS) \
	-DENGINES_DIR=\"$(libdir)/nexaris-notification-daemon/engines\" \
	-DNOTIFICATION_LOCALEDIR=\"$(datadir)/locale\" \
	$(WARN_CFLAGS) \
	$(NULL)

nexaris_notification_properties_LDADD = \
	$(NOTIFICATION_CAPPLET_LIBS) \
	$(NULL)

nexaris_notification_properties_resources_xml   = org.nexaris.notifications.properties.gresource.xml
nexaris_notification_properties_resources_deps  = $(call generate_resources_deps $(nexaris_notification_properties_resources_xml))
nexaris_notification_properties_resources_files = nexaris-notification-properties-resources.h nexaris-notification-properties-resources.c
$(nexaris_notification_properties_resources_files): $(nexaris_notification_properties_resources_xml) Makefile $(nexaris_notification_properties_resources_deps)
	$(AM_V_GEN) XMLLINT=$(XMLLINT) $(GLIB_COMPILE_RESOURCES) $< \
		--target $@ --sourcedir $(srcdir) --generate --c-name notification_properties
nexaris_notification_properties_SOURCES = \
	$(nexaris_notification_properties_resources_files) \
	../common/constants.h \
	nexaris-notification-properties.c \
	$(NULL)

man_MANS = nexaris-notification-properties.1

if ENABLE_APPLET
if ENABLE_IN_PROCESS

libnexaris_notification_applet_la_SOURCES = \
	$(nexaris_notification_applet_resources_files) \
	../common/constants.h \
	nexaris-notification-applet.c \
	nexaris-notification-applet-dbus.h \
	nexaris-notification-applet-dbus.c \
	nexaris-notification-applet-history.h \
	nexaris-notification-applet-history.c \
	$(NULL)

libnexaris_notification_applet_la_CFLAGS = \
	-I$(top_srcdir)/src/common \
	$(NOTIFICATION_APPLET_CFLAGS) \
	-DNEXARISLOCALEDIR=\"$(datadir)/locale\" \
	-DRESOURCE_PATH=\""/org/nexaris/panel/applet/notifications/"\" \
	$(WARN_CFLAGS) \
	$(NULL)

libnexaris_notification_applet_la_LIBADD = \
	$(NOTIFICATION_APPLET_LIBS) \
	$(NULL)

else
nexaris_notification_applet_SOURCES = \
	$(nexaris_notification_applet_resources_files) \
	../common/constants.h \
	nexaris-notification-applet.c \
	nexaris-notification-applet-dbus.h \
	nexaris-notification-applet-dbus.c \
	nexaris-notification-applet-history.h \
	nexaris-notification-applet-history.c \
	$(NULL)

nexaris_notification_applet_CFLAGS = \
	-I$(top_srcdir)/src/common \
	$(NOTIFICATION_APPLET_CFLAGS) \
	-DNEXARISLOCALEDIR=\"$(datadir)/locale\" \
	-DRESOURCE_PATH=\""/org/nexaris/panel/applet/notifications/"\" \
	$(WARN_CFLAGS) \
	$(NULL)

nexaris_notification_applet_LDADD = \
	$(NOTIFICATION_APPLET_LIBS) \
	$(NULL)

endif
endif

nexaris_notification_applet_resources_xml   = org.nexaris.panel.applet.notifications.gresource.xml
nexaris_notification_applet_resources_deps  = $(call generate_resources_deps $(nexaris_notification_applet_resources_xml))
nexaris_notification_applet_resources_files = nexaris-notification-applet-resources.h nexaris-notification-applet-resources.c
$(nexaris_notification_applet_resources_files): $(nexaris_notification_applet_resources_xml) Makefile $(nexaris_notification_applet_resources_deps)
	$(AM_V_GEN) XMLLINT=$(XMLLINT) $(GLIB_COMPILE_RESOURCES) $< \
		--target $@ --sourcedir $(srcdir) --generate --c-name notification_applet


BUILT_SOURCES = \
	$(nexaris_notification_properties_resources_files) \
	$(nexaris_notification_applet_resources_files) \
	$(NULL)

CLEANFILES = \
	$(BUILT_SOURCES) \
	$(NULL)

EXTRA_DIST = \
	$(man_MANS) \
	$(pixmap_DATA) \
	$(nexaris_notification_applet_resources_xml) \
	$(nexaris_notification_properties_resources_xml) \
	nexaris-notification-applet-menu.xml \
	nexaris-notification-properties.ui \
	nexaris-notification-applet-dbus.h \
	nexaris-notification-applet-history.h \
	$(NULL)

-include $(top_srcdir)/git.mk
