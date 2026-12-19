NULL =

AM_CPPFLAGS =							\
	-I$(top_srcdir)						\
	$(GLIB_CFLAGS)						\
	$(NULL)

noinst_PROGRAMS = nexarismixer-monitor

nexarismixer_monitor_SOURCES = monitor.c

nexarismixer_monitor_CFLAGS =					\
	$(WARN_CFLAGS)						\
	$(NULL)

nexarismixer_monitor_LDADD =                                       \
	$(GLIB_LIBS)                                            \
	$(top_builddir)/libnexaris-mixer/libnexaris-mixer.la

EXTRA_DIST = monitor.c

-include $(top_srcdir)/git.mk
