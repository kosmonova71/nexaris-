doc_module = 'nexaris-panel-applet'

gtkdoc_link_dep = declare_dependency(
  link_with: libnexaris_panel_applet_lib,
  include_directories: libnexaris_panel_applet_inc,
)

gnome.gtkdoc(doc_module,
  main_sgml: '@0@-docs.sgml'.format(doc_module),
  src_dir: 'libnexaris-panel-applet',
  gobject_typesfile: '@0@.types'.format(doc_module),
  ignore_headers: [
    'Nexaris_Panel.h',
    'nexaris-panel-applet-enums.h',
    'nexaris-panel-applet-marshal.h',
    'nexaris-panel-applet-private.h',
    'nexaris-panel-applet-shell.h',
  ],
  mkdb_args: '--output-format=xml',
  dependencies: libnexaris_panel_applet_deps + [gtkdoc_link_dep],
  install: true,
)