
AUTOMAKE_OPTIONS = subdir-objects
INCLUDES = $(AM_CPPFLAGS)

MARSHALFILES = marshal.c marshal.h
BUILT_SOURCES = $(MARSHALFILES)

marshal.c: marshal.h
	 $(AM_V_GEN) $(GLIB_GENMARSHAL) --quiet --prefix=marshal $(srcdir)/marshal.list --body > marshal.c
marshal.h: marshal.list
	$(AM_V_GEN) $(GLIB_GENMARSHAL) --quiet --prefix=marshal $(srcdir)/marshal.list --header > marshal.h


bin_PROGRAMS= \
	nexaris-file-share-properties

libexec_PROGRAMS= \
	nexaris-user-share

noinst_LTLIBRARIES = libuser-share-common.la
libuser_share_common_la_SOURCES = user_share-common.c user_share-common.h

AM_CPPFLAGS= \
	-DPREFIX=\""$(prefix)"\" \
	-DBINDIR=\""$(bindir)"\" \
	-DLIBEXECDIR=\""$(libexecdir)"\" \
	-DUSER_SHARE_PROGRAM=\""$(libexecdir)/nexaris-user-share"\" \
	-DNEXARISLOCALEDIR=\""$(datadir)/locale"\" \
	-DDATADIR=\""$(datadir)/nexaris-user-share/"\" \
	-DHTTPD_CONFIG_TEMPLATE=\""$(datadir)/nexaris-user-share/dav_user_%s.conf"\" \
	-DHTTPD_PROGRAM=\""$(HTTPD)"\" \
	-DHTTPD_MODULES_PATH=\""$(MODULES_PATH)"\" \
	-I$(top_srcdir) \
	-I$(top_builddir) \
	-include $(top_srcdir)/nexarisusershare-gtk4-compat.h \
	$(EXTENSION_CFLAGS) \
	$(USER_SHARE_CFLAGS) \
	$(BLUETOOTH_CFLAGS) \
	$(USER_SHARE_CONFIG_CFLAGS) \
	$(X_CFLAGS) \
	$(WARN_CFLAGS)

nexaris_user_share_SOURCES =	\
	user_share.c		\
	user_share-private.h	\
	user_share-private.c	\
	http.c			\
	http.h			\
	$(MARSHALFILES)

nexaris_user_share_LDADD =	\
	libuser-share-common.la	\
	$(USER_SHARE_LIBS)	\
	$(SELINUX_LIBS)

if USE_BLUETOOTH
nexaris_user_share_SOURCES += \
	obexftp.c		\
	obexftp.h		\
	obexpush.c		\
	obexpush.h		\
	../../nexaris-libs/nexaris-sni/nexaris-sni-status-icon.c
nexaris_user_share_LDADD += $(BLUETOOTH_LIBS) $(DBUSMENU_LIBS)
nexaris_user_share_CPPFLAGS = $(DBUSMENU_CFLAGS) -I$(top_srcdir)/../nexaris-libs/nexaris-sni
endif

nexaris_file_share_properties_SOURCES =	\
	file-share-properties.c		\
	user_share-private.h		\
	user_share-private.c

nexaris_file_share_properties_LDADD = \
	$(USER_SHARE_CONFIG_LIBS)

caja_extensiondir = $(CAJADIR)
caja_extension_LTLIBRARIES = libcaja-user-share.la

libcaja_user_share_la_SOURCES =	\
	caja-share-bar.c			\
	caja-share-bar.h			\
	share-extension.c			\
	$(NULL)

libcaja_user_share_la_LIBADD = libuser-share-common.la $(EXTENSION_LIBS)
libcaja_user_share_la_LDFLAGS = -avoid-version -module -no-undefined

EXTRA_DIST = marshal.list

CLEANFILES = $(BUILT_SOURCES)


-include $(top_srcdir)/git.mk
