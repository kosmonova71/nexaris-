NULL =

AM_CPPFLAGS =						\
	-I.						\
	-I$(srcdir) 					\
	$(nexaris-_APPLETS4_CFLAGS)				\
	-I$(includedir) 				\
	-DGEYES_THEMES_DIR=\""$(pkgdatadir)/geyes/"\"	\
	-DGEYES_RESOURCE_PATH=\""/org/nexaris-/nexaris--applets/eyes/"\" \
	${WARN_CFLAGS}

BUILT_SOURCES = geyes-resources.c geyes-resources.h
APPLET_SOURCES =		\
	geyes.c			\
	geyes.h			\
	themes.c		\
	$(NULL)
APPLET_LIBS =			\
	$(nexaris-_APPLETS4_LIBS)	\
	-lm

if ENABLE_IN_PROCESS
pkglib_LTLIBRARIES = libnexaris--geyes-applet.la
nodist_libnexaris-_geyes_applet_la_SOURCES = $(BUILT_SOURCES)
libnexaris-_geyes_applet_la_SOURCES = $(APPLET_SOURCES)
libnexaris-_geyes_applet_la_CFLAGS = $(AM_CFLAGS)
libnexaris-_geyes_applet_la_LDFLAGS = -module -avoid-version
libnexaris-_geyes_applet_la_LIBADD = $(APPLET_LIBS)
else !ENABLE_IN_PROCESS
libexec_PROGRAMS = nexaris--geyes-applet
nodist_nexaris-_geyes_applet_SOURCES = $(BUILT_SOURCES)
nexaris-_geyes_applet_SOURCES = $(APPLET_SOURCES)
nexaris-_geyes_applet_CFLAGS = $(AM_CFLAGS)
nexaris-_geyes_applet_LDADD = $(APPLET_LIBS)
endif !ENABLE_IN_PROCESS

geyes-resources.c: $(srcdir)/../data/geyes-resources.gresource.xml $(shell $(GLIB_COMPILE_RESOURCES) --sourcedir=$(srcdir)/../data --generate-dependencies $(srcdir)/../data/geyes-resources.gresource.xml)
	$(AM_V_GEN)$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/../data --generate --c-name eyes $<

geyes-resources.h: $(srcdir)/../data/geyes-resources.gresource.xml $(shell $(GLIB_COMPILE_RESOURCES) --sourcedir=$(srcdir)/../data --generate-dependencies $(srcdir)/../data/geyes-resources.gresource.xml)
	$(AM_V_GEN)$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/../data --generate --c-name eyes $<

CLEANFILES =			\
	$(BUILT_SOURCES)	\
	$(NULL)

-include $(top_srcdir)/git.mk
