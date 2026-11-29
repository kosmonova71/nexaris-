NULL =

enabled_plugins =	\
	a11y-settings	\
	background	\
	datetime	\
	dummy		\
	housekeeping	\
	media-keys	\
	mpris		\
	sound		\
	typing-break	\
	$(NULL)

# X11-only plugins: key grabbing, XKB layouts, XRandR, Xresources, XSETTINGS,
# clipboard sync and pointer acceleration all require an X11 display.
x11_plugins =		\
	a11y-keyboard	\
	clipboard	\
	keybindings	\
	keyboard	\
	mouse		\
	xrandr		\
	xrdb		\
	xsettings	\
	$(NULL)

disabled_plugins = $(NULL)

if GTK4_X11
enabled_plugins += $(x11_plugins)
else
disabled_plugins += $(x11_plugins)
endif

if SMARTCARD_SUPPORT
enabled_plugins += smartcard
else
disabled_plugins += smartcard
endif

if BUILD_RFKILL
enabled_plugins += rfkill
else
disabled_plugins += rfkill
endif

# wlrandr is GTK3-only (GtkMenu/GtkStatusIcon UI + appindicator tray);
# not built in the GTK4 tree. Source kept for a future GTK4 port.
disabled_plugins += wlrandr

SUBDIRS = common $(enabled_plugins)
DIST_SUBDIRS = $(SUBDIRS) $(disabled_plugins)

-include $(top_srcdir)/git.mk
