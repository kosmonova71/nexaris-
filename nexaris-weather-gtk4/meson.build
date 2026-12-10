project(
  'libmateweather-gtk4',
  'c',
  version: '1.29.1',
  license: 'LGPL-2.1',
  default_options: ['warning_level=1', 'buildtype=debugoptimized'],
)

# GTK4 port of libmateweather.
#
# Sources are vendored from upstream mate-desktop/libmateweather. The
# GTK-facing widgets (location-entry, timezone-menu, mateweather-xml)
# still use the GtkTreeModel/GtkComboBox/GtkEntryCompletion APIs, which
# GTK4 continues to ship in its deprecated API layer, so the port is
# mostly mechanical. The weather-data core (METAR/IWIN/MET/BOM parsing,
# sun/moon calculations) is GTK-free.

gtk_dep = dependency('gtk4', version: '>= 4.0.0')
gdk_pixbuf_dep = dependency('gdk-pixbuf-2.0')
gio_dep = dependency('gio-2.0')
glib_dep = dependency('glib-2.0')
gobject_dep = dependency('gobject-2.0')
libxml_dep = dependency('libxml-2.0')
libsoup_dep = dependency('libsoup-3.0')
math_dep = meson.get_compiler('c').find_library('m')

# config.h equivalents of the autotools AC_DEFINEs / Makefile variables
conf = configuration_data()
conf.set_quoted('GETTEXT_PACKAGE', 'mateweather')
zoneinfo_dir = run_command('sh', '-c', 'echo "${TZDIR:-/usr/share/zoneinfo}"',
                           check: true).stdout().strip()
conf.set_quoted('ZONEINFO_DIR', zoneinfo_dir)
conf.set_quoted('MATELOCALEDIR',
                join_paths(get_option('prefix'), get_option('datadir'), 'locale'))
conf.set_quoted('MATEWEATHER_XML_LOCATION_DIR',
                join_paths(get_option('prefix'), get_option('datadir'), 'libmateweather'))
conf.set('HAVE_VALUES_H', 1)
conf.set('HAVE_BIND_TEXTDOMAIN_CODESET', 1)
conf.set('HAVE_TM_TM_GMOFF', 1)
conf.set('HAVE_TIMEZONE', 1)
config_h = configure_file(output: 'config.h', configuration: conf)

# mateweather-enum-types.{c,h} via glib-mkenums (as in the autotools build)
glib_mkenums = find_program('glib-mkenums')

mateweather_enum_headers = [
  'include/libmateweather/mateweather-location.h',
  'include/libmateweather/location-entry.h',
  'include/libmateweather/mateweather-timezone.h',
  'include/libmateweather/timezone-menu.h',
]

mateweather_enum_types_h = custom_target(
  'mateweather-enum-types.h',
  input: mateweather_enum_headers,
  output: 'mateweather-enum-types.h',
  command: [
    glib_mkenums,
    '--template', meson.current_source_dir() / 'src/mateweather-enum-types.h.tmpl',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
  install: true,
  install_dir: get_option('includedir') / 'libmateweather',
)

mateweather_enum_types_c = custom_target(
  'mateweather-enum-types.c',
  input: mateweather_enum_headers,
  output: 'mateweather-enum-types.c',
  command: [
    glib_mkenums,
    '--template', meson.current_source_dir() / 'src/mateweather-enum-types.c.tmpl',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
)

# Locations.xml: the English location database, generated from
# data/Locations.xml.in exactly like the autotools build does for the C
# locale (xmllint --noblanks --dtdvalid). Per-locale Locations.<lang>.xml
# variants (msgfmt --xml over po-locations/*.po) are not generated yet.
locations_xml = custom_target(
  'Locations.xml',
  input: 'data/Locations.xml.in',
  output: 'Locations.xml',
  command: [
    find_program('xmllint'),
    '--noblanks',
    '--dtdvalid', meson.current_source_dir() / 'data/locations.dtd',
    '-o', '@OUTPUT@',
    '@INPUT@',
  ],
  install: true,
  install_dir: get_option('datadir') / 'libmateweather',
)

libmateweather = library(
  'mateweather',
  [
    'src/weather.c',
    'src/weather-metar.c',
    'src/weather-iwin.c',
    'src/weather-met.c',
    'src/weather-bom.c',
    'src/weather-wx.c',
    'src/weather-sun.c',
    'src/weather-moon.c',
    'src/mateweather-prefs.c',
    'src/mateweather-xml.c',
    'src/mateweather-location.c',
    'src/mateweather-timezone.c',
    'src/location-entry.c',
    'src/timezone-menu.c',
    'src/parser.c',
    mateweather_enum_types_c,
    mateweather_enum_types_h,
  ],
  include_directories: [
    include_directories('include'),
    include_directories('include/libmateweather'),
    include_directories('src'),
  ],
  dependencies: [
    gtk_dep,
    gdk_pixbuf_dep,
    gio_dep,
    glib_dep,
    gobject_dep,
    libxml_dep,
    libsoup_dep,
    math_dep,
  ],
  install: true,
)

install_headers(
  'include/libmateweather/weather.h',
  'include/libmateweather/mateweather-prefs.h',
  'include/libmateweather/mateweather-xml.h',
  'include/libmateweather/mateweather-location.h',
  'include/libmateweather/location-entry.h',
  'include/libmateweather/mateweather-timezone.h',
  'include/libmateweather/timezone-menu.h',
  subdir: 'libmateweather',
)

install_data(
  'data/locations.dtd',
  install_dir: get_option('datadir') / 'libmateweather',
)

test_libmateweather = executable(
  'test_libmateweather',
  'src/test_libmateweather.c',
  c_args: ['-DHAVE_CONFIG_H'],
  include_directories: [
    include_directories('include'),
    include_directories('include/libmateweather'),
    include_directories('src'),
  ],
  dependencies: [glib_dep, gobject_dep, gdk_pixbuf_dep],
  link_with: libmateweather,
)

test(
  'libmateweather',
  test_libmateweather,
  env: {'MATEWEATHER_XML_LOCATION_DIR': meson.current_build_dir()},
)

pkg = import('pkgconfig')
pkg.generate(
  libraries: libmateweather,
  version: meson.project_version(),
  name: 'mateweather',
  description: 'Weather information library (GTK4 port)',
  filebase: 'mateweather',
  requires: [
    'gtk4',
    'gdk-pixbuf-2.0',
    'gio-2.0',
    'glib-2.0',
    'gobject-2.0',
    'libxml-2.0',
    'libsoup-3.0',
  ],
)
