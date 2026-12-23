libnexaris_desktopdir = $(includedir)/nexaris-desktop-2.0/libnexaris-desktop
libnexaris_desktop_HEADERS = \
	nexaris-desktop.h \
	nexaris-desktop-utils.h \
	nexaris-desktop-item.h \
	nexaris-dconf.h \
	nexaris-gsettings.h \
	nexaris-bg.h			\
	nexaris-bg-crossfade.h		\
	nexaris-desktop-thumbnail.h	\
	nexaris-rr.h			\
	nexaris-languages.h		\
	nexaris-rr-config.h		\
	nexaris-rr-labeler.h \
	nexaris-colorsel.h \
	nexaris-hsv.h \
	nexaris-colorseldialog.h \
	nexaris-image-menu-item.h \
	nexaris-systemd.h

lib_LTLIBRARIES = libnexaris-desktop-2.la

AM_CPPFLAGS =							\
	$(nexaris_desktop_CFLAGS)					\
	$(XLIB_CFLAGS)						\
	$(DCONF_CFLAGS)						\
	-DG_LOG_DOMAIN=\"NexarisDesktop\"				\
	-Dnexaris LOCALEDIR=\""$(localedir)\""			\
	-DPNP_IDS=\""$(PNP_IDS)"\"				\
	-DISO_CODES_PREFIX=\""$(ISO_CODES_PREFIX)"\"		\
	$(DISABLE_DEPRECATED_CFLAGS)

AM_CFLAGS = $(WARN_CFLAGS)

noinst_PROGRAMS = test-ditem test-languages

CLEANFILES =

introspection_sources = \
	nexaris-desktop-utils.c	\
	nexaris-desktop-thumbnail.c \
	nexaris-dconf.c \
	nexaris-gsettings.c \
	display-name.c		\
	nexaris-languages.c	\
	nexaris-rr-output-info.c	\
	edid-parse.c \
	nexaris-systemd.c

libnexaris_desktop_2_la_SOURCES =		\
	$(introspection_sources)	\
	nexaris-desktop-item.c		\
	nexaris-rr-private.h		\
	edid.h				\
	private.h

libnexaris_desktop_2_la_LIBADD =	\
	$(XLIB_LIBS)		\
	$(nexaris_DESKTOP_LIBS)	\
	$(DCONF_LIBS)

libnexaris_desktop_2_la_LDFLAGS = \
	-version-info $(LT_VERSION) \
	-export-symbols-regex "^nexaris_.*" \
	-no-undefined

test_LDADD = \
	libnexaris-desktop-2.la		\
	$(nexaris_DESKTOP_LIBS)

test_ditem_SOURCES = \
	test-ditem.c

test_ditem_LDADD = \
	libnexaris-desktop-2.la		\
	$(XLIB_LIBS)			\
	$(nexaris_DESKTOP_LIBS)

test_languages_SOURCES = test-languages.c

test_languages_LDADD = \
	libnexaris-desktop-2.la		\
	$(nexaris_DESKTOP_LIBS)

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = nexaris-desktop-2.0.pc

if USE_INTERNAL_PNP_IDS
pnpdatadir = $(datadir)/libnexaris-desktop
pnpdata_DATA = pnp.ids
endif
pnpdata_DATA_dist = pnp.ids

if HAVE_SYSTEMD
AM_CPPFLAGS += $(SYSTEMD_CFLAGS)
libnexaris_desktop_2_la_LIBADD += $(SYSTEMD_LIBS)
endif

check:
	test -s $(top_srcdir)/libnexaris-desktop/pnp.ids

-include $(INTROSPECTION_MAKEFILE)
INTROSPECTION_GIRS =
INTROSPECTION_SCANNER_ARGS = --add-include-path=$(srcdir) --warn-all
INTROSPECTION_COMPILER_ARGS = --includedir=$(srcdir)

if HAVE_INTROSPECTION

NexarisDesktop-2.0.gir: libnexaris-desktop-2.la
NexarisDesktop_2_0_gir_INCLUDES = GObject-2.0 Gtk-3.0
NexarisDesktop_2_0_gir_PACKAGES = gdk-pixbuf-2.0 glib-2.0 gobject-2.0 gio-2.0 gtk4
NexarisDesktop_2_0_gir_CFLAGS = -Dnexaris_DESKTOP_USE_UNSTABLE_API -I$(top_srcdir)
NexarisDesktop_2_0_gir_LIBS = libnexaris-desktop-2.la
NexarisDesktop_2_0_gir_FILES = $(introspection_sources) $(libnexaris_desktop_HEADERS)
NexarisDesktop_2_0_gir_SCANNERFLAGS = --identifier-prefix=nexaris  --symbol-prefix=nexaris_
INTROSPECTION_SCANNER_ARGS += $(patsubst %,--c-include='libnexaris-desktop/%',$(libnexaris_desktop_HEADERS))
INTROSPECTION_GIRS += NexarisDesktop-2.0.gir

girdir = $(datadir)/gir-1.0
gir_DATA = $(INTROSPECTION_GIRS)

typelibdir = $(libdir)/girepository-1.0
typelib_DATA = $(INTROSPECTION_GIRS:.gir=.typelib)

CLEANFILES += $(gir_DATA) $(typelib_DATA)
endif

EXTRA_DIST = \
	meson.build \
	nexaris-desktop.map \
	nexaris-desktop-2.0.pc.in \
	nexaris-desktop-2.0-uninstalled.pc.in \
	$(pnpdata_DATA_dist)

MAINTAINERCLEANFILES = \
	pnp.ids

-include $(top_srcdir)/git.mk
