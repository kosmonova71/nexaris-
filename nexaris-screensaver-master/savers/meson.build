# Screensaver theme engines and saver executables (GTK4 port)

glib_genmarshal = find_program('glib-genmarshal')

engine_sources = files(
  'gs-theme-engine.c',
  'gs-theme-window.c',
)

engine_inc = include_directories('.')

gtk_dep = dependency('gtk4')
gtk_layer_shell_dep = dependency('gtk4-layer-shell-0', required: false)
gdk_pixbuf_dep = dependency('gdk-pixbuf-2.0')
cairo_dep = dependency('cairo')
m_dep = meson.get_compiler('c').find_library('m', required: false)
glib_dep = dependency('glib-2.0')
gobject_dep = dependency('gobject-2.0')

saver_deps = [gtk_dep, gdk_pixbuf_dep, cairo_dep, glib_dep, gobject_dep]
if gtk_layer_shell_dep.found()
  saver_deps += gtk_layer_shell_dep
endif
if m_dep.found()
  saver_deps += m_dep
endif

saver_c_args = [
  '-I' + meson.project_source_root(),
]

# Marshal generation, mirroring Makefile.am: the body file starts with an
# #include of the generated header.

marshal_files = custom_target(
  'gs-theme-engine-marshal',
  input: 'gs-theme-engine-marshal.list',
  output: ['gs-theme-engine-marshal.c', 'gs-theme-engine-marshal.h'],
  command: [
    'sh', '-c',
    glib_genmarshal.full_path() + ' --prefix=gs_theme_engine_marshal --header @INPUT@ > @OUTPUT1@ && ' +
    'echo \'#include "gs-theme-engine-marshal.h"\' > @OUTPUT0@ && ' +
    glib_genmarshal.full_path() + ' --prefix=gs_theme_engine_marshal --body @INPUT@ >> @OUTPUT0@',
  ],
)

libgs_theme_engine = static_library(
  'gs-theme-engine',
  engine_sources + [marshal_files],
  include_directories: engine_inc,
  dependencies: saver_deps,
  c_args: saver_c_args,
  install: false,
)

engine_dep = declare_dependency(
  link_with: libgs_theme_engine,
  include_directories: engine_inc,
  dependencies: saver_deps,
)

floaters = executable(
  'floaters',
  'floaters.c',
  dependencies: engine_dep,
  c_args: saver_c_args,
  install: true,
  install_dir: join_paths(get_option('libexecdir'), 'nexaris-screensaver'),
)

popsquares = executable(
  'popsquares',
  'popsquares.c', 'gste-popsquares.c',
  dependencies: engine_dep,
  c_args: saver_c_args,
  install: true,
  install_dir: join_paths(get_option('libexecdir'), 'nexaris-screensaver'),
)

slideshow = executable(
  'slideshow',
  'slideshow.c', 'gste-slideshow.c', 'xdg-user-dir-lookup.c',
  dependencies: engine_dep,
  c_args: saver_c_args,
  install: true,
  install_dir: join_paths(get_option('libexecdir'), 'nexaris-screensaver'),
)

starfield = executable(
  'starfield',
  'starfield.c', 'gste-starfield.c',
  dependencies: engine_dep,
  c_args: saver_c_args,
  install: true,
  install_dir: join_paths(get_option('libexecdir'), 'nexaris-screensaver'),
)

blank = executable(
  'blank',
  'blank.c',
  'gs-theme-window.c',
  include_directories: engine_inc,
  dependencies: saver_deps,
  c_args: saver_c_args,
  install: true,
  install_dir: join_paths(get_option('libexecdir'), 'nexaris-screensaver'),
)
