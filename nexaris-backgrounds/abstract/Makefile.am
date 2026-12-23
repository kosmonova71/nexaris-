backgrounddir = $(datadir)/backgrounds/nexaris/abstract

background_DATA = \
	Arc-Colors-Transparent-Wallpaper.png \
	Flow.png \
	Gulp.png \
	Silk.png \
	Spring.png \
	Waves.png \
	Elephants.jpg \
	Elephants_3840x2160.jpg \
	Elephants_5640x3172.jpg

metadata_in_files = nexaris-abstract.xml.in
metadatadir = $(datadir)/nexaris-background-properties
metadata_DATA = $(metadata_in_files:.xml.in=.xml)

$(metadata_DATA): $(metadata_in_files)
	$(AM_V_GEN) GETTEXTDATADIR=$(top_srcdir) $(MSGFMT) --xml --template $< -d $(top_srcdir)/po -o $@

noinst_DATA = nexaris-abstract.xml.in
CLEANFILES = nexaris-abstract.xml nexaris-abstract.xml.in

EXTRA_DIST = \
	$(background_DATA) \
	nexaris-abstract.xml.in.in \
	meson.build

nexaris-abstract.xml.in: nexaris-abstract.xml.in.in Makefile
	$(AM_V_GEN)sed -e 's^\@datadir\@^$(datadir)^g' < $(srcdir)/nexaris-abstract.xml.in.in > nexaris-abstract.xml.in.tmp \
	&& mv nexaris-abstract.xml.in.tmp nexaris-abstract.xml.in

MAINTAINERCLEANFILES = \
	Makefile.in

-include $(top_srcdir)/git.mk
