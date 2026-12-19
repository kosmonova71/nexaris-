# panel layouts
install_data(
  'default.layout',
  'fedora.layout',
  'linuxmint.layout',
  'mageia.layout',
  'opensuse.layout',
  'ubuntu.layout',
  install_dir: nexaris_panel_layoutsdir,
)

# gsettings enums
glib_mkenums = find_program('glib-mkenums')

panel_enums = custom_target('org.nexaris.panel.enums.xml',
  input: '../nexaris-panel/panel-enums-gsettings.h',
  output: 'org.nexaris.panel.enums.xml',
  build_by_default: true,
  install: true,
  install_dir: nexaris_panel_schemadir,
  command: [
    glib_mkenums,
    '--comments', '<!-- @comment@ -->',
    '--fhead', '<schemalist>',
    '--vhead', '  <@type@ id=\'org.nexaris.panel.@EnumName@\'>',
    '--vprod', '    <value nick=\'@valuenick@\' value=\'@valuenum@\'/>',
    '--vtail', '  </@type@>',
    '--ftail', '</schemalist>',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
)

# gsettings schemas
schemas = []
foreach schema : [
    'org.nexaris.panel',
    'org.nexaris.panel.object',
    'org.nexaris.panel.toplevel',
    'org.nexaris.panel.menubar',
  ]
  schemas += configure_file(
    input: schema + '.gschema.xml.in',
    output: schema + '.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': nexaris_panel_gettext_package},
  )
endforeach

install_data(schemas, install_dir: nexaris_panel_schemadir)

glib_compile_schemas = find_program('glib-compile-schemas')

gschemas_compiled = custom_target('gschemas.compiled',
  output: 'gschemas.compiled',
  input: schemas + [panel_enums],
  build_by_default: true,
  command: [
    glib_compile_schemas,
    meson.current_build_dir(),
  ],
)

gnome = import('gnome')
gnome.post_install(glib_compile_schemas: true)
