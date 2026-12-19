NULL =

msd_gschemas_in = \
	org.nexaris.applications-at.gschema.xml.in \
	org.nexaris.font-rendering.gschema.xml.in \
	org.nexaris.peripherals-keyboard.gschema.xml.in \
	org.nexaris.peripherals-mouse.gschema.xml.in \
	org.nexaris.peripherals-smartcard.gschema.xml.in \
	org.nexaris.peripherals-touchpad.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.a11y-keyboard.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.a11y-settings.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.background.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.clipboard.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.datetime.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.housekeeping.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.keybindings.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.keyboard.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.media-keys.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.mpris.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.mouse.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.rfkill.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.smartcard.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.sound.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.typing-break.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.xrandr.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.xrdb.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.xsettings.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.wlrandr.gschema.xml.in \
	org.nexaris.SettingsDaemon.plugins.gschema.xml.in \
	$(NULL)

gsettings_SCHEMAS = $(msd_gschemas_in:.xml.in=.xml)

@GSETTINGS_RULES@

desktopdir = $(sysconfdir)/xdg/autostart
desktop_in_files = nexaris-settings-daemon.desktop.in
desktop_DATA = $(desktop_in_files:.desktop.in=.desktop)

$(desktop_DATA): $(desktop_in_files)
	$(AM_V_GEN) $(MSGFMT) --desktop --template $< -d $(top_srcdir)/po -o $@

servicedir = $(datadir)/dbus-1/services
service_in_files = org.nexaris.SettingsDaemon.service.in
service_DATA = $(service_in_files:.service.in=.service)

org.nexaris.SettingsDaemon.service: org.nexaris.SettingsDaemon.service.in Makefile
	$(AM_V_GEN) sed -e "s|\@libexecdir\@|$(libexecdir)|" $< > $@

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = nexaris-settings-daemon.pc

man_MANS = \
	nexaris-settings-daemon.1 \
	msd-datetime-mechanism.1 \
	msd-locate-pointer.1

#disabled until we support it
xmldir = @Nexaris_KEYBINDINGS_KEYSDIR@
xml_in_files = 50-accessibility.xml.in
xml_DATA = $(xml_in_files:.xml.in=.xml)

$(xml_DATA): $(xml_in_files)
	$(AM_V_GEN) GETTEXTDATADIR=$(top_srcdir) $(MSGFMT) --xml --template $< -d $(top_srcdir)/po -o $@

EXTRA_DIST = 				\
	$(msd_gschemas_in)		\
	$(service_in_files)		\
	$(desktop_in_files)		\
	$(xml_in_files)			\
	nexaris-settings-daemon.pc.in	\
	$(man_MANS)				\
	$(NULL)

DISTCLEANFILES = 			\
	$(gsettings_SCHEMAS)			\
	$(service_DATA)			\
	$(desktop_DATA)			\
	$(xml_DATA)			\
	$(NULL)

MAINTAINERCLEANFILES =			\
	*~				\
	Makefile.in

-include $(top_srcdir)/git.mk
