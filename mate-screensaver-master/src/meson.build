# Core mate-screensaver sources (GTK4/Wayland port)
#
# Wayland-only build: the X11 backend files (gs-window-x11, gs-grab-x11,
# gs-watcher-x11, gs-fade, gs-manager, gs-lock-plug, mate-screensaver-dialog,
# mate-screensaver-preferences, gl-helper) are not built yet. Locking is
# delegated to the mate-screensaver-lock client via ext-session-lock-v1.

glib_genmarshal = find_program('glib-genmarshal')
wayland_scanner = find_program('wayland-scanner', required: false)

# ---------------------------------------------------------------------------
# Generated sources: gs-marshal + wayland protocols
# ---------------------------------------------------------------------------

marshal_files = custom_target(
  'gs-marshal',
  input: 'gs-marshal.list',
  output: ['gs-marshal.c', 'gs-marshal.h'],
  command: [
    'sh', '-c',
    glib_genmarshal.full_path() + ' --prefix=gs_marshal --header @INPUT@ > @OUTPUT1@ && ' +
    'printf \'#include "gs-marshal.h"\\n\' > @OUTPUT0@ && ' +
    glib_genmarshal.full_path() + ' --prefix=gs_marshal --body @INPUT@ >> @OUTPUT0@',
  ],
)

wayland_protocols = []
wayland_dep = dependency('wayland-client', required: false)

if wayland_dep.found() and wayland_scanner.found()
  foreach proto : ['ext-session-lock-v1', 'ext-idle-notify-v1']
    wayland_protocols += custom_target(
      proto + '-protocol',
      input: 'wayland/' + proto + '.xml',
      output: [proto + '-client-protocol.h', proto + '-protocol.c'],
      command: [
        'sh', '-c',
        wayland_scanner.full_path() + ' client-header @INPUT@ @OUTPUT0@ && ' +
        wayland_scanner.full_path() + ' private-code @INPUT@ @OUTPUT1@',
      ],
    )
  endforeach
endif

src_inc = include_directories('.')

# ---------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------

gtk_dep = dependency('gtk4')
gdk_pixbuf_dep = dependency('gdk-pixbuf-2.0')
cairo_dep = dependency('cairo')
pango_dep = dependency('pango')
pangocairo_dep = dependency('pangocairo')
glib_dep = dependency('glib-2.0')
gio_dep = dependency('gio-2.0')
gio_unix_dep = dependency('gio-unix-2.0', required: false)
gobject_dep = dependency('gobject-2.0')
dbus_glib_dep = dependency('dbus-glib-1', required: false)
libnotify_dep = dependency('libnotify', required: false)
libmate_menu_dep = dependency('libmate-menu', required: false)
libsystemd_dep = dependency('libsystemd', required: false)
xkbcommon_dep = dependency('xkbcommon', required: false)
crypt_dep = meson.get_compiler('c').find_library('crypt', required: false)

core_deps = [
  gtk_dep, gdk_pixbuf_dep, cairo_dep, pango_dep, pangocairo_dep,
  glib_dep, gio_dep, gobject_dep, gio_unix_dep,
]
foreach d : [dbus_glib_dep, libnotify_dep, libmate_menu_dep,
             libsystemd_dep, xkbcommon_dep, wayland_dep, crypt_dep]
  if d.found()
    core_deps += d
  endif
endforeach

# ---------------------------------------------------------------------------
# Shared non-GTK sources used by several binaries
# ---------------------------------------------------------------------------

# PAM (gs-auth-pam) is the only auth backend that works for an
# unprivileged lock client: it delegates the privileged password check
# to pam_unix/unix_chkpwd. gs-auth-pwent reads /etc/shadow directly
# and can never succeed as a normal user.
if pam_dep.found()
  auth_sources = files('gs-auth-pam.c')
  auth_deps = [pam_dep]
else
  auth_sources = files('gs-auth-pwent.c')
  auth_deps = []
endif
util_sources = files(
  'gs-debug.c',
  'subprocs.c',
)

# ---------------------------------------------------------------------------
# mate-screensaver (session daemon)
# ---------------------------------------------------------------------------

mate_screensaver_sources = files(
  'mate-screensaver.c',
  'gs-monitor.c',
  'gs-manager-wayland.c',
  'gs-grab-wayland.c',
  'gs-fade-wayland.c',
  'gs-watcher-wayland.c',
  'gs-listener-dbus.c',
  'gs-prefs.c',
  'gs-theme-manager.c',
  'gs-job.c',
) + util_sources + [marshal_files] + wayland_protocols

mate_screensaver = executable(
  'mate-screensaver',
  mate_screensaver_sources,
  include_directories: src_inc,
  dependencies: core_deps,
  c_args: [
    '-DMATE_SCREENSAVER',
    '-DPAM_SERVICE_NAME="mate-screensaver"',
    '-DMATEMENU_I_KNOW_THIS_IS_UNSTABLE',
    '-DLIBEXECDIR="' + get_option('prefix') / get_option('libexecdir') + '"',
    '-DPKGLIBEXECDIR="' + get_option('prefix') / get_option('libexecdir') / 'mate-screensaver' + '"',
    '-DSAVERDIR="' + get_option('prefix') / get_option('libexecdir') / 'mate-screensaver' + '"',
    '-DMATE_SCREENSAVER_GL_HELPER_PATH="' + get_option('prefix') / get_option('libexecdir') / 'mate-screensaver-gl-helper' + '"',
  ],
  link_args: ['-export-dynamic'],
  install: true,
)

# ---------------------------------------------------------------------------
# mate-screensaver-lock (ext-session-lock-v1 lock client)
# ---------------------------------------------------------------------------

mate_screensaver_lock = executable(
  'mate-screensaver-lock',
  'mate-screensaver-lock.c',
  auth_sources + util_sources + wayland_protocols,
  include_directories: src_inc,
  dependencies: core_deps + auth_deps,
  c_args: ['-D_GNU_SOURCE', '-DPAM_SERVICE_NAME="mate-screensaver"'],
  install: true,
  install_dir: join_paths(get_option('libexecdir'), 'mate-screensaver'),
)

# ---------------------------------------------------------------------------
# mate-screensaver-command (D-Bus control client, no GTK)
# ---------------------------------------------------------------------------

mate_screensaver_command = executable(
  'mate-screensaver-command',
  'mate-screensaver-command.c',
  include_directories: src_inc,
  dependencies: [glib_dep, gio_dep, gobject_dep, dbus_glib_dep],
  install: true,
)

# ---------------------------------------------------------------------------
# mate-screensaver-preferences (GTK4 UI)
# ---------------------------------------------------------------------------

glib_compile_resources = find_program('glib-compile-resources', required: false)
mate_desktop_dep = dependency('mate-desktop-2.0', required: false)

screensaver_resources = []
if glib_compile_resources.found()
  screensaver_resources += custom_target(
    'mate-screensaver-preferences-resources.c',
    input: '../data/org.mate.screensaver.gresource.xml',
    output: 'mate-screensaver-preferences-resources.c',
    command: [
      glib_compile_resources.full_path(),
      '--target', '@OUTPUT@',
      '--sourcedir', meson.current_source_dir() / '../data',
      '--generate-source',
      '--c-name', 'screensaver',
      '@INPUT@',
    ],
    depend_files: '../data/mate-screensaver-preferences.ui',
  )
  screensaver_resources += custom_target(
    'mate-screensaver-preferences-resources.h',
    input: '../data/org.mate.screensaver.gresource.xml',
    output: 'mate-screensaver-preferences-resources.h',
    command: [
      glib_compile_resources.full_path(),
      '--target', '@OUTPUT@',
      '--sourcedir', meson.current_source_dir() / '../data',
      '--generate-header',
      '--c-name', 'screensaver',
      '@INPUT@',
    ],
    depend_files: '../data/mate-screensaver-preferences.ui',
  )
endif

prefs_deps = core_deps
if mate_desktop_dep.found()
  prefs_deps += mate_desktop_dep
endif

mate_screensaver_preferences = executable(
  'mate-screensaver-preferences',
  'mate-screensaver-preferences.c',
  'copy-theme-dialog.c',
  'copy-theme-dialog.h',
  'gs-theme-manager.c',
  'gs-theme-manager.h',
  'gs-job.c',
  'gs-job.h',
  util_sources + screensaver_resources,
  include_directories: src_inc,
  dependencies: prefs_deps,
  c_args: [
    '-D_GNU_SOURCE',
    '-DMATEMENU_I_KNOW_THIS_IS_UNSTABLE',
    '-DLIBEXECDIR="' + get_option('prefix') / get_option('libexecdir') + '"',
    '-DPKGLIBEXECDIR="' + get_option('prefix') / get_option('libexecdir') / 'mate-screensaver' + '"',
    '-DSAVERDIR="' + get_option('prefix') / get_option('libexecdir') / 'mate-screensaver' + '"',
    '-DMATE_SCREENSAVER_GL_HELPER_PATH="' + get_option('prefix') / get_option('libexecdir') / 'mate-screensaver-gl-helper' + '"',
  ],
  install: true,
)
