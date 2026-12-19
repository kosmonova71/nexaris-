# Core nexaris-screensaver sources (GTK4/Wayland port)
#
# Wayland-only build. X11 backend files (gs-window-x11, gs-grab-x11,
# gs-watcher-x11, gs-lock-plug, nexaris-screensaver-dialog,
# nexaris-screensaver-gl-helper, gs-visual-gl) have been removed. Locking is
# delegated to the nexaris-screensaver-lock client via ext-session-lock-v1.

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
    'echo \'#include "gs-marshal.h"\' > @OUTPUT0@ && ' +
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
libnexaris_menu_dep = dependency('libnexaris-menu', required: false)
libsystemd_dep = dependency('libsystemd', required: false)
xkbcommon_dep = dependency('xkbcommon', required: false)
crypt_dep = meson.get_compiler('c').find_library('crypt', required: false)

core_deps = [
  gtk_dep, gdk_pixbuf_dep, cairo_dep, pango_dep, pangocairo_dep,
  glib_dep, gio_dep, gobject_dep, gio_unix_dep,
]
foreach d : [dbus_glib_dep, libnotify_dep, libnexaris_menu_dep,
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
# nexaris-screensaver (session daemon)
# ---------------------------------------------------------------------------

nexaris_screensaver_sources = files(
  'nexaris-screensaver.c',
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

nexaris_screensaver = executable(
  'nexaris-screensaver',
  nexaris_screensaver_sources,
  include_directories: src_inc,
  dependencies: core_deps,
  c_args: [
    '-DNexaris_SCREENSAVER',
    '-DPAM_SERVICE_NAME="nexaris-screensaver"',
    '-DNexarisMENU_I_KNOW_THIS_IS_UNSTABLE',
    '-DLIBEXECDIR="' + get_option('prefix') / get_option('libexecdir') + '"',
    '-DPKGLIBEXECDIR="' + get_option('prefix') / get_option('libexecdir') / 'nexaris-screensaver' + '"',
    '-DSAVERDIR="' + get_option('prefix') / get_option('libexecdir') / 'nexaris-screensaver' + '"',
  ],
  link_args: ['-export-dynamic'],
  install: true,
)

# ---------------------------------------------------------------------------
# nexaris-screensaver-lock (ext-session-lock-v1 lock client)
# ---------------------------------------------------------------------------

nexaris_screensaver_lock = executable(
  'nexaris-screensaver-lock',
  'nexaris-screensaver-lock.c',
  auth_sources + util_sources + wayland_protocols,
  include_directories: src_inc,
  dependencies: core_deps + auth_deps,
  c_args: ['-D_GNU_SOURCE', '-DPAM_SERVICE_NAME="nexaris-screensaver"'],
  install: true,
  install_dir: join_paths(get_option('libexecdir'), 'nexaris-screensaver'),
)

# ---------------------------------------------------------------------------
# nexaris-screensaver-command (D-Bus control client, no GTK)
# ---------------------------------------------------------------------------

nexaris_screensaver_command = executable(
  'nexaris-screensaver-command',
  'nexaris-screensaver-command.c',
  include_directories: src_inc,
  dependencies: [glib_dep, gio_dep, gobject_dep, dbus_glib_dep],
  install: true,
)

# ---------------------------------------------------------------------------
# nexaris-screensaver-preferences (GTK4 UI)
# ---------------------------------------------------------------------------

glib_compile_resources = find_program('glib-compile-resources', required: false)
nexaris_desktop_dep = dependency('nexaris-desktop-2.0', required: false)

screensaver_resources = []
if glib_compile_resources.found()
  screensaver_resources += custom_target(
    'nexaris-screensaver-preferences-resources.c',
    input: '../data/org.nexaris.screensaver.gresource.xml',
    output: 'nexaris-screensaver-preferences-resources.c',
    command: [
      glib_compile_resources.full_path(),
      '--target', '@OUTPUT@',
      '--sourcedir', meson.current_source_dir() / '../data',
      '--generate-source',
      '--c-name', 'screensaver',
      '@INPUT@',
    ],
    depend_files: '../data/nexaris-screensaver-preferences.ui',
  )
  screensaver_resources += custom_target(
    'nexaris-screensaver-preferences-resources.h',
    input: '../data/org.nexaris.screensaver.gresource.xml',
    output: 'nexaris-screensaver-preferences-resources.h',
    command: [
      glib_compile_resources.full_path(),
      '--target', '@OUTPUT@',
      '--sourcedir', meson.current_source_dir() / '../data',
      '--generate-header',
      '--c-name', 'screensaver',
      '@INPUT@',
    ],
    depend_files: '../data/nexaris-screensaver-preferences.ui',
  )
endif

prefs_deps = core_deps
if nexaris_desktop_dep.found()
  prefs_deps += nexaris_desktop_dep
endif

nexaris_screensaver_preferences = executable(
  'nexaris-screensaver-preferences',
  'nexaris-screensaver-preferences.c',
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
    '-DNexarisMENU_I_KNOW_THIS_IS_UNSTABLE',
    '-DLIBEXECDIR="' + get_option('prefix') / get_option('libexecdir') + '"',
    '-DPKGLIBEXECDIR="' + get_option('prefix') / get_option('libexecdir') / 'nexaris-screensaver' + '"',
    '-DSAVERDIR="' + get_option('prefix') / get_option('libexecdir') / 'nexaris-screensaver' + '"',
  ],
  install: true,
)
