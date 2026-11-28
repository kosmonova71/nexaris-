project(
  'libmateweather-gtk4-stub',
  'c',
  version: '1.29.1',
  license: 'LGPL-2.1',
  default_options: ['warning_level=1', 'buildtype=debugoptimized'],
)

# Experimental GTK4 stub build of libmateweather.
# The real library is GTK3-only; this provides the public API as
# no-op stubs so GTK4 consumers (e.g. mate-panel clock applet) link.

gtk_dep = dependency('gtk4', version: '>= 4.0.0')
gdk_pixbuf_dep = dependency('gdk-pixbuf-2.0')
gio_dep = dependency('gio-2.0')

libmateweather = library(
  'mateweather',
  'stub.c',
  include_directories: include_directories('include'),
  dependencies: [gtk_dep, gdk_pixbuf_dep, gio_dep],
  install: true,
)

install_headers(
  'include/libmateweather/weather.h',
  'include/libmateweather/mateweather-location.h',
  'include/libmateweather/mateweather-timezone.h',
  'include/libmateweather/location-entry.h',
  'include/libmateweather/timezone-menu.h',
  'include/libmateweather/mateweather-prefs.h',
  subdir: 'libmateweather',
)

pkg = import('pkgconfig')
pkg.generate(
  libraries: libmateweather,
  version: meson.project_version(),
  name: 'mateweather',
  description: 'Weather information library (GTK4 stub build)',
  filebase: 'mateweather',
  requires: ['gtk4', 'gdk-pixbuf-2.0', 'gio-2.0'],
)
