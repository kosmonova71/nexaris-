NULL =

backenddir = $(libdir)/libnexaris-mixer

backend_LTLIBRARIES = libnexaris-mixer-null.la

AM_CPPFLAGS =							\
	-I$(top_srcdir)						\
	-DG_LOG_DOMAIN=\"libnexaris-mixer-null\"			\
	$(GLIB_CFLAGS)						\
	$(NULL)

libnexaris_mixer_null_la_CFLAGS =					\
	$(WARN_CFLAGS)						\
	$(NULL)

libnexaris_mixer_null_la_SOURCES =                                  \
	null-backend.c                                          \
	null-backend.h

libnexaris_mixer_null_la_LIBADD =                                   \
	$(top_builddir)/libnexaris-mixer/libnexaris-mixer.la            \
	$(GLIB_LIBS)

libnexaris_mixer_null_la_LDFLAGS =                                  \
	-avoid-version                                          \
	-no-undefined                                           \
	-export-dynamic                                         \
	-module

-include $(top_srcdir)/git.mk
