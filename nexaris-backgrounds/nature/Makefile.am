backgrounddir = $(datadir)/backgrounds/nexaris/nature

background_DATA =\
	Aqua.jpg \
	Blinds.jpg \
	Dune.jpg \
	FreshFlower.jpg \
	Garden.jpg \
	GreenMeadow.jpg \
	LadyBird.jpg \
	RainDrops.jpg \
	Storm.jpg \
	TwoWings.jpg \
	Wood.jpg \
	YellowFlower.jpg

metadata_in_files = nexaris-nature.xml.in
metadatadir = $(datadir)/nexaris-background-properties
metadata_DATA = $(metadata_in_files:.xml.in=.xml)

$(metadata_DATA): $(metadata_in_files)
	$(AM_V_GEN) GETTEXTDATADIR=$(top_srcdir) $(MSGFMT) --xml --template $< -d $(top_srcdir)/po -o $@

noinst_DATA = nexaris-nature.xml.in
CLEANFILES = nexaris-nature.xml nexaris-nature.xml.in

EXTRA_DIST = \
	$(background_DATA) \
	nexaris-nature.xml.in.in \
	meson.build

nexaris-nature.xml.in: nexaris-nature.xml.in.in Makefile
	$(AM_V_GEN)sed -e 's^\@datadir\@^$(datadir)^g' < $(srcdir)/nexaris-nature.xml.in.in > nexaris-nature.xml.in.tmp \
	&& mv nexaris-nature.xml.in.tmp nexaris-nature.xml.in

MAINTAINERCLEANFILES = \
	Makefile.in

-include $(top_srcdir)/git.mk
