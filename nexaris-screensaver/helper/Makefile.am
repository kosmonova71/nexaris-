## We require new-style dependency handling.
AUTOMAKE_OPTIONS = 1.7

noinst_LIBRARIES = libhelper-proto.a

libhelper_proto_a_CFLAGS =	\
	$(PAM_HELPER_CFLAGS) \
	-I$(top_srcdir)/src

libhelper_proto_a_SOURCES =	\
	helper_proto.h			\
	helper_proto.c

pkglibexec_PROGRAMS = nexaris-screensaver-pam-helper

nexaris_screensaver_pam_helper_CFLAGS =	\
	$(PAM_HELPER_CFLAGS) \
	-I$(top_srcdir)/src

nexaris_screensaver_pam_helper_SOURCES =	\
	pam-helper.c

nexaris_screensaver_pam_helper_LDADD =	\
	libhelper-proto.a

nexaris_screensaver_pam_helper_LDFLAGS =	\
	$(AUTH_LIBS)
