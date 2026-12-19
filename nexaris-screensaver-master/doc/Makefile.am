NULL =

SPEC_XML_FILES =			\
	nexaris-screensaver.xml		\
	dbus-interface.xml		\
	$(NULL)

if DOCBOOK_DOCS_ENABLED

htmldocdir = $(DOCDIR)
htmldoc_DATA = nexaris-screensaver.html

nexaris-screensaver.html : dbus-interface.xml
	$(XMLTO) html-nochunks -m config.xsl nexaris-screensaver.xml

endif # DOCBOOK_DOCS_ENABLED

EXTRA_DIST =				\
	nexaris-screensaver.xml.in	\
	config.xsl			\
	docbook.css			\
	$(SPEC_XML_FILES)
	$(NULL)

clean-local:
	rm -f *~
	rm -f nexaris-screensaver.html

-include $(top_srcdir)/git.mk
