NULL =

AM_CPPFLAGS =					\
	-I$(srcdir)				\
	-I$(top_srcdir)				\
	-DWEATHER_RESOURCE_PATH=\""/org/nexaris/nexaris-applets/nexarisweather/"\" \
	$(Nexaris_APPLETS4_CFLAGS)			\
	$(LIBNOTIFY_CFLAGS)			\
	$(LIBNEXARISWEATHER_CFLAGS)		\
	${WARN_CFLAGS}

BUILT_SOURCES =			\
	nexarisweather-resources.c	\
	nexarisweather-resources.h	\
	$(NULL)
APPLET_SOURCES =					\
	nexarisweather.h					\
	main.c						\
	nexarisweather-about.c nexarisweather-about.h		\
	nexarisweather-pref.c nexarisweather-pref.h		\
	nexarisweather-dialog.c nexarisweather-dialog.h	\
	nexarisweather-applet.c nexarisweather-applet.h	\
	$(NULL)

APPLET_LIBS =			\
	$(LIBNOTIFY_LIBS) 	\
	$(Nexaris_APPLETS4_LIBS)	\
	$(Nexaris_LIBS2_LIBS)	\
	$(LIBNEXARISWEATHER_LIBS)	\
	$(NULL)

if ENABLE_IN_PROCESS
pkglib_LTLIBRARIES = libnexaris-weather-applet.la
nodist_libnexaris-weather_applet_la_SOURCES = $(BUILT_SOURCES)
libnexaris-weather_applet_la_SOURCES = $(APPLET_SOURCES)
libnexaris-weather_applet_la_CFLAGS = $(AM_CFLAGS)
libnexaris-weather_applet_la_LDFLAGS = -module -avoid-version
libnexaris-weather_applet_la_LIBADD = $(APPLET_LIBS)
else !ENABLE_IN_PROCESS
libexec_PROGRAMS = nexarisweather-applet
nodist_nexarisweather_applet_SOURCES = $(BUILT_SOURCES)
nexarisweather_applet_SOURCES = $(APPLET_SOURCES)
nexarisweather_applet_CFLAGS = $(AM_CFLAGS)
nexarisweather_applet_LDADD = $(APPLET_LIBS)
endif !ENABLE_IN_PROCESS

nexarisweather-resources.c: ../data/nexarisweather-resources.gresource.xml $(shell $(GLIB_COMPILE_RESOURCES) --sourcedir=$(srcdir)/../data/ --generate-dependencies $(srcdir)/../data/nexarisweather-resources.gresource.xml)
	$(AM_V_GEN)$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/../data/ --generate --c-name nexarisweather $<

nexarisweather-resources.h: ../data/nexarisweather-resources.gresource.xml $(shell $(GLIB_COMPILE_RESOURCES) --sourcedir=$(srcdir)/../data/ --generate-dependencies $(srcdir)/../data/nexarisweather-resources.gresource.xml)
	$(AM_V_GEN)$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/../data/ --generate --c-name nexarisweather $<

CLEANFILES =			\
	$(BUILT_SOURCES)

-include $(top_srcdir)/git.mk
