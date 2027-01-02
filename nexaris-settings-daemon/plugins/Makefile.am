NULL =

enabled_plugins =	\
	a11y-settings	\
	background	\
	datetime	\
	dummy		\
	housekeeping	\
	keyboard	\
	media-keys	\
	mpris		\
	sound		\
	typing-break	\
	$(NULL)

# Legacy X11-only plugins remain in the source distribution but are not
# enabled in the pure-Wayland build.
x11_plugins =		\
	a11y-keyboard	\
	keybindings	\
	xrandr		\
	xrdb		\
	$(NULL)

disabled_plugins =	\
	xsettings	\
	$(NULL)

disabled_plugins += $(x11_plugins)

enabled_plugins += mouse

# Clipboard sync works on X11 and on Wayland via wlr-data-control.
if GTK4_X11
enabled_plugins += clipboard
else
if BUILD_WAYLAND
enabled_plugins += clipboard
endif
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

enabled_plugins += wlrandr

SUBDIRS = common $(enabled_plugins)
DIST_SUBDIRS = $(SUBDIRS) $(disabled_plugins)

-include $(top_srcdir)/git.mk
