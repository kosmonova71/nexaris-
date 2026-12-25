project('nexaris-polkit', 'c',
  license : 'GPL2+',
  version : '1.28.1',
  meson_version : '>=0.43'
)

glib_version = '>=2.50'
gtk_version = '>=4.0'
agent_version = '>=0.97'
gobject_version = '>=0.97'

gnome = import('gnome')
i18n = import('i18n')
gettext_package = meson.project_name()
prefix = get_option('prefix')
datadir = join_paths(prefix, get_option('datadir'))
sysconfdir = join_paths(prefix, get_option('sysconfdir'))
libexecdir = join_paths(prefix, get_option('libexecdir'))
# GTK4 port: force-include the GTK3->GTK4 compat shim for every C file.
add_project_arguments('-include', 'polkitnexaris-gtk4-compat.h', language: 'c')

# Dependencies

glib_dep = dependency('glib-2.0', version : glib_version)
gthread_dep = dependency('gthread-2.0')
gtk_dep = dependency('gtk4', version : '>=4.10')
agent_dep = dependency('polkit-agent-1', version : agent_version)
gobject_dep = dependency('polkit-gobject-1', version : gobject_version)
dbusmenu_dep = dependency('dbusmenu-glib-0.4')
gdkpixbuf_dep = dependency('gdk-pixbuf-2.0')
sni_inc = include_directories('../../nexaris-libs/nexaris-sni')

# Optional dependencies

if get_option('accountsservice')
  accountsservice_dep = dependency('accountsservice', required : false)
  build_accountsservice = accountsservice_dep.found()
else
  build_accountsservice = false
endif

# config.h

config_data = configuration_data()
config_data.set_quoted('GETTEXT_PACKAGE', gettext_package)
config_data.set_quoted('NEXARISLOCALEDIR', join_paths(prefix, get_option('localedir')))
config_data.set_quoted('PACKAGE_NAME', meson.project_name())
config_data.set_quoted('PACKAGE_VERSION', meson.project_version())
config_data.set_quoted('VERSION', meson.project_version())
config_data.set_quoted('PKG_DATA_DIR', join_paths(prefix, get_option('datadir'), meson.project_name()))
config_data.set_quoted('PACKAGE_URL', 'https://nexarisdesktop.org')
if build_accountsservice
  config_data.set('HAVE_ACCOUNTSSERVICE', 1)
endif
config_file = configure_file(output : 'config.h', configuration : config_data)
config_inc = include_directories('.')

# C args

c_args = [ 
  '-Wall',
  '-Wcast-align',
  '-Wtype-limits',
  '-Wclobbered',
  '-Wempty-body',
  '-Wignored-qualifiers',
  '-Wmissing-prototypes',
  '-Wnested-externs',
  '-Wpointer-arith',
  '-Wno-sign-compare',
  '-Wformat-security',
  '-Wno-deprecated-declarations'
]

# Subdirectories

subdir('po')
subdir('src')

# Summary

summary = [
  'configuration summary:',
  '',
  '                         project: @0@ @1@'.format(meson.project_name(), meson.project_version()),
  '                          prefix: @0@'.format(prefix),
  '                      sysconfdir: @0@'.format(sysconfdir),
  '                 Accountsservice: @0@'.format(build_accountsservice),
  ''
]
message('\n'.join(summary))
