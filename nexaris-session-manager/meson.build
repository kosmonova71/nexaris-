project(
    'nexaris-session-manager',
    'c',
    version: '1.29.0',
    license: 'GPL2',
    meson_version: '>=0.47.0',
    default_options : [ 'warning_level=1', 'buildtype=debugoptimized', 'c_std=c11']
)

package_name = meson.project_name()
package_version = meson.project_version()

cc = meson.get_compiler('c')

# Options
enable_deprecation_flags = get_option('enable-deprecation-flags')
enable_startup_notification = get_option('startup-notification')
enable_systemd = get_option('systemd')

# Installation directories
prefix = get_option('prefix')
libdir = join_paths(prefix, get_option('libdir'))
datadir = join_paths(prefix, get_option('datadir'))
bindir = join_paths(prefix, get_option('bindir'))
libexecdir = join_paths(prefix, get_option('libexecdir'))
pkgdatadir = join_paths(datadir, package_name)

# GTK dependency - GTK4 only
gtk_dep = dependency('gtk4', version: '>= 4.0.0')
glib_dep = dependency('glib-2.0', version: '>= 2.50.0')
gio_dep = dependency('gio-2.0', version: '>= 2.25.0')
gio_unix_dep = dependency('gio-unix-2.0', required: true)

# Other dependencies
dconf_dep = dependency('dconf', version: '>= 0.13.4', required: false)
libsystemd_dep = dependency('libsystemd', required: enable_systemd)
libstartup_dep = dependency('libstartup-notification-1.0', version: '>= 0.5', required: enable_startup_notification)
nexaris_desktop_dep = dependency('nexaris-desktop-2.0', required: true)
dbus_glib_dep = dependency('dbus-glib-1', version: '>= 0.76', required: true)

x11_dep = dependency('x11', required: false)
sm_dep = dependency('sm', required: true)
ice_dep = dependency('ice', required: true)
xext_dep = dependency('xext', required: false)
xau_dep = dependency('xau', required: false)
xtst_dep = dependency('xtst', required: false)
xrender_dep = dependency('xrender', required: false)
xtrans_dep = dependency('xtrans', required: false)

wayland_dep = dependency('wayland-client', required: false)
wayland_scanner = find_program('wayland-scanner', required: false)
have_wayland = wayland_dep.found() and wayland_scanner.found()
if wayland_dep.found() and not wayland_scanner.found()
    error('wayland-scanner not found but is required for Wayland support (it is part of wayland-devel)')
endif

wayland_protocols_datadir = ''
wayland_idle_notify_xml = ''
if have_wayland
    wp = dependency('wayland-protocols', required: false)
    if wp.found()
        wayland_protocols_datadir = wp.get_variable('pkgdatadir')
    else
        wayland_protocols_datadir = '/usr/share/wayland-protocols'
    endif
    wayland_idle_notify_xml = wayland_protocols_datadir + '/staging/ext-idle-notify/ext-idle-notify-v1.xml'
    if run_command('test', '-f', wayland_idle_notify_xml, check: false).returncode() != 0
        # Fall back to a locally installed copy (e.g. local-rpms prefix)
        candidate = join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'share', 'wayland-protocols', 'staging', 'ext-idle-notify', 'ext-idle-notify-v1.xml')
        if run_command('test', '-f', candidate, check: false).returncode() == 0
            wayland_idle_notify_xml = candidate
        else
            error('ext-idle-notify-v1.xml not found; install wayland-protocols or point PKG_CONFIG_PATH at it')
        endif
    endif
endif

dbus_binding_tool = find_program('dbus-binding-tool', required: true)
gdbus_codegen = find_program('gdbus-codegen', required: true)
glib_genmarshal = find_program('glib-genmarshal', required: true)

# Optional components
canberra_dep = dependency('libcanberra', required: false)
glesv2_dep = dependency('glesv2', required: false)
egl_dep = dependency('egl', required: false)
epoxy_dep = dependency('epoxy', required: false)
gl_dep = dependency('gl', required: false)
xcomposite_dep = dependency('xcomposite', required: false)

# Config header
config_h = configuration_data()
config_h.set_quoted('PACKAGE', package_name)
config_h.set_quoted('PACKAGE_NAME', package_name)
config_h.set_quoted('PACKAGE_STRING', package_name + ' ' + package_version)
config_h.set_quoted('VERSION', package_version)
config_h.set_quoted('PACKAGE_VERSION', package_version)
config_h.set_quoted('GETTEXT_PACKAGE', package_name)
config_h.set('HAVE_STARTUP_NOTIFICATION', libstartup_dep.found())
config_h.set('HAVE_SYSTEMD', libsystemd_dep.found())
if dconf_dep.found()
    config_h.set('HAVE_DCONF', '1')
else
    config_h.set('HAVE_DCONF', '0')
endif

# X11 support requires both libX11 and a GTK4 build with the X11 backend
# (GDK_WINDOWING_X11); a Wayland-only GTK4 cannot use the X11 code paths.
gtk4_has_x11 = cc.compiles('''
#include <gtk/gtk.h>
#ifndef GDK_WINDOWING_X11
#error "GTK4 was built without the X11 backend"
#endif
int main (void) { return 0; }
''', name: 'GTK4 X11 backend check', dependencies: gtk_dep)
have_x11 = x11_dep.found() and gtk4_has_x11
if x11_dep.found() and not gtk4_has_x11
    message('libX11 found but GTK4 has no X11 backend: X11 support disabled')
endif

build_xtest = have_x11 and xtst_dep.found()
if build_xtest
    config_h.set('HAVE_XTEST', 1)
endif

build_xrender = have_x11 and xrender_dep.found()
if build_xrender
    config_h.set('HAVE_XRENDER', 1)
endif

build_xsync = have_x11 and cc.has_header('X11/extensions/sync.h', prefix: '#include <X11/Xlib.h>')
if build_xsync
    config_h.set('HAVE_XSYNC', 1)
endif

build_xtrans = xtrans_dep.found()
if build_xtrans
    config_h.set('HAVE_XTRANS', 1)
endif

if have_wayland
    config_h.set('HAVE_WAYLAND', 1)
endif

if canberra_dep.found()
    config_h.set('HAVE_LIBCANBERRA', 1)
endif

build_glesv2 = glesv2_dep.found() and egl_dep.found()
if build_glesv2
    config_h.set('HAVE_GLESV2', 1)
endif

if libsystemd_dep.found()
    sv = libsystemd_dep.version()
    if sv != '' and sv.version_compare('<248')
        config_h.set('SYSTEMD_STRICT_ENV', 1)
    endif
endif

config_h.set_quoted('DEFAULT_WM', get_option('default-wm'))
config_h.set_quoted('DEFAULT_COMPOSITOR', get_option('default-compositor'))

configure_file(
    output: 'config.h',
    configuration: config_h
)

# Common flags
common_flags = [
    '-DHAVE_CONFIG_H',
    '-D_GNU_SOURCE',
    '-I' + meson.build_root(),
]

add_project_arguments(common_flags, language: 'c')

# Add deprecation flags if enabled
if get_option('enable-deprecation-flags')
    common_flags += '-Werror=format-security'
    common_flags += '-Werror=format=2'
endif

# Shared dependency set for all subdirectories
nexaris_session_deps = [
    glib_dep,
    gio_dep,
    gio_unix_dep,
    gtk_dep,
    dbus_glib_dep,
    nexaris_desktop_dep,
    sm_dep,
    ice_dep,
]
if have_x11
    nexaris_session_deps += [x11_dep, xext_dep, xau_dep]
endif
if build_xtest
    nexaris_session_deps += [xtst_dep]
endif
if build_xrender
    nexaris_session_deps += [xrender_dep]
endif
if build_xtrans
    nexaris_session_deps += [xtrans_dep]
endif
if have_wayland
    nexaris_session_deps += [wayland_dep]
endif
if canberra_dep.found()
    nexaris_session_deps += [canberra_dep]
endif
if libsystemd_dep.found()
    nexaris_session_deps += [libsystemd_dep]
endif

# Source directories
srcdir = meson.current_source_dir()

# libegg desktop-file helper (only eggdesktopfile is used)
libegg_inc = include_directories('nexaris-submodules/libegg')
libegg = static_library(
    'libegg',
    'nexaris-submodules/libegg/eggdesktopfile.c',
    'nexaris-submodules/libegg/eggdesktopfile.h',
    dependencies: [glib_dep, gio_dep, gtk_dep] + (have_x11 ? [x11_dep] : []),
    include_directories: libegg_inc,
)
libegg_dep = declare_dependency(
    link_with: libegg,
    include_directories: libegg_inc,
)

# subdirs
subdir('data')
subdir('nexaris-session')
# nexaris-session-properties (capplet) was GTK3-only and has been removed.
subdir('tools')
subdir('po')
subdir('wayfire')
subdir('labwc')
subdir('doc')

# Install script
meson.add_install_script('meson_post_install.py', libdir, datadir, bindir)
