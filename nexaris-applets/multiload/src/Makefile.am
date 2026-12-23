NULL =

AM_CPPFLAGS = \
	-I$(srcdir) \
	-DMULTILOAD_RESOURCE_PATH=\""/org/nexaris/nexaris-applets/multiload/"\" \
	$(Nexaris_APPLETS4_CFLAGS) \
	$(GTOP_APPLETS_CFLAGS) \
	$(GIO_CFLAGS) \
	${WARN_CFLAGS}

BUILT_SOURCES = \
	multiload-resources.c \
	multiload-resources.h \
	$(NULL)
APPLET_SOURCES = \
	global.h \
	linux-proc.h \
	load-graph.h \
	linux-proc.c \
	load-graph.c \
	main.c \
	properties.c \
	netspeed.c netspeed.h \
	autoscaler.c \
	autoscaler.h \
	$(NULL)

APPLET_LIBS = \
	$(Nexaris_APPLETS4_LIBS) \
	$(GTOP_APPLETS_LIBS) \
	$(GIO_LIBS) \
	-lm

if ENABLE_IN_PROCESS
pkglib_LTLIBRARIES = libnexaris-multiload-applet.la
nodist_libnexaris_multiload_applet_la_SOURCES = $(BUILT_SOURCES)
libnexaris_multiload_applet_la_SOURCES = $(APPLET_SOURCES)
libnexaris_multiload_applet_la_CFLAGS = $(AM_CFLAGS)
libnexaris_multiload_applet_la_LDFLAGS = -module -avoid-version
libnexaris_multiload_applet_la_LIBADD = $(APPLET_LIBS)
else !ENABLE_IN_PROCESS
libexec_PROGRAMS = nexaris-multiload-applet
nodist_nexaris_multiload_applet_SOURCES = $(BUILT_SOURCES)
nexaris_multiload_applet_SOURCES = $(APPLET_SOURCES)
nexaris_multiload_applet_CFLAGS = $(AM_CFLAGS)
nexaris_multiload_applet_LDADD = $(APPLET_LIBS)
endif !ENABLE_IN_PROCESS

multiload-resources.c: $(srcdir)/../data/multiload-resources.gresource.xml $(shell $(GLIB_COMPILE_RESOURCES) --sourcedir=$(srcdir)/../data --generate-dependencies $(srcdir)/../data/multiload-resources.gresource.xml)
	$(AM_V_GEN)$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/../data --generate --c-name multiload $<

multiload-resources.h: $(srcdir)/../data/multiload-resources.gresource.xml $(shell $(GLIB_COMPILE_RESOURCES) --sourcedir=$(srcdir)/../data --generate-dependencies $(srcdir)/../data/multiload-resources.gresource.xml)
	$(AM_V_GEN)$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/../data --generate --c-name multiload $<

CLEANFILES = \
	$(BUILT_SOURCES) \
	$(NULL)

-include $(top_srcdir)/git.mk
