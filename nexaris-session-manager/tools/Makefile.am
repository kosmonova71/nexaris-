bin_PROGRAMS = nexaris--session-save nexaris--session-inhibit

# The nexaris--session-check-accelerated helpers are X11/GLX-only; they are
# not built on Wayland-only (no libX11) configurations.
if HAVE_X11_BUILD
libexec_PROGRAMS = \
	nexaris--session-check-accelerated \
	nexaris--session-check-accelerated-gl-helper
else
libexec_PROGRAMS =
endif

AM_CPPFLAGS =					\
	$(nexaris-_SESSION_CFLAGS)			\
	-I$(top_srcdir)/nexaris--session		\
	-DLOCALE_DIR=\""$(datadir)/locale"\"	\
	$(DISABLE_DEPRECATED_CFLAGS)

AM_CFLAGS = $(WARN_CFLAGS)

nexaris-_session_save_SOURCES =			\
	nexaris--session-save.c

nexaris-_session_save_LDADD =			\
	$(SM_LIBS)				\
	$(ICE_LIBS)				\
	$(top_builddir)/nexaris--session/libgsmutil.la \
	$(nexaris-_SESSION_LIBS)

nexaris-_session_inhibit_SOURCES =			\
	nexaris--session-inhibit.c

nexaris-_session_inhibit_CPPFLAGS =			\
	$(AM_CPPFLAGS)				\
	$(nexaris-_SESSION_CFLAGS)			\
	-DLOCALE_DIR=\""$(datadir)/locale"\"	\
	$(DISABLE_DEPRECATED_CFLAGS)

nexaris-_session_inhibit_LDADD =			\
	$(nexaris-_SESSION_LIBS)

if HAVE_GLESV2
if HAVE_X11_BUILD
libexec_PROGRAMS += nexaris--session-check-accelerated-gles-helper

nexaris-_session_check_accelerated_gles_helper_SOURCES =	\
	nexaris--session-check-accelerated-common.h		\
	nexaris--session-check-accelerated-gles-helper.c

nexaris-_session_check_accelerated_gles_helper_CPPFLAGS =	\
	-DPKGDATADIR=\""$(pkgdatadir)"\"		\
	$(AM_CPPFLAGS)					\
	$(GTK_CFLAGS)					\
	$(GLES_TEST_CFLAGS)				\
	$(X11_CFLAGS)

nexaris-_session_check_accelerated_gles_helper_LDADD =	\
	$(GLES_TEST_LIBS)				\
	$(GTK_LIBS)					\
	$(X11_LIBS)
endif
endif

nexaris-_session_check_accelerated_gl_helper_SOURCES =	\
	nexaris--session-check-accelerated-common.h		\
	nexaris--session-check-accelerated-gl-helper.c

nexaris-_session_check_accelerated_gl_helper_CPPFLAGS =	\
	-DPKGDATADIR=\""$(pkgdatadir)"\"		\
	$(AM_CPPFLAGS)					\
	$(GL_TEST_CFLAGS)				\
	$(X11_CFLAGS)

nexaris-_session_check_accelerated_gl_helper_LDADD = 	\
	$(GL_TEST_LIBS)					\
	$(X11_LIBS)

nexaris-_session_check_accelerated_SOURCES =       	\
	nexaris--session-check-accelerated-common.h	\
	nexaris--session-check-accelerated.c

nexaris-_session_check_accelerated_CPPFLAGS =	\
	-DLIBEXECDIR=\""$(libexecdir)"\"	\
	$(AM_CPPFLAGS)				\
	$(GTK_CFLAGS)				\
	$(GL_TEST_CFLAGS)			\
	$(X11_CPPFLAGS)

nexaris-_session_check_accelerated_LDADD =	\
	$(GTK_LIBS)			\
	$(GL_TEST_LIBS)			\
	$(X11_LIBS)

-include $(top_srcdir)/git.mk
