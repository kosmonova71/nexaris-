project(
  'nexaris-panel',
  'c',
  version: '1.29.2',
  meson_version: '>= 0.56.0',
  license: ['GPL-2', 'LGPL-2', 'FDL-1.1'],
)

# Before making a release, the LT_VERSION string should be modified.
# The string is of the form C:R:A.
# - If interfaces have been changed or added, but binary compatibility has
#   been preserved, change to C+1:0:A+1
# - If binary compatibility has been broken (eg removed or changed interfaces)
#   change to C+1:0:0
# - If the interface is the same as the previous version, change to C:R+1:A
libnexaris_panel_applet_current = 2
libnexaris_panel_applet_revision = 0
libnexaris_panel_applet_age = 0

nexaris_panel_version = meson.project_version()
version_array = nexaris_panel_version.split('.')
nexaris_panel_major_version = version_array[0].to_int()
nexaris_panel_minor_version = version_array[1].to_int()
nexaris_panel_micro_version = version_array[2].to_int()

nexaris_panel_api_version = '4.0'
nexaris_panel_api_name = 'libnexaris-panel-applet-@0@'.format(nexaris_panel_api_version)

nexaris_panel_gir_ns = 'NexarisPanelApplet'
nexaris_panel_gir_version = nexaris_panel_api_version

nexaris_panel_gettext_package = meson.project_name()

nexaris_panel_prefix = get_option('prefix')
nexaris_panel_bindir = join_paths(nexaris_panel_prefix, get_option('bindir'))
nexaris_panel_datadir = join_paths(nexaris_panel_prefix, get_option('datadir'))
nexaris_panel_includedir = join_paths(nexaris_panel_prefix, get_option('includedir'))
nexaris_panel_libdir = join_paths(nexaris_panel_prefix, get_option('libdir'))
nexaris_panel_libexecdir = join_paths(nexaris_panel_prefix, get_option('libexecdir'))
nexaris_panel_localedir = join_paths(nexaris_panel_prefix, get_option('localedir'))
nexaris_panel_pkgdatadir = join_paths(nexaris_panel_datadir, 'nexaris-panel')
nexaris_panel_pkglibdir = join_paths(nexaris_panel_libdir, 'nexaris-panel')
nexaris_panel_modulesdir = join_paths(nexaris_panel_libdir, 'nexaris-panel', 'modules')
nexaris_panel_appletsdir = join_paths(nexaris_panel_datadir, 'nexaris-panel', 'applets')
nexaris_panel_layoutsdir = join_paths(nexaris_panel_pkgdatadir, 'layouts')
nexaris_panel_schemadir = join_paths(nexaris_panel_datadir, 'glib-2.0', 'schemas')

cc = meson.get_compiler('c')

# options
enable_deprecation_flags = get_option('enable-deprecation-flags')
enable_introspection = get_option('introspection')
enable_gtk_doc = get_option('gtk-doc')
enable_help = get_option('help')
enable_compile_warnings = get_option('compile-warnings')

config_h = configuration_data()
config_h.set_quoted('GETTEXT_PACKAGE', nexaris_panel_gettext_package)
config_h.set_quoted('PACKAGE', meson.project_name())
config_h.set_quoted('PACKAGE_NAME', meson.project_name())
config_h.set_quoted('PACKAGE_STRING', '@0@ @1@'.format(meson.project_name(), nexaris_panel_version))
config_h.set_quoted('PACKAGE_TARNAME', meson.project_name())
config_h.set_quoted('PACKAGE_URL', 'https://nexaris-desktop.org')
config_h.set_quoted('PACKAGE_BUGREPORT', 'https://github.com/nexaris-desktop/nexaris-panel/issues')
config_h.set_quoted('PACKAGE_VERSION', nexaris_panel_version)
config_h.set_quoted('VERSION', nexaris_panel_version)
config_h.set_quoted('NEXARISLOCALEDIR', nexaris_panel_localedir)
config_h.set_quoted('DATADIR', nexaris_panel_datadir)
config_h.set_quoted('PANELDATADIR', nexaris_panel_pkgdatadir)
config_h.set_quoted('PANEL_MODULES_DIR', nexaris_panel_modulesdir)
config_h.set_quoted('NEXARIS_PANEL_APPLETS_DIR', nexaris_panel_appletsdir)
config_h.set('ENABLE_NLS', 1)

# standard headers
foreach header : [
    'dirent.h',
    'dlfcn.h',
    'inttypes.h',
    'langinfo.h',
    'stdint.h',
    'stdio.h',
    'stdlib.h',
    'strings.h',
    'string.h',
    'sys/stat.h',
    'sys/types.h',
    'unistd.h',
  ]
  if cc.has_header(header)
    config_h.set('HAVE_' + header.underscorify().to_upper(), 1)
  endif
endforeach
config_h.set('HAVE_NL_LANGINFO', cc.has_function('nl_langinfo'))
config_h.set('STDC_HEADERS', 1)
config_h.set('HAVE_STRUCT_DIRENT_D_TYPE',
  cc.has_member('struct dirent', 'd_type', prefix: '#include <dirent.h>'))

if get_option('enable-debug').enabled()
  config_h.set('ENABLE_DEBUG', 1)
else
  config_h.set('NDEBUG', 1)
endif

# compile warnings
warning_flags = []
if enable_compile_warnings == 'no'
  warning_flags = []
elif enable_compile_warnings == 'minimum'
  warning_flags = ['-Wall']
elif enable_compile_warnings == 'yes'
  warning_flags = ['-Wall', '-Wmissing-prototypes']
elif enable_compile_warnings == 'maximum' or enable_compile_warnings == 'error'
  warning_flags = [
    '-Wall',
    '-Wmissing-prototypes',
    '-Wbad-function-cast',
    '-Wcast-align',
    '-Wextra',
    '-Wno-unused-parameter',
    '-Wformat-nonliteral',
    '-Wmissing-declarations',
    '-Wmissing-field-initializers',
    '-Wnested-externs',
    '-Wpointer-arith',
    '-Wredundant-decls',
    '-Wshadow',
    '-Wstrict-prototypes',
    '-Werror=format-security',
  ]
  if enable_compile_warnings == 'error'
    warning_flags += ['-Werror']
  endif
endif

foreach flag : warning_flags
  if cc.has_argument(flag)
    add_project_arguments(flag, language: 'c')
  endif
endforeach

# *_DISABLE_DEPRECATED flags
disable_deprecated_flags = []
if enable_deprecation_flags
  disable_deprecated_flags = [
    '-DG_DISABLE_DEPRECATED',
    '-DG_DISABLE_SINGLE_INCLUDES',
    '-DATK_DISABLE_DEPRECATED',
    '-DATK_DISABLE_SINGLE_INCLUDES',
    '-DPANGO_DISABLE_DEPRECATED',
    '-DPANGO_DISABLE_SINGLE_INCLUDES',
    '-DGDK_DISABLE_DEPRECATED',
    '-DGDK_DISABLE_SINGLE_INCLUDES',
    '-DGDK_PIXBUF_DISABLE_DEPRECATED',
    '-DGDK_PIXBUF_DISABLE_SINGLE_INCLUDES',
    '-DGTK_DISABLE_DEPRECATED',
    '-DGTK_DISABLE_SINGLE_INCLUDES',
    '-DNEXARIS_DISABLE_DEPRECATED',
    '-DNEXARIS_DISABLE_SINGLE_INCLUDES',
    '-DLIBGLADE_DISABLE_DEPRECATED',
    '-DLIBGLADE_DISABLE_SINGLE_INCLUDES',
    '-DVTE_DISABLE_DEPRECATED',
    '-DVTE_DISABLE_SINGLE_INCLUDES',
    '-DWNCK_DISABLE_DEPRECATED',
    '-DWNCK_DISABLE_SINGLE_INCLUDES',
    '-DLIBSOUP_DISABLE_DEPRECATED',
    '-DLIBSOUP_DISABLE_SINGLE_INCLUDES',
  ]
endif

add_project_arguments(
  '-DHAVE_CONFIG_H',
  '-I' + meson.current_build_dir(),
  language: 'c',
)

# dependencies
glib_dep = dependency('glib-2.0', version: '>= 2.50.0')
gio_dep = dependency('gio-2.0', version: '>= 2.50.0')
gio_unix_dep = dependency('gio-unix-2.0', version: '>= 2.50.0')
gdk_pixbuf_dep = dependency('gdk-pixbuf-2.0', version: '>= 2.26.0')
pango_dep = dependency('pango', version: '>= 1.15.4')
# GTK4 is the only supported GTK version
gtk_dep = dependency('gtk4', version: '>= 4.0.0')
config_h.set('HAVE_GTK4', 1)
cairo_dep = dependency('cairo', version: '>= 1.0.0')
# nexaris-desktop - optional, needed for some panel features
nexaris_desktop_dep = dependency('nexaris-desktop-2.0', version: '>= 1.29.1', required: false)
nexaris_menu_dep = dependency('libnexaris-menu', version: '>= 1.21.0', required: false)
dconf_dep = dependency('dconf', version: '>= 0.13.4', required: false)
# libwnck GTK4 port built in-tree at ../libwnck-gtk4 and staged
wnck_dep = dependency('libwnck-4.0', required: false)
wncklet_deps_with_wnck = wnck_dep.found() ? [wnck_dep] : []
nexarisweather_dep = dependency('nexarisweather', version: '>= 1.17.0')
gmodule_dep = dependency('gmodule-2.0', required: false)
ice_dep = dependency('ice')
sm_dep = dependency('sm')
m_dep = cc.find_library('m', required: false)

# X11 support
# Wayland support (primary backend, X11 disabled)
enable_wayland = get_option('enable-wayland')
# GTK4 layer-shell dependency
layer_shell_dep = dependency('gtk4-layer-shell-0', required: false)
if not layer_shell_dep.found()
  layer_shell_dep = dependency('gtk-layer-shell-0', required: enable_wayland)
endif
wayland_deps = [
  layer_shell_dep,
  dependency('wayland-client', required: enable_wayland),
]
have_wayland = wayland_deps[0].found() and wayland_deps[1].found()
# The wncklet applet's Wayland backend uses a minimal in-tree
# libxfce4windowing-compatible shim (applets/wncklet/xfw-lite) over
# wlr-foreign-toplevel-management, so no external xfw dependency is
# needed. wayland-scanner is required to generate the protocol bindings.
wayland_scanner = find_program('wayland-scanner', required: have_wayland)
have_wncklet_wayland = have_wayland and wayland_scanner.found()
if have_wayland and not have_wncklet_wayland
  message('wayland-scanner not found: wncklet Wayland backend disabled')
endif
config_h.set('WNCKLET_HAVE_WAYLAND', have_wncklet_wayland)
config_h.set('HAVE_WAYLAND', have_wayland)

if not have_wayland
  if enable_wayland.disabled()
    error('No usable backend found, install Wayland development libraries')
  else
    error('Wayland backend requested but not available')
  endif
endif

# X11 support
enable_x11 = get_option('enable-x11')
x11_dep = dependency('libx11', required: enable_x11)
have_x11 = x11_dep.found()
if have_x11
  config_h.set('HAVE_X11', true)
endif

# XRandR extension (only meaningful together with the X11 backend;
# panel-multimonitor.c uses it under HAVE_X11 && HAVE_RANDR)
randr_dep = dependency('xrandr', version: '>= 1.3.0', required: false)
have_randr = have_x11 and randr_dep.found()
config_h.set('HAVE_RANDR', have_randr)

# libAdapta theming support (XApp soft-fork of libadwaita)
libadapta_dep = dependency('libadapta-1.5', required: false)
have_libadapta = libadapta_dep.found()
config_h.set('HAVE_LIBADAPTA', have_libadapta)

# Evolution Data Server support for calendar integration
eds_opt = get_option('enable-eds')
eds_deps = [
  dependency('libecal-2.0', version: '>= 3.33.2', required: eds_opt),
  dependency('libedataserver-1.2', version: '>= 3.5.3', required: eds_opt),
]
have_eds = eds_deps[0].found() and eds_deps[1].found()
config_h.set('HAVE_EDS', have_eds)

# applets to compile in-process
in_process_applets = get_option('in-process-applets')
clock_inprocess = false
fish_inprocess = false
notification_area_inprocess = false
wncklet_inprocess = false
if 'none' in in_process_applets
  in_process_applets = []
endif
if 'all' in in_process_applets
  in_process_applets = ['clock', 'fish', 'notification-area', 'wncklet', 'osk']
endif
foreach applet : in_process_applets
  if applet == 'clock'
    clock_inprocess = true
    config_h.set('CLOCK_INPROCESS', 1)
  elif applet == 'fish'
    fish_inprocess = true
    config_h.set('FISH_INPROCESS', 1)
  elif applet == 'notification-area'
    notification_area_inprocess = true
    config_h.set('NOTIFICATION_AREA_INPROCESS', 1)
  elif applet == 'wncklet'
    wncklet_inprocess = true
    config_h.set('WNCKLET_INPROCESS', 1)
  elif applet == 'osk'
    osk_inprocess = true
    config_h.set('OSK_INPROCESS', 1)
  else
    error('applet @0@ not recognized'.format(applet))
  endif
endforeach

panel_deps = [
  gmodule_dep,
  gdk_pixbuf_dep,
  pango_dep,
  gtk_dep,
  glib_dep,
  gio_unix_dep,
  nexaris_desktop_dep,
  gio_dep,
  nexaris_menu_dep,
  libadapta_dep,
]

libnexaris_panel_applet_deps = [
  gtk_dep,
  gio_dep,
  gio_unix_dep,
]
# X11 disabled - Wayland is the primary backend
# libnexaris_panel_applet_deps += x11_dep  # disabled for Wayland-only build

# top-level include dirs
panel_inc = include_directories('.')

subdir('po')
subdir('data')
subdir('icons')
subdir('man')
subdir('libnexaris-panel-applet')

# libnexaris-panel-applet library (defined after subdir so generated headers are available)
libnexaris_panel_applet_inc = include_directories('libnexaris-panel-applet')

# generated enumerations (moved here so they're in main scope)
glib_mkenums = find_program('glib-mkenums')

# generated marshallers
libnexaris_panel_applet_marshal = gnome.genmarshal('nexaris-panel-applet-marshal',
  sources: 'libnexaris-panel-applet/nexaris-panel-applet-marshal.list',
  prefix: 'nexaris_panel_applet_marshal',
)

nexaris_panel_applet_enum_headers = files('libnexaris-panel-applet/nexaris-panel-applet.h')

libnexaris_panel_applet_enums_h = custom_target('nexaris-panel-applet-enums.h',
  input: nexaris_panel_applet_enum_headers,
  output: 'nexaris-panel-applet-enums.h',
  install: true,
  install_dir: join_paths(get_option('includedir'),
    'nexaris-panel-@0@/libnexaris-panel-applet'.format(nexaris_panel_api_version)),
  command: [
    glib_mkenums,
    '--fhead', '#ifndef __Nexaris_PANEL_APPLET_ENUMS_H__\n#define __Nexaris_PANEL_APPLET_ENUMS_H__\n\n#ifdef __cplusplus\nextern "C" {\n#endif\n\n',
    '--ftail', '#ifdef __cplusplus\n}\n#endif\n\n#endif /* __Nexaris_PANEL_APPLET_ENUMS_H__ */\n',
    '--fprod', '\n/* --- @filename@ --- */',
    '--eprod', '#define PANEL_TYPE_@ENUMNAME@ @enum_name@_get_type()\nGType @enum_name@_get_type (void);\n',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
)

libnexaris_panel_applet_enums_c = custom_target('nexaris-panel-applet-enums.c',
  input: nexaris_panel_applet_enum_headers,
  output: 'nexaris-panel-applet-enums.c',
  command: [
    glib_mkenums,
    '--fhead', '#include <glib-object.h>\n#include "nexaris-panel-applet-enums.h"\n',
    '--fprod', '\n/* enumerations from "@filename@" */\n#include "@filename@"\n',
    '--vhead', 'static const G@Type@Value _@enum_name@_values[] = {',
    '--vprod', '  { @VALUENAME@, "@VALUENAME@", "@valuenick@" },',
    '--vtail', '  { 0, NULL, NULL }\n};\n\n',
    '--vtail', 'GType\n@enum_name@_get_type (void)\n{\n',
    '--vtail', '  static GType type = 0;\n\n',
    '--vtail', '  if (!type)\n',
    '--vtail', '    type = g_@type@_register_static ("@EnumName@", _@enum_name@_values);\n\n',
    '--vtail', '  return type;\n}\n\n',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
)

libnexaris_panel_applet_sources = [
  'libnexaris-panel-applet/nexaris-panel-applet.h',
  'libnexaris-panel-applet/nexaris-panel-compat.h',
  'libnexaris-panel-applet/nexaris-panel-dialog.c',
  'libnexaris-panel-applet/nexaris-panel-dialog.h',
  'libnexaris-panel-applet/nexaris-panel-applet.c',
  'libnexaris-panel-applet/nexaris-panel-applet-factory.h',
  'libnexaris-panel-applet/nexaris-panel-applet-factory.c',
  'libnexaris-panel-applet/nexaris-panel-applet-gsettings.c',
  'libnexaris-panel-applet/nexaris-panel-applet-gsettings.h',
  'libnexaris-panel-applet/panel-applet-private.h',
  libnexaris_panel_applet_marshal,
  libnexaris_panel_applet_enums_c,
  libnexaris_panel_applet_enums_h,
]

libnexaris_panel_applet_lib = library('nexaris-panel-applet-4',
  libnexaris_panel_applet_sources,
  version: '@0@.@1@.@2@'.format(libnexaris_panel_applet_current, libnexaris_panel_applet_age, libnexaris_panel_applet_revision),
  include_directories: libnexaris_panel_applet_inc,
  dependencies: libnexaris_panel_applet_deps,
  c_args: disable_deprecated_flags,
  install: true,
)

install_headers(
  'libnexaris-panel-applet/nexaris-panel-applet.h',
  'libnexaris-panel-applet/nexaris-panel-applet-gsettings.h',
  subdir: 'nexaris-panel-@0@/libnexaris-panel-applet'.format(nexaris_panel_api_version),
)

pkg = import('pkgconfig')
pkg.generate(libnexaris_panel_applet_lib,
  filebase: 'libnexaris-panelapplet-@0@'.format(nexaris_panel_api_version),
  name: 'libnexaris-panel-applet-4',
  description: 'libnexaris-panel-applet-4',
  version: nexaris_panel_version,
  requires: ['glib-2.0', 'gio-2.0', gtk_dep.name()],
  subdirs: 'nexaris-panel-@0@/libnexaris-panel-applet'.format(nexaris_panel_api_version),
  install_dir: join_paths(nexaris_panel_libdir, 'pkgconfig'),
)

# introspection for libnexaris-panel-applet
if enable_introspection.allowed()
  introspection_sources = [
    'libnexaris-panel-applet/nexaris-panel-applet.c',
    'libnexaris-panel-applet/nexaris-panel-applet.h',
    'libnexaris-panel-applet/nexaris-panel-applet-gsettings.c',
    'libnexaris-panel-applet/nexaris-panel-applet-gsettings.h',
  ]
  built_introspection_sources = [
    libnexaris_panel_applet_enums_c,
    libnexaris_panel_applet_enums_h,
  ]

  nexaris_panel_applet_gir = gnome.generate_gir(libnexaris_panel_applet_lib,
    sources: introspection_sources + built_introspection_sources,
    nsversion: nexaris_panel_gir_version,
    namespace: nexaris_panel_gir_ns,
    symbol_prefix: 'nexaris_panel',
    identifier_prefix: 'NexarisPanel',
    export_packages: 'libnexaris-panelapplet-@0@'.format(nexaris_panel_api_version),
    includes: ['GObject-2.0', 'Gtk-4.0', 'Gio-2.0'],
    install: true,
    extra_args: [
      '--warn-all',
      '--add-include-path=@0@'.format(meson.current_source_dir() / 'libnexaris-panel-applet'),
    ],
  )
endif

subdir('nexaris-panel')
subdir('applets')

gtk_doc_dep = dependency('gtk-doc', required: enable_gtk_doc)
if gtk_doc_dep.found()
  subdir('doc')
endif

itstool = find_program('itstool', required: enable_help)
if enable_help.allowed() and itstool.found()
  subdir('help')
endif

configure_file(
  output: 'config.h',
  configuration: config_h,
)

summary({
  'Maintainer mode': false,
  'Use *_DISABLE_DEPRECATED': enable_deprecation_flags,
  'Applets to build in-process': in_process_applets.length() > 0 ? in_process_applets : ['(none)'],
  'Wayland support': have_wayland,
  'X11 support': have_x11,
  'XRandr support': have_randr,
  'Evolution Data Server support': have_eds,
  'Build introspection support': enable_introspection,
  'Build gtk-doc documentation': enable_gtk_doc,
}, section: 'nexaris-panel')
