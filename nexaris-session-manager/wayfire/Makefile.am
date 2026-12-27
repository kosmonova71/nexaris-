sessiondatadir = $(pkgdatadir)
sessiondata_DATA = wayfire.ini

wayfire.ini: wayfire.ini.in
	$(AM_V_GEN) cp $(srcdir)/wayfire.ini.in $@

bin_SCRIPTS = startnexaris-wayland nexaris-media-keys nexaris-screenshot

startnexaris-wayland: startnexaris-wayland.in Makefile
	$(AM_V_GEN) sed -e 's,[@]DEFAULT_COMPOSITOR[@],$(DEFAULT_COMPOSITOR),g' \
		-e 's,[@]pkgdatadir[@],$(pkgdatadir),g' \
		$< > $@ && chmod +x $@

waylandsessionsdir = $(datadir)/wayland-sessions
waylandsession_in_files = nexaris--wayland.desktop.in
waylandsessions_DATA = $(waylandsession_in_files:.desktop.in=.desktop)

%.desktop: %.desktop.in Makefile
if USE_NLS
	$(AM_V_GEN) $(MSGFMT) --desktop --template $< -d $(top_srcdir)/po -o $@
else
	$(AM_V_GEN) sed '/^# Translators/d' < $< > $@
endif

EXTRA_DIST =				\
	$(waylandsession_in_files)	\
	startnexaris-wayland.in		\
	nexaris-media-keys		\
	nexaris-screenshot		\
	wayfire.ini.in

CLEANFILES =				\
	$(waylandsessions_DATA)		\
	startnexaris-wayland		\
	wayfire.ini

-include $(top_srcdir)/git.mk
