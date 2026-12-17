NULL =

lib_LTLIBRARIES = libnexaris-mixer.la

AM_CPPFLAGS =							\
	-I$(top_srcdir)						\
	-I$(top_srcdir)/libnexaris-mixer				\
	-DG_LOG_DOMAIN=\"libnexaris-mixer\"				\
	-DLIBNexarisMIXER_BACKEND_DIR=\"$(libdir)/libnexaris-mixer\"	\
	$(GLIB_CFLAGS)						\
	$(NULL)

libnexaris_mixer_includedir = $(includedir)/nexaris-mixer/libnexaris-mixer

libnexaris_mixer_include_HEADERS =                                  \
	nexarismixer.h                                             \
	nexarismixer-app-info.h                                    \
	nexarismixer-context.h                                     \
	nexarismixer-device.h                                      \
	nexarismixer-device-switch.h                               \
	nexarismixer-enums.h                                       \
	nexarismixer-enum-types.h                                  \
	nexarismixer-stored-control.h                              \
	nexarismixer-stream.h                                      \
	nexarismixer-stream-control.h                              \
	nexarismixer-stream-switch.h                               \
	nexarismixer-stream-toggle.h                               \
	nexarismixer-switch.h                                      \
	nexarismixer-switch-option.h                               \
	nexarismixer-types.h                                       \
	nexarismixer-version.h

libnexaris_mixer_la_CFLAGS =					\
	$(WARN_CFLAGS)						\
	$(NULL)

libnexaris_mixer_la_SOURCES =                                       \
	nexarismixer.c                                             \
	nexarismixer-private.h                                     \
	nexarismixer-app-info.c                                    \
	nexarismixer-app-info-private.h                            \
	nexarismixer-backend.c                                     \
	nexarismixer-backend.h                                     \
	nexarismixer-backend-module.c                              \
	nexarismixer-backend-module.h                              \
	nexarismixer-context.c                                     \
	nexarismixer-device.c                                      \
	nexarismixer-device-switch.c                               \
	nexarismixer-enum-types.c                                  \
	nexarismixer-stored-control.c                              \
	nexarismixer-stream.c                                      \
	nexarismixer-stream-private.h                              \
	nexarismixer-stream-control.c                              \
	nexarismixer-stream-control-private.h                      \
	nexarismixer-stream-switch.c                               \
	nexarismixer-stream-toggle.c                               \
	nexarismixer-switch.c                                      \
	nexarismixer-switch-private.h                              \
	nexarismixer-switch-option.c                               \
	nexarismixer-switch-option-private.h

libnexaris_mixer_la_LIBADD = $(GLIB_LIBS)

libnexaris_mixer_la_LDFLAGS =                                       \
	-version-info $(LT_VERSION)                             \
	-no-undefined                                           \
	-export-dynamic

-include $(top_srcdir)/git.mk
