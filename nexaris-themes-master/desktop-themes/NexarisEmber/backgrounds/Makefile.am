backgrounddir = $(datadir)/backgrounds/nexaris/NexarisEmber

background_DATA = NexarisEmber.jpg

metadatadir = $(datadir)/nexaris-background-properties
metadata_in_files = nexaris-ember.xml.in
metadata_DATA = $(metadata_in_files:.xml.in=.xml)

$(metadata_DATA): $(metadata_in_files)
	$(AM_V_GEN) GETTEXTDATADIR=$(top_srcdir) $(MSGFMT) --xml --template $< -d $(top_srcdir)/po -o $@

nexaris-ember.xml.in: nexaris-ember.xml.in.in Makefile
	$(AM_V_GEN) sed -e 's|%%datadir%%|$(datadir)|g' < $(srcdir)/nexaris-ember.xml.in.in > nexaris-ember.xml.in.tmp \
	&& mv nexaris-ember.xml.in.tmp nexaris-ember.xml.in

noinst_DATA = nexaris-ember.xml.in
CLEANFILES = nexaris-ember.xml nexaris-ember.xml.in

EXTRA_DIST = \
	$(background_DATA) \
	nexaris-ember.xml.in.in
