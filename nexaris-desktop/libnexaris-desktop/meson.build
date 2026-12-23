libmdt_inc = include_directories('.')

version_conf = configuration_data()
version_conf.set('PACKAGE_VERSION', nexaris_dt_version)
version_conf.set('nexaris_PLATFORM', nexaris__platform)
version_conf.set('nexaris_MINOR', nexaris__minor)
version_conf.set('nexaris_MICRO', nexaris__micro)

nexaris_desktop_header_file = configure_file(
  input: 'nexaris-desktop.h.in',
  output: 'nexaris-desktop.h',
  configuration: version_conf,
)

headers = [
   nexaris_desktop_header_file,
  'nexaris-desktop-utils.h',
  'nexaris-desktop-item.h',
  'nexaris-dconf.h',
  'nexaris-gsettings.h',
  'nexaris-bg.h',
  'nexaris-bg-crossfade.h',
  'nexaris-desktop-thumbnail.h',
  'nexaris-rr.h',
  'nexaris-languages.h',
  'nexaris-image-menu-item.h',
  'nexaris-rr-config.h',
  'nexaris-rr-labeler.h',
  'nexaris-colorsel.h',
  'nexaris-hsv.h',
  'nexaris-colorseldialog.h',
  'nexaris-systemd.h',
]

install_headers(
  headers,
  subdir: 'nexaris-desktop-2.0/libnexaris-desktop',
)

common_sources = files(
  'nexaris-desktop-item.c',
  'nexaris-desktop-utils.c',
  'nexaris-desktop-thumbnail.c',
  'nexaris-dconf.c',
  'nexaris-gsettings.c',
  'display-name.c',
  'nexaris-languages.c',
  'nexaris-systemd.c',
  'edid-parse.c',
  'nexaris-rr-output-info.c',
  'nexaris-rr.c',
  'nexaris-rr-config.c',
  'nexaris-rr-gtk4-compat.c',
  'nexaris-rr-labeler.c',
)

sources = common_sources + files('nexaris-gtk4-stubs.c')

deps = [
  gtk_dep,
  m_dep,
  libmdt_dep,
  dconf_dep,
  libsystemd_dep,
]

gdk_pixbuf_dep = dependency('gdk-pixbuf-2.0', required: true)
deps += gdk_pixbuf_dep

xrandr_dep = dependency('xrandr', required: false)
x11_dep = dependency('x11', required: false)
if xrandr_dep.found()
  deps += xrandr_dep
endif
if x11_dep.found()
  deps += x11_dep
endif

gtk_layer_shell_dep = dependency('gtk4-layer-shell-0', required: false)
if gtk_layer_shell_dep.found()
  deps += gtk_layer_shell_dep
endif

if get_option('pnp-ids-path') == 'internal'
  pnp_ids_path = join_paths(nexaris_dt_pkgdatadir, 'pnp.ids')
  install_data('pnp.ids', install_dir: nexaris_dt_pkgdatadir)
else
  pnp_ids_path = get_option('pnp-ids-path')
endif

cflags = [
  '-DNexarisLOCALEDIR="@0@"'.format(nexaris_dt_localedir),
  '-DG_LOG_DOMAIN="NexarisDesktop"',
  '-DISO_CODES_PREFIX="@0@"'.format(iso_codes_prefix),
  '-DPNP_IDS="@0@"'.format(pnp_ids_path),
]

symbol_map = join_paths(meson.current_source_dir(), meson.project_name() + '.map')

test_ldflag = '-Wl,--version-script,' + symbol_map
ldflags = []

if cc.has_link_argument(test_ldflag)
  ldflags += test_ldflag
endif

libnexaris_desktop = library(
  'nexaris-desktop-2',
  sources: sources,
  version: libversion,
  include_directories: top_inc,
  dependencies: deps,
  c_args: cflags,
  link_args: ldflags,
  link_depends: symbol_map,
  install: true,
  install_dir: nexaris_dt_libdir,
)

libnexaris_desktop_dep = declare_dependency(
  link_with: libnexaris_desktop,
  include_directories: libmdt_inc,
  dependencies: deps,
)

pkg.generate(
  libraries: libnexaris_desktop,
  version: nexaris_dt_version,
  name: nexaris_dt_api_name,
  description: 'Utility library for loading .desktop files',
  filebase: nexaris_dt_api_name,
  subdirs: nexaris_dt_api_name,
  requires: [
    'gtk4',
    'gdk-pixbuf-2.0',
  ],
  requires_private: dconf_dep.found() ? 'dconf' : [],
  variables: 'exec_prefix=' + nexaris_dt_libexecdir,
  install_dir: join_paths(get_option('libdir'), 'pkgconfig')
)

if enable_gir
  gir_sources = sources + headers

  gir_incs = [
    'GObject-2.0',
    'Gtk-4.0',
  ]

  gir_extra_args = [
    '--warn-all',
    '--add-include-path=@0@'.format(meson.current_source_dir()),
    '-DNexaris_DESKTOP_USE_UNSTABLE_API',
  ]

  gir_dir = join_paths(nexaris_dt_datadir, 'gir-1.0')
  typelib_dir = join_paths(nexaris_dt_libdir, 'girepository-1.0')

  gnome.generate_gir(
    libnexaris_desktop,
    sources: gir_sources,
    nsversion: nexaris_dt_api_version,
    namespace: nexaris_dt_gir_ns,
    symbol_prefix: 'nexaris_',
    identifier_prefix: 'Nexaris',
    export_packages: nexaris_dt_api_name,
    includes: gir_incs,
    extra_args: gir_extra_args,
    install: true,
    install_dir_gir: gir_dir,
    install_dir_typelib: typelib_dir,
  )
endif

test_ditem = executable('test-ditem',
  sources : 'test-ditem.c',
  dependencies : libnexaris_desktop_dep,
  install : false,
)

test_languages = executable('test-languages',
  sources : 'test-languages.c',
  dependencies : libnexaris_desktop_dep,
  install : false,
)

# test-image-menu-item uses GtkMenuItem, removed in GTK4; not built.
