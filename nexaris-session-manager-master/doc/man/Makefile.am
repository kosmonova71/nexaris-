XSLTPROC_FLAGS = \
	--nonet \
	--stringparam man.output.quietly 1 \
	--stringparam funcsynopsis.style ansi \
	--stringparam man.th.extra1.suppress 1 \
	--stringparam man.authors.section.enabled 0 \
	--stringparam man.copyright.section.enabled 0

.xml.1:
	$(AM_V_GEN) $(XSLTPROC) $(XSLTPROC_FLAGS) http://docbook.sourceforge.net/release/xsl/current/manpages/docbook.xsl $<

man_MANS =				\
	nexaris-session.1			\
	nexaris-session-properties.1	\
	nexaris-session-save.1		\
	nexaris-wm.1			\
	nexaris-session-inhibit.1

EXTRA_DIST =				\
	nexaris-session-inhibit.xml	\
	$(man_MANS)

CLEANFILES =				\
	nexaris-session-inhibit.1

-include $(top_srcdir)/git.mk
