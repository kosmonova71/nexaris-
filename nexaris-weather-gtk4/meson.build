project(
  'libnexaris-weather-gtk4',
  'c',
  version: '1.29.1',
  license: 'LGPL-2.1',
  default_options: ['warning_level=1', 'buildtype=debugoptimized'],
)

# GTK4 port of libnexaris-weather.
#
# Sources are vendored from upstream nexaris-desktop/libnexaris-weather. The
# GTK-facing widgets (location-entry, timezone-menu, nexarisweather-xml)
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
conf.set_quoted('GETTEXT_PACKAGE', 'nexarisweather')
zoneinfo_dir = run_command('sh', '-c', 'echo "${TZDIR:-/usr/share/zoneinfo}"',
                           check: true).stdout().strip()
conf.set_quoted('ZONEINFO_DIR', zoneinfo_dir)
conf.set_quoted('NexarisLOCALEDIR',
                join_paths(get_option('prefix'), get_option('datadir'), 'locale'))
conf.set_quoted('NexarisWEATHER_XML_LOCATION_DIR',
                join_paths(get_option('prefix'), get_option('datadir'), 'libnexaris-weather'))
conf.set('HAVE_VALUES_H', 1)
conf.set('HAVE_BIND_TEXTDOMAIN_CODESET', 1)
conf.set('HAVE_TM_TM_GMOFF', 1)
conf.set('HAVE_TIMEZONE', 1)
config_h = configure_file(output: 'config.h', configuration: conf)

# nexarisweather-enum-types.{c,h} via glib-mkenums (as in the autotools build)
glib_mkenums = find_program('glib-mkenums')

nexarisweather_enum_headers = [
  'include/libnexaris-weather/nexarisweather-location.h',
  'include/libnexaris-weather/location-entry.h',
  'include/libnexaris-weather/nexarisweather-timezone.h',
  'include/libnexaris-weather/timezone-menu.h',
]

nexarisweather_enum_types_h = custom_target(
  'nexarisweather-enum-types.h',
  input: nexarisweather_enum_headers,
  output: 'nexarisweather-enum-types.h',
  command: [
    glib_mkenums,
    '--template', meson.current_source_dir() / 'src/nexarisweather-enum-types.h.tmpl',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
  install: true,
  install_dir: get_option('includedir') / 'libnexaris-weather',
)

nexarisweather_enum_types_c = custom_target(
  'nexarisweather-enum-types.c',
  input: nexarisweather_enum_headers,
  output: 'nexarisweather-enum-types.c',
  command: [
    glib_mkenums,
    '--template', meson.current_source_dir() / 'src/nexarisweather-enum-types.c.tmpl',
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
  install_dir: get_option('datadir') / 'libnexaris-weather',
)

libnexarisweather = library(
  'nexarisweather',
  [
    'src/weather.c',
    'src/weather-metar.c',
    'src/weather-iwin.c',
    'src/weather-met.c',
    'src/weather-bom.c',
    'src/weather-wx.c',
    'src/weather-sun.c',
    'src/weather-moon.c',
    'src/nexarisweather-prefs.c',
    'src/nexarisweather-xml.c',
    'src/nexarisweather-location.c',
    'src/nexarisweather-timezone.c',
    'src/location-entry.c',
    'src/timezone-menu.c',
    'src/parser.c',
    nexarisweather_enum_types_c,
    nexarisweather_enum_types_h,
  ],
  include_directories: [
    include_directories('include'),
    include_directories('include/libnexaris-weather'),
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
  'include/libnexaris-weather/weather.h',
  'include/libnexaris-weather/nexarisweather-prefs.h',
  'include/libnexaris-weather/nexarisweather-xml.h',
  'include/libnexaris-weather/nexarisweather-location.h',
  'include/libnexaris-weather/location-entry.h',
  'include/libnexaris-weather/nexarisweather-timezone.h',
  'include/libnexaris-weather/timezone-menu.h',
  subdir: 'libnexaris-weather',
)

install_data(
  'data/locations.dtd',
  install_dir: get_option('datadir') / 'libnexaris-weather',
)

test_libnexarisweather = executable(
  'test_libnexaris-weather',
  'src/test_libnexaris-weather.c',
  c_args: ['-DHAVE_CONFIG_H'],
  include_directories: [
    include_directories('include'),
    include_directories('include/libnexaris-weather'),
    include_directories('src'),
  ],
  dependencies: [glib_dep, gobject_dep, gdk_pixbuf_dep],
    link_with: libnexarisweather,
)

test(
  'libnexaris-weather',
  test_libnexarisweather,
  env: {'NexarisWEATHER_XML_LOCATION_DIR': meson.current_build_dir()},
)

pkg = import('pkgconfig')
pkg.generate(
  libraries: libnexarisweather,
  version: meson.project_version(),
  name: 'nexarisweather',
  description: 'Weather information library (GTK4 port)',
  filebase: 'nexarisweather',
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
