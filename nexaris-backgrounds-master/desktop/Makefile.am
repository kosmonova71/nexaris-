backgrounddir = $(datadir)/backgrounds/nexaris/desktop

background_DATA = \
	Float-into-nexaris.png \
	GreenTraditional.jpg \
	Stripes.png \
	nexaris-Stripes-Dark.png \
	nexaris-Stripes-Light.png \
	Ubuntu-nexaris-Cold-no-logo.png \
	Ubuntu-nexaris-Dark-no-logo.png \
	Ubuntu-nexaris-Radioactive-no-logo.png \
	Ubuntu-nexaris-Warm-no-logo.png

metadata_in_files = nexaris-desktop.xml.in
metadatadir = $(datadir)/nexaris-background-properties
metadata_DATA = $(metadata_in_files:.xml.in=.xml)

$(metadata_DATA): $(metadata_in_files)
	$(AM_V_GEN) GETTEXTDATADIR=$(top_srcdir) $(MSGFMT) --xml --template $< -d $(top_srcdir)/po -o $@

noinst_DATA = nexaris-desktop.xml.in
CLEANFILES = nexaris-desktop.xml nexaris-desktop.xml.in

EXTRA_DIST = \
	$(background_DATA) \
	nexaris-desktop.xml.in.in \
	meson.build

nexaris-desktop.xml.in: nexaris-desktop.xml.in.in Makefile
	$(AM_V_GEN)sed -e 's^\@datadir\@^$(datadir)^g' < $(srcdir)/nexaris-desktop.xml.in.in > nexaris-desktop.xml.in.tmp \
	&& mv nexaris-desktop.xml.in.tmp nexaris-desktop.xml.in

MAINTAINERCLEANFILES = \
	Makefile.in

-include $(top_srcdir)/git.mk
