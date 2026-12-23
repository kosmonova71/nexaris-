project('nexaris-keyring', 'c', version: '1.0.0')

# Dependencies
glib_dep = dependency('glib-2.0')
gio_dep = dependency('gio-2.0')
gio_unix_dep = dependency('gio-unix-2.0')
openssl_dep = dependency('openssl')
json_glib_dep = dependency('json-glib-1.0')

# Shared library
store_sources = [
  'src/keyring-store.c',
]

backend_sources = [
  'src/keyring-backend.c',
]

shared_library('nexaris-keyring',
  backend_sources + store_sources,
  dependencies: [glib_dep, gio_dep, openssl_dep, json_glib_dep],
  install: true
)

# D-Bus daemon
executable('nexaris-keyring',
  ['src/secret-service.c'] + store_sources,
  dependencies: [glib_dep, gio_dep, gio_unix_dep, openssl_dep, json_glib_dep],
  install: true,
  install_dir: get_option('libexecdir')
)

# D-Bus session activation for org.freedesktop.secrets
install_data('data/org.freedesktop.secrets.service',
  install_dir: join_paths(get_option('datadir'), 'dbus-1', 'services'))