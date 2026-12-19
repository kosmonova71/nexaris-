icon16dir = $(datadir)/icons/hicolor/16x16/apps
icon22dir = $(datadir)/icons/hicolor/22x22/apps
icon24dir = $(datadir)/icons/hicolor/24x24/apps
icon32dir = $(datadir)/icons/hicolor/32x32/apps
icon48dir = $(datadir)/icons/hicolor/48x48/apps
iconscalabledir = $(datadir)/icons/hicolor/scalable/apps

icon16_DATA = icons/16x16/nexaris-notification-properties.png
icon22_DATA = icons/22x22/nexaris-notification-properties.png
icon24_DATA = icons/24x24/nexaris-notification-properties.png
icon32_DATA = icons/32x32/nexaris-notification-properties.png
icon48_DATA = icons/48x48/nexaris-notification-properties.png
iconscalable_DATA = icons/scalable/nexaris-notification-properties.svg

servicedir       = $(DBUS_SERVICES_DIR)
service_DATA     = org.freedesktop.nexaris.Notifications.service
service_in_files = org.freedesktop.nexaris.Notifications.service.in

# The panel applet factory only exists when the applet is built
# (ENABLE_APPLET); without it the out-of-process factory service file
# would point at a binary that is never installed.
if ENABLE_APPLET
if ENABLE_IN_PROCESS
# In-process applets are loaded directly by the panel; no factory
# service file is needed.
else
service_DATA     += org.nexaris.panel.applet.NexarisNotificationAppletFactory.service
service_in_files += org.nexaris.panel.applet.NexarisNotificationAppletFactory.service.in
endif
endif

autostartdir   = $(sysconfdir)/xdg/autostart
autostart_in_files = nexaris-notification-daemon.desktop.in
autostart_DATA = $(autostart_in_files:.desktop.in=.desktop)

$(autostart_DATA): $(autostart_in_files)
if USE_NLS
	$(AM_V_GEN) $(MSGFMT) --desktop --template $< -d $(top_srcdir)/po -o $@
else
	$(AM_V_GEN) sed '/^# Translators/d' < $< > $@
endif

if ENABLE_APPLET
appletdir        = $(datadir)/nexaris-panel/applets
applet_DATA      = org.nexaris.applets.NexarisNotificationApplet.nexaris-panel-applet
applet_in_files  = $(applet_DATA:.nexaris-panel-applet=.desktop.in)

$(applet_DATA): $(applet_in_files)
if USE_NLS
	$(AM_V_GEN) $(MSGFMT) --desktop --keyword=Name --keyword=Description --template $< -d $(top_srcdir)/po -o $@
else
	$(AM_V_GEN) cp -f $< $@
endif
endif

desktopdir       = $(datadir)/applications
desktop_DATA     = nexaris-notification-properties.desktop
desktop_in_files = $(desktop_DATA:.desktop=.desktop.in)

$(desktop_DATA): $(desktop_in_files)
if USE_NLS
	$(AM_V_GEN) $(MSGFMT) --desktop --template $< -d $(top_srcdir)/po -o $@
else
	$(AM_V_GEN) sed '/^# Translators/d' < $< > $@
endif

gsettings_SCHEMAS = org.nexaris.NotificationDaemon.gschema.xml
gsettingsschema_in_files = $(gsettings_SCHEMAS:=.in)
@GSETTINGS_RULES@

EXTRA_DIST = \
	$(autostart_in_files) \
	$(desktop_in_files) \
	$(gsettingsschema_in_files) \
	$(icon16_DATA) \
	$(icon22_DATA) \
	$(icon24_DATA) \
	$(icon32_DATA) \
	$(icon48_DATA) \
	$(iconscalable_DATA)

CLEANFILES = \
	$(autostart_DATA) \
	$(applet_DATA) \
	$(desktop_DATA) \
	$(gsettings_SCHEMAS)

DISTCLEANFILES = \
	$(applet_in_files) \
	$(service_DATA)

gtk_update_icon_cache = $(UPDATE_ICON_CACHE) -f -t $(datadir)/icons/hicolor

install-data-hook: update-icon-cache
uninstall-hook: update-icon-cache
update-icon-cache:
	@-if test -z "$(DESTDIR)" && ICON_UPDATE; then \
		echo "Updating Gtk icon cache."; \
		$(gtk_update_icon_cache); \
	else \
		echo "*** Icon cache not updated.  After (un)install, run this:"; \
		echo "***   $(gtk_update_icon_cache)"; \
	fi

-include $(top_srcdir)/git.mk
