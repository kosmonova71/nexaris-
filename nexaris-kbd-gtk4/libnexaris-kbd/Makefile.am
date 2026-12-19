NULL =
lib_LTLIBRARIES = libnexaris-kbd.la libnexaris-kbdui.la

common_CFLAGS =					\
	-I$(top_srcdir)				\
	$(GDK_CFLAGS)				\
	$(GIO_CFLAGS)				\
	$(LIBXKLAVIER_CFLAGS)			\
	$(XLIB_CFLAGS)				\
	-I$(top_srcdir)/intl			\
	-DG_LOG_DOMAIN=\"NexarisKbdIndicator\"	\
	-DDATADIR=\"$(datadir)\"		\
	-DSYSCONFDIR=\"$(sysconfdir)\"		\
	-DLIBDIR=\"$(libdir)\"			\
	$(NULL)

common_LDFLAGS = -version-number @VERSION_INFO@ -no-undefined

common_LIBADD =					\
	$(GDK_LIBS)				\
	$(GIO_LIBS)				\
	$(LIBXKLAVIER_LIBS)			\
	$(XLIB_LIBS)				\
	$(NULL)

libnexaris-kbd_la_SOURCES =				\
	nexariskbd-desktop-config.c		\
	nexariskbd-keyboard-config.c		\
	nexariskbd-util.c				\
	$(NULL)
libnexaris-kbd_la_CFLAGS =				\
	$(common_CFLAGS)			\
	$(NULL)
libnexaris-kbd_la_LDFLAGS =				\
	$(common_LDFLAGS)			\
	$(NULL)
libnexaris-kbd_la_LIBADD =				\
	$(common_LIBADD)			\
	$(NULL)

libnexaris-kbdui_la_SOURCES =			\
	nexariskbd-indicator-config.c		\
	nexariskbd-indicator.c			\
	nexariskbd-status.c			\
	nexariskbd-indicator-marshal.c		\
	nexariskbd-keyboard-drawing-marshal.c	\
	nexariskbd-keyboard-drawing-resources.c	\
	nexariskbd-keyboard-drawing.c		\
	nexariskbd-status-icon.c			\
	$(NULL)
libnexaris-kbdui_la_CFLAGS =			\
	$(common_CFLAGS)			\
	$(GTK_CFLAGS)				\
	$(DBUSMENU_GLIB_CFLAGS)			\
	$(NULL)
libnexaris-kbdui_la_LDFLAGS =			\
	$(common_LDFLAGS)			\
	$(NULL)
libnexaris-kbdui_la_LIBADD = 			\
	libnexaris-kbd.la				\
	$(common_LIBADD)			\
	$(GLIB_LIBS)				\
	$(GMODULE_LIBS)				\
	$(GTK_LIBS)				\
	$(DBUSMENU_GLIB_LIBS)			\
	$(NULL)

BUILT_SOURCES =					\
	nexariskbd-indicator-marshal.c		\
	nexariskbd-indicator-marshal.h		\
	nexariskbd-keyboard-drawing-marshal.c	\
	nexariskbd-keyboard-drawing-marshal.h	\
	nexariskbd-keyboard-drawing-resources.c	\
	nexariskbd-keyboard-drawing-resources.h	\
	$(NULL)

CLEANFILES = $(BUILT_SOURCES)

nexariskbdincdir = $(includedir)/libnexaris-kbd
nexariskbdinc_HEADERS =				\
	nexariskbd-desktop-config.h		\
	nexariskbd-keyboard-config.h		\
	nexariskbd-indicator.h			\
	nexariskbd-status.h			\
	nexariskbd-indicator-config.h		\
	nexariskbd-keyboard-drawing.h		\
	nexariskbd-util.h				\
	nexariskbd-status-icon.h			\
	$(NULL)

noinst_HEADERS =				\
	$(extra_nih)				\
	nexariskbd-config-private.h		\
	$(NULL)

gsettingsschema_in_files = org.nexaris.peripherals-keyboard-xkb.gschema.xml.in
gsettings_SCHEMAS = $(gsettingsschema_in_files:.xml.in=.xml)
@GSETTINGS_RULES@

EXTRA_DIST =					\
	nexariskbd-indicator-marshal.list		\
	nexariskbd-keyboard-drawing-marshal.list	\
	$(gsettingsschema_in_files)		\
	org.nexaris.peripherals.keyboard.gresource.xml \
	show-layout.ui				\
	$(NULL)

DISTCLEANFILES = $(gsettings_SCHEMAS)

GLIB_GENMARSHAL = $(shell pkg-config --variable=glib_genmarshal glib-2.0)

nexariskbd-indicator-marshal.h: nexariskbd-indicator-marshal.list
	$(AM_V_GEN)$(GLIB_GENMARSHAL) --prefix=nexariskbd_indicator $(srcdir)/nexariskbd-indicator-marshal.list --header > $@

nexariskbd-indicator-marshal.c: nexariskbd-indicator-marshal.h
	$(AM_V_GEN)$(GLIB_GENMARSHAL) --prefix=nexariskbd_indicator $(srcdir)/nexariskbd-indicator-marshal.list --body > $@

nexariskbd-keyboard-drawing-marshal.h: nexariskbd-keyboard-drawing-marshal.list
	$(AM_V_GEN)( $(GLIB_GENMARSHAL) --prefix=nexariskbd_keyboard_drawing $(srcdir)/nexariskbd-keyboard-drawing-marshal.list \
                            --header > nexariskbd-keyboard-drawing-marshal.tmp \
          && mv nexariskbd-keyboard-drawing-marshal.tmp nexariskbd-keyboard-drawing-marshal.h ) \
        || ( rm -f nexariskbd-keyboard-drawing-marshal.tmp && exit 1 )

nexariskbd-keyboard-drawing-marshal.c: nexariskbd-keyboard-drawing-marshal.h
	$(AM_V_GEN)( $(GLIB_GENMARSHAL) --prefix=nexariskbd_keyboard_drawing $(srcdir)/nexariskbd-keyboard-drawing-marshal.list \
                            --body > nexariskbd-keyboard-drawing-marshal.tmp \
          && mv nexariskbd-keyboard-drawing-marshal.tmp nexariskbd-keyboard-drawing-marshal.c ) \
        || ( rm -f nexariskbd-keyboard-drawing-marshal.tmp && exit 1 )


nexariskbd-keyboard-drawing-resources.h nexariskbd-keyboard-drawing-resources.c: org.nexaris.peripherals.keyboard.gresource.xml Makefile $(shell $(GLIB_COMPILE_RESOURCES) --generate-dependencies --sourcedir $(srcdir) $(srcdir)/org.nexaris.peripherals.keyboard.gresource.xml)
	$(AM_V_GEN) XMLLINT=$(XMLLINT) $(GLIB_COMPILE_RESOURCES) --target $@ --sourcedir $(srcdir) --generate --c-name nexariskbd $<

-include $(INTROSPECTION_MAKEFILE)
INTROSPECTION_GIRS = Nexariskbd-1.0.gir
INTROSPECTION_SCANNER_ARGS = --add-include-path=$(srcdir) --warn-all
INTROSPECTION_COMPILER_ARGS = --includedir=$(srcdir)

if HAVE_INTROSPECTION
introspection_sources = $(nexariskbdinc_HEADERS) \
        $(libnexaris-kbd_la_SOURCES) \
        $(libnexaris-kbdui_la_SOURCES)

Nexariskbd-1.0.gir: libnexaris-kbd.la libnexaris-kbdui.la
Nexariskbd_1_0_gir_INCLUDES = GObject-2.0 Gtk-3.0 xlib-2.0 Xkl-1.0
Nexariskbd_1_0_gir_CFLAGS = $(libnexaris-kbdui_la_CFLAGS)
Nexariskbd_1_0_gir_LIBS = libnexaris-kbd.la libnexaris-kbdui.la
Nexariskbd_1_0_gir_FILES = $(introspection_sources)

girdir = $(datadir)/gir-1.0
gir_DATA = $(INTROSPECTION_GIRS)

typelibdir = $(libdir)/girepository-1.0
typelib_DATA = $(INTROSPECTION_GIRS:.gir=.typelib)

CLEANFILES += $(gir_DATA) $(typelib_DATA)
endif

-include $(top_srcdir)/git.mk
