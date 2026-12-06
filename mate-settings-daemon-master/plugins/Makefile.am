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

# X11-only plugins: key grabbing, XKB layouts, XRandR, Xresources and
# XSETTINGS require an X11 display.  Pointer/keyboard acceleration is
# handled through the Wayfire IPC bridge, so keyboard and mouse also
# run on Wayland sessions.
x11_plugins =		\
	a11y-keyboard	\
	keybindings	\
	xrandr		\
	xrdb		\
	xsettings	\
	$(NULL)

# Wayland-capable plugins that still require the GTK4 X11 backend at
# build time for their X11 code paths.
build_x11_plugins =	\
	mouse		\
	$(NULL)

disabled_plugins = $(NULL)

if GTK4_X11
enabled_plugins += $(x11_plugins)
enabled_plugins += $(build_x11_plugins)
else
disabled_plugins += $(x11_plugins)
disabled_plugins += $(build_x11_plugins)
endif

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
