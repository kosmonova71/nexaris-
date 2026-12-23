lib_LTLIBRARIES = libnexaris-panel-applet-4.la

AM_CPPFLAGS =							\
	$(LIBNexaris_PANEL_APPLET_CFLAGS)				\
	-I$(top_builddir)/libnexaris-panel-applet			\
	-DNEXARISLOCALEDIR=\""$(datadir)/locale"\"	\
	$(DISABLE_DEPRECATED_CFLAGS)

AM_CFLAGS = $(WARN_CFLAGS)

libnexaris_panel_appletincludedir = $(includedir)/nexaris-panel-4.0/libnexaris-panel-applet
libnexaris_panel_appletinclude_HEADERS =	\
	nexaris-panel-applet.h			\
	nexaris-panel-applet-gsettings.h		\
	nexaris-panel-applet-enums.h

libnexaris_panel_applet_4_la_SOURCES =		\
	$(BUILT_SOURCES)		\
	nexaris-panel-applet.h			\
	nexaris-panel-applet.c			\
	nexaris-panel-applet-factory.h		\
	nexaris-panel-applet-factory.c		\
	nexaris-panel-applet-gsettings.c		\
	nexaris-panel-applet-gsettings.h       \
	panel-applet-private.h


libnexaris_panel_applet_4_la_LIBADD  = \
	$(LIBNexaris_PANEL_APPLET_LIBS) \
	$(X_LIBS)

libnexaris_panel_applet_4_la_LDFLAGS = \
	-version-info $(LIB_Nexaris_PANEL_APPLET_LT_VERSION)	\
	-no-undefined

$(libnexaris_panel_applet_4_la_OBJECTS): $(BUILT_SOURCES)

nexaris-panel-applet-marshal.h: nexaris-panel-applet-marshal.list $(GLIB_GENMARSHAL)
	$(AM_V_GEN)$(GLIB_GENMARSHAL) $< --header --prefix=nexaris_panel_applet_marshal > $@

nexaris-panel-applet-marshal.c: nexaris-panel-applet-marshal.list $(GLIB_GENMARSHAL)
	$(AM_V_GEN)echo "#include \"nexaris-panel-applet-marshal.h\"" > $@ && \
	$(GLIB_GENMARSHAL) $< --body --prefix=nexaris_panel_applet_marshal >> $@

nexaris_panel_applet_enum_headers = $(top_srcdir)/libnexaris-panel-applet/nexaris-panel-applet.h

nexaris-panel-applet-enums.c: @REBUILD@ $(nexaris_panel_applet_enum_headers)
	$(AM_V_GEN)glib-mkenums \
			--fhead "#include <glib-object.h>\n" \
			--fhead "#include \"nexaris-panel-applet-enums.h\"\n\n" \
			--fprod "\n/* enumerations from \"@filename@\" */" \
			--fprod "\n#include \"@filename@\"\n" \
			--vhead "static const G@Type@Value _@enum_name@_values[] = {" \
			--vprod "  { @VALUENAME@, \"@VALUENAME@\", \"@valuenick@\" }," \
			--vtail "  { 0, NULL, NULL }\n};\n\n" \
			--vtail "GType\n@enum_name@_get_type (void)\n{\n" \
			--vtail "  static GType type = 0;\n\n" \
			--vtail "  if (!type)\n" \
			--vtail "    type = g_@type@_register_static (\"@EnumName@\", _@enum_name@_values);\n\n" \
			--vtail "  return type;\n}\n\n" \
		$(nexaris_panel_applet_enum_headers) > $@

nexaris-panel-applet-enums.h: @REBUILD@ $(nexaris_panel_applet_enum_headers)
	$(AM_V_GEN)glib-mkenums \
			--fhead "#ifndef __Nexaris_PANEL_APPLET_ENUMS_H__\n" \
			--fhead "#define __Nexaris_PANEL_APPLET_ENUMS_H__\n\n" \
			--fhead "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n" \
			--ftail "#ifdef __cplusplus\n}\n#endif\n\n" \
			--ftail "#endif /* __Nexaris_PANEL_APPLET_ENUMS_H__ */\n" \
			--fprod "\n/* --- @filename@ --- */" \
			--eprod "#define PANEL_TYPE_@ENUMNAME@ @enum_name@_get_type()\n" \
			--eprod "GType @enum_name@_get_type (void);\n" \
		$(nexaris_panel_applet_enum_headers) > $@

BUILT_SOURCES = \
	nexaris-panel-applet-enums.c			\
	nexaris-panel-applet-enums.h			\
	nexaris-panel-applet-marshal.c			\
	nexaris-panel-applet-marshal.h

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = libnexaris-panelapplet-4.0.pc

EXTRA_DIST =						\
	nexaris-panel-applet-marshal.list			\
	libnexaris-panelapplet-4.0.pc.in			\
	libnexaris-panelapplet-4.0-uninstalled.pc.in

CLEANFILES = $(BUILT_SOURCES)

###############################
# Introspection generation

-include $(INTROSPECTION_MAKEFILE)
INTROSPECTION_GIRS =
INTROSPECTION_SCANNER_ARGS = --warn-all --add-include-path=$(srcdir) --add-include-path=${prefix}/share/gir-1.0
INTROSPECTION_COMPILER_ARGS = --includedir=$(srcdir)

if HAVE_INTROSPECTION
introspection_sources = 	\
	nexaris-panel-applet.c		\
	nexaris-panel-applet.h		\
	nexaris-panel-applet-gsettings.c	\
	nexaris-panel-applet-gsettings.h
built_introspection_sources =	\
	nexaris-panel-applet-enums.c	\
	nexaris-panel-applet-enums.h

NexarisPanelApplet-4.0.gir: libnexaris-panel-applet-4.la
NexarisPanelApplet_4_0_gir_INCLUDES = GObject-2.0 Gtk-4.0 Gio-2.0
NexarisPanelApplet_4_0_gir_CFLAGS = $(AM_CPPFLAGS) -I$(srcdir)
NexarisPanelApplet_4_0_gir_LIBS = libnexaris-panel-applet-4.la
NexarisPanelApplet_4_0_gir_FILES = $(addprefix $(srcdir)/,$(introspection_sources)) $(addprefix $(builddir)/,$(built_introspection_sources))
# When requiring gobject-introspection 0.9.5, use this:
#NexarisPanelApplet_4_0_gir_SCANNERFLAGS = --identifier-prefix=Panel --symbol-prefix=panel --pkg-export=libnexaris-panelapplet-4.0
NexarisPanelApplet_4_0_gir_SCANNERFLAGS = --strip-prefix=NexarisPanel --pkg-export=libnexaris-panelapplet-4.0
INTROSPECTION_GIRS += NexarisPanelApplet-4.0.gir

girdir = $(datadir)/gir-1.0
gir_DATA = $(INTROSPECTION_GIRS)

typelibdir = $(libdir)/girepository-1.0
typelib_DATA = $(INTROSPECTION_GIRS:.gir=.typelib)

CLEANFILES += $(gir_DATA) $(typelib_DATA)
endif

################################

dist-hook:
	cd $(distdir) ; rm -f $(CLEANFILES)

-include $(top_srcdir)/git.mk
