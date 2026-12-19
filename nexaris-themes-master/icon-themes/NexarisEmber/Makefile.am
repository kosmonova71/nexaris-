indexthemedir = $(datadir)/icons/NexarisEmber
iconsdir = $(datadir)/icons/NexarisEmber

indextheme_DATA = index.theme
indextheme_in_files = $(indextheme_DATA:.theme=.theme.in)

%.theme: %.theme.in
if USE_NLS
	$(AM_V_GEN) $(MSGFMT) --desktop --template $< -d $(top_srcdir)/po -o $@
else
	$(AM_V_GEN) cp -f $< $@
endif

nobase_icons_DATA = \
	16x16/places/start-here.png \
	22x22/places/start-here.png \
	24x24/places/start-here.png \
	32x32/places/start-here.png \
	48x48/places/start-here.png \
	64x64/places/start-here.png

CLEANFILES = index.theme
EXTRA_DIST = $(indextheme_in_files) $(nobase_icons_DATA)
