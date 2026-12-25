project(
  'nexaris-display-settings', 'c',
  version : '1.0.0',
  meson_version : '>= 0.57.0'
)

nds_prefix = get_option('prefix')
nds_bindir = join_paths(nds_prefix, get_option('bindir'))
nds_datadir = join_paths(nds_prefix, get_option('datadir'))
nds_desktopdir = join_paths(nds_datadir, 'applications')
nds_icondir = join_paths(nds_datadir, 'icons')
nds_schemadir = join_paths(nds_datadir, 'glib-2.0', 'schemas')
nds_localedir = join_paths(nds_datadir, 'locale')
nds_gettext = meson.project_name() + '-2.0'

cc = meson.get_compiler('c')

config_h = configuration_data()

set_defines = [
  ['PACKAGE', meson.project_name()],
  ['PACKAGE_VERSION', meson.project_version()],
  ['VERSION', meson.project_version()],
  ['GETTEXT_PACKAGE', nds_gettext]
]

foreach define: set_defines
  config_h.set_quoted(define[0], define[1])
endforeach

add_project_arguments('-DHAVE_CONFIG_H', language: 'c')

gtk_dep = dependency('gtk4', version: '>= 4.0.0')
gio_dep = dependency('gio-2.0')
glib_dep = dependency('glib-2.0', version: '>= 2.64.0')
wayland_client_dep = dependency('wayland-client')
wayland_scanner = find_program('wayland-scanner', native: true)

config_h.set('HAVE_WAYLAND_PROTOCOLS', 1)

common_deps = [
  gio_dep,
  glib_dep,
  gtk_dep,
  wayland_client_dep,
]

gnome = import('gnome')
i18n = import('i18n')

po_dir = join_paths(meson.project_source_root(), 'po')
config_inc = include_directories('.')
wlr_protocol = files('protocols/wlr-output-management-unstable-v1.xml')

wlr_client_header = custom_target('wlr-output-management-unstable-v1-client-header',
  input: wlr_protocol,
  output: 'wlr-output-management-unstable-v1-client-protocol.h',
  command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'])

wlr_protocol_code = custom_target('wlr-output-management-unstable-v1-protocol-code',
  input: wlr_protocol,
  output: 'wlr-output-management-unstable-v1-protocol.c',
  command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
  depends: wlr_client_header
)

include_dirs = include_directories('.')

sources = [
  'src/nexaris-display-settings.c',
  'src/display-head.c',
  'src/display-layout.c',
  'src/display-backend.c',
  'src/display-profiles.c',
  'src/ui.c',
  wlr_protocol_code
]

executable(
  'nexaris-display-settings',
  sources : sources,
  include_directories: include_dirs,
  dependencies : common_deps,
  c_args : [
    '-DDATADIR="@0@"'.format(nds_datadir),
    '-DNEXARISLOCALEDIR="@0@"'.format(nds_localedir)
  ],
  install : true,
  install_dir : nds_bindir
)

# GSettings schema
schema_data = configuration_data()
schema_data.set('GETTEXT_PACKAGE', nds_gettext)
configure_file(
  input : 'data/org.nexaris.display-settings.gschema.xml.in',
  output : 'org.nexaris.display-settings.gschema.xml',
  configuration : schema_data,
  install : true,
  install_dir : nds_schemadir
)

# Desktop file
i18n.merge_file(
  type: 'desktop',
  input: 'data/nexaris-display-settings.desktop.in',
  output: 'nexaris-display-settings.desktop',
  po_dir: po_dir,
  install: true,
  install_dir: nds_desktopdir
)

gnome.post_install(
  glib_compile_schemas: true,
  gtk_update_icon_cache: true,
)

configure_file(
  output: 'config.h',
  configuration: config_h
)

summary = [
  'configuration summary:',
  '',
  '                 project: @0@ @1@'.format(meson.project_name(), meson.project_version()),
  '                  prefix: @0@'.format(nds_prefix),
  ''
]
message('\n'.join(summary))
