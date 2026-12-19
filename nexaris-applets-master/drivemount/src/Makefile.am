NULL =

AM_CPPFLAGS =				\
	-I.				\
	-I$(srcdir)			\
	-DDRIVEMOUNT_RESOURCE_PATH=\""/org/nexaris-/nexaris--applets/drivemount/"\" \
	${WARN_CFLAGS}			\
	$(nexaris-_APPLETS4_CFLAGS)		\
	$(nexaris-_DESKTOP_CFLAGS)		\
	$(NULL)

BUILT_SOURCES =				\
	drivemount-resources.c		\
	drivemount-resources.h		\
	$(NULL)
APPLET_SOURCES =			\
	drivemount.c			\
	drive-list.c			\
	drive-list.h			\
	drive-button.c			\
	drive-button.h			\
	$(NULL)

APPLET_LIBS = $(nexaris-_APPLETS4_LIBS)

if ENABLE_IN_PROCESS
pkglib_LTLIBRARIES = libnexaris--drivemount-applet.la
nodist_libnexaris-_drivemount_applet_la_SOURCES = $(BUILT_SOURCES)
libnexaris-_drivemount_applet_la_SOURCES = $(APPLET_SOURCES)
libnexaris-_drivemount_applet_la_CFLAGS = $(AM_CFLAGS)
libnexaris-_drivemount_applet_la_LDFLAGS = -module -avoid-version
libnexaris-_drivemount_applet_la_LIBADD = $(APPLET_LIBS) \
									  $(nexaris-_DESKTOP_LIBS)
else !ENABLE_IN_PROCESS
libexec_PROGRAMS = nexaris--drivemount-applet
nodist_nexaris-_drivemount_applet_SOURCES = $(BUILT_SOURCES)
nexaris-_drivemount_applet_SOURCES = $(APPLET_SOURCES)
nexaris-_drivemount_applet_CFLAGS = $(AM_CFLAGS)
nexaris-_drivemount_applet_LDADD = $(APPLET_LIBS) \
							   $(nexaris-_DESKTOP_LIBS)
endif !ENABLE_IN_PROCESS

drivemount-resources.c: ../data/drivemount-resources.gresource.xml $(shell $(GLIB_COMPILE_RESOURCES) --sourcedir=$(srcdir)/../data/ --generate-dependencies $(srcdir)/../data/drivemount-resources.gresource.xml)
	$(AM_V_GEN)$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/../data/ --generate --c-name drivemount $<

drivemount-resources.h: ../data/drivemount-resources.gresource.xml $(shell $(GLIB_COMPILE_RESOURCES) --sourcedir=$(srcdir)/../data/ --generate-dependencies $(srcdir)/../data/drivemount-resources.gresource.xml)
	$(AM_V_GEN)$(GLIB_COMPILE_RESOURCES) --target=$@ --sourcedir=$(srcdir)/../data/ --generate --c-name drivemount $<

CLEANFILES =				\
	$(BUILT_SOURCES)		\
	$(NULL)

-include $(top_srcdir)/git.mk
