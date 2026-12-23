project(
  'nexaris-screensaver', 'c',
  version: '1.28.1',
  meson_version: '>=0.60.0',
  license: 'GPL2+',
  default_options: [
    'warning_level=1',
    'buildtype=debugoptimized',
    'c_std=gnu11',
  ],
)

package_name = meson.project_name()
package_version = meson.project_version()

# GTK4/Wayland port: X11 code paths (gs-window-x11, gs-grab-x11,
# gs-watcher-x11, gs-fade, gs-lock-plug, nexaris-screensaver-dialog,
# gl-helper) can be built with --enable-wayland=auto|enabled|disabled.
# Locking is provided by the nexaris-screensaver-lock client via ext-session-lock-v1.

cc = meson.get_compiler('c')

# Check for Wayland support
have_wayland = dependency('wayland-client', '1.19.0', required: false)
have_wayland_protocols = dependency('wayland-protocols', '1.25', required: false)
have_gtk4 = dependency('gtk4', '4.10', required: true)
have_gtk_layer_shell = dependency('gtk4-layer-shell-0', '1.0', required: false)

config_h = configuration_data()
config_h.set_quoted('PACKAGE', package_name)
config_h.set_quoted('PACKAGE_NAME', package_name)
config_h.set_quoted('PACKAGE_STRING', package_name + ' ' + package_version)
config_h.set_quoted('PACKAGE_VERSION', package_version)
config_h.set_quoted('VERSION', package_version)
config_h.set_quoted('GETTEXT_PACKAGE', package_name)
config_h.set_quoted('NEXARISLOCALEDIR', join_paths(get_option('prefix'), get_option('datadir'), 'locale'))
config_h.set_quoted('LIBEXECDIR', join_paths(get_option('prefix'), get_option('libexecdir')))
config_h.set_quoted('DATADIR', join_paths(get_option('prefix'), get_option('datadir')))
config_h.set_quoted('SYSCONFDIR', get_option('sysconfdir'))
config_h.set_quoted('DBUS_SESSION_SERVICE_DIR',
  join_paths(get_option('datadir'), 'dbus-1', 'services'))

config_h.set_quoted('PAM_PREFIX', get_option('sysconfdir'))

# Features detected by configure.ac that we keep
config_h.set('HAVE_SYS_SELECT_H', 1)
config_h.set('HAVE_UNISTD_H', 1)
config_h.set('HAVE_CRYPT_H', 0)
config_h.set('HAVE_SETPRIORITY', 1)
config_h.set('HAVE_PRIO_PROCESS', 1)
config_h.set('HAVE_PAM_FAIL_DELAY', 1)
config_h.set('HAVE_SYSLOG', 1)
config_h.set('HAVE_SETRLIMIT', 1)
config_h.set('HAVE_GETRESUID', 1)
config_h.set('HAVE_SETRESUID', 1)
config_h.set('HAVE_SETENV', 1)
config_h.set('HAVE_UNSETENV', 1)
config_h.set('HAVE_CLEARENV', 1)
config_h.set('HAVE_SIGACTION', 1)
config_h.set('HAVE_REALPATH', 1)
config_h.set('STDC_HEADERS', 1)
config_h.set('HAVE_SYS_TYPES_H', 1)
config_h.set('HAVE_SYS_STAT_H', 1)
config_h.set('HAVE_STDLIB_H', 1)
config_h.set('HAVE_STRING_H', 1)
config_h.set('HAVE_MEMORY_H', 1)
config_h.set('HAVE_STRINGS_H', 1)
config_h.set('HAVE_INTTYPES_H', 1)
config_h.set('HAVE_STDINT_H', 1)
config_h.set('HAVE_UNISTD_H', 1)

# Wayland and GTK4 features
config_h.set('HAVE_WAYLAND', have_wayland.found() ? 1 : 0)
config_h.set('HAVE_GTK4', 1)
config_h.set('HAVE_GTK4_LAYER_SHELL', have_gtk_layer_shell.found() ? 1 : 0)

if have_wayland.found()
  config_h.set('ENABLE_WAYLAND', 'yes')
else
  config_h.set('ENABLE_WAYLAND', 'no')
endif

if have_gtk4.found()
  config_h.set('ENABLE_GTK4', 'yes')
else
  config_h.set('ENABLE_GTK4', 'no')
endif

# PAM support for the lock client. dependency('pam') needs pam.pc
# (pam-devel); fall back to a raw -lpam + header check.
pam_dep = dependency('pam', required: false)
if not pam_dep.found()
  if cc.has_header('security/pam_appl.h')
    pam_lib = cc.find_library('pam', required: false)
    if pam_lib.found()
      pam_dep = declare_dependency(dependencies: pam_lib)
    endif
  endif
endif
if pam_dep.found()
  config_h.set('HAVE_PAM', 1)
  # Fedora's libpam uses the two-argument pam_strerror().
  config_h.set('PAM_STRERROR_TWO_ARGS', 1)
endif

configure_file(
  output: 'config.h',
  configuration: config_h,
)

add_project_arguments(
  '-include', 'config.h',
  '-I' + meson.project_build_root(),
  '-I' + meson.project_source_root(),
  # matemu-tree.h (pulled in by the force-included compat shim) requires
  # this opt-in on every target, not just the ones that included it first.
  '-DNexarisMENU_I_KNOW_THIS_IS_UNSTABLE',
  language: 'c')

# GTK4 port: force-include the GTK3->GTK4 compat shim for every C file.
add_project_arguments('-include', 'nexaris-screensaver-gtk4-compat.h', language: 'c')

# wayland protocol codegen
if have_wayland.found()
  wayland_scanner_dep = dependency('wayland-scanner', required: true)
  wayland_protocols_dep = dependency('wayland-protocols', required: true)
  wayland_client_dep = dependency('wayland-client', required: true)
endif

subdir('src')
subdir('savers')
subdir('data')
