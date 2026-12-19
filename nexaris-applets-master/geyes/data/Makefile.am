NULL =

applet_in_files = org.nexaris-.applets.GeyesApplet.nexaris--panel-applet.desktop.in
service_in_files = org.nexaris-.panel.applet.GeyesAppletFactory.service.in
gschema_in_files = org.nexaris-.panel.applet.geyes.gschema.xml.in

if ENABLE_IN_PROCESS
APPLET_LOCATION = $(pkglibdir)/libnexaris--geyes-applet.so
else !ENABLE_IN_PROCESS
APPLET_LOCATION = $(libexecdir)/nexaris--geyes-applet
endif !ENABLE_IN_PROCESS

appletdir       = $(datadir)/nexaris--panel/applets
applet_DATA     = $(applet_in_files:.nexaris--panel-applet.desktop.in=.nexaris--panel-applet)

$(applet_in_files): $(applet_in_files).in Makefile
	$(AM_V_GEN)sed \
            -e "s|\@APPLET_LOCATION\@|$(APPLET_LOCATION)|" \
            -e "s|\@APPLET_IN_PROCESS\@|$(APPLET_IN_PROCESS)|" \
            -e "s|\@VERSION\@|$(PACKAGE_VERSION)|" \
            $< > $@

$(applet_DATA): $(applet_in_files) Makefile
	$(AM_V_GEN) $(MSGFMT) --desktop --keyword=Name --keyword=Description --template $< -d $(top_srcdir)/po -o $@

if !ENABLE_IN_PROCESS
servicedir       = $(datadir)/dbus-1/services
service_DATA     = $(service_in_files:.service.in=.service)

$(service_DATA): $(service_in_files) Makefile
	$(AM_V_GEN)sed \
            -e "s|\@APPLET_LOCATION\@|$(APPLET_LOCATION)|" \
            $< > $@
endif !ENABLE_IN_PROCESS

gsettings_SCHEMAS = $(gschema_in_files:.xml.in=.xml)
@GSETTINGS_RULES@

CLEANFILES = \
	$(applet_DATA)			\
	$(applet_in_files)		\
	$(service_DATA)			\
	$(gsettings_SCHEMAS)		\
	*.gschema.valid			\
	$(NULL)

EXTRA_DIST = \
	geyes-applet-menu.xml		\
	geyes-resources.gresource.xml	\
	themes.ui			\
	$(applet_in_files).in		\
	$(service_in_files)		\
	$(gschema_in_files)	\
	$(NULL)

-include $(top_srcdir)/git.mk
