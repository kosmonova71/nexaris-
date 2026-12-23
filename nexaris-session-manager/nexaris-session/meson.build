# Generated sources: GObject marshalers
gsm_marshal_h = custom_target(
    'gsm-marshal-h',
    input: 'gsm-marshal.list',
    output: 'gsm-marshal.h',
    command: ['sh', '-c', '"$0" --header "$1" --prefix=gsm_marshal > "$2"', glib_genmarshal, '@INPUT@', '@OUTPUT@'],
)

gsm_marshal_c = custom_target(
    'gsm-marshal-c',
    input: 'gsm-marshal.list',
    output: 'gsm-marshal.c',
    command: ['sh', '-c', '"$0" --body "$1" --prefix=gsm_marshal > "$2"', glib_genmarshal, '@INPUT@', '@OUTPUT@'],
)

# Generated sources: GDBus interface for org.gnome.SessionManager.App
# (gdbus-codegen generates both .h and .c in a single run)
gdbus_app = custom_target(
    'org.gnome.SessionManager.App',
    input: 'org.gnome.SessionManager.App.xml',
    output: ['org.gnome.SessionManager.App.h', 'org.gnome.SessionManager.App.c'],
    command: [
        gdbus_codegen,
        '--interface-prefix', 'org.gnome.SessionManager.App.',
        '--generate-c-code', '@OUTDIR@/org.gnome.SessionManager.App',
        '--c-namespace', 'Gsm',
        '--annotate', 'org.gnome.SessionManager.App', 'org.gtk.GDBus.C.Name', 'ExportedApp',
        '@INPUT@',
    ],
)

gsm_app_h = gdbus_app[0]
gsm_app_c = gdbus_app[1]

# Generated sources: dbus-glib binding tool glue headers
dbus_glue = [
    ['gsm-manager-glue.h', 'org.gnome.SessionManager.xml', 'gsm_manager'],
    ['gsm-client-glue.h', 'org.gnome.SessionManager.Client.xml', 'gsm_client'],
    ['gsm-inhibitor-glue.h', 'org.gnome.SessionManager.Inhibitor.xml', 'gsm_inhibitor'],
    ['gsm-presence-glue.h', 'org.gnome.SessionManager.Presence.xml', 'gsm_presence'],
]

dbus_glue_targets = []
foreach glue : dbus_glue
    dbus_glue_targets += custom_target(
        glue[0],
        input: glue[1],
        output: glue[0],
        command: [
            dbus_binding_tool,
            '--prefix=' + glue[2],
            '--mode=glib-server',
            '--output=@OUTPUT@',
            '@INPUT@',
        ],
    )
endforeach

# Generated sources: Wayland ext-idle-notify-v1 protocol
wayland_idle_sources = []
if have_wayland
    ext_idle_notify_h = custom_target(
        'ext-idle-notify-v1-client-h',
        input: wayland_idle_notify_xml,
        output: 'ext-idle-notify-v1-client.h',
        command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
    )
    ext_idle_notify_c = custom_target(
        'ext-idle-notify-v1-client-c',
        input: wayland_idle_notify_xml,
        output: 'ext-idle-notify-v1-client.c',
        command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
    )
    wayland_idle_sources = [ext_idle_notify_c, ext_idle_notify_h]
endif

# libgsmutil convenience library (shared with capplet and tools)
libgsmutil = static_library(
    'gsmutil',
    'gsm-util.c',
    'gsm-util.h',
    dependencies: nexaris_session_deps,
    include_directories: include_directories('.'),
)

libgsmutil_dep = declare_dependency(
    link_with: libgsmutil,
    include_directories: include_directories('.'),
)

nexaris_session_sources = [
    'gs-idle-monitor.c',
    'gs-idle-monitor.h',
    'gsm-app.c',
    'gsm-app.h',
    'gsm-autostart-app.c',
    'gsm-autostart-app.h',
    'gsm-client.c',
    'gsm-client.h',
    'gsm-consolekit.c',
    'gsm-consolekit.h',
    'gsm-dbus-client.c',
    'gsm-dbus-client.h',
    'gsm-inhibit-dialog.c',
    'gsm-inhibit-dialog.h',
    'gsm-inhibitor.c',
    'gsm-inhibitor.h',
    'gsm-logout-dialog.c',
    'gsm-logout-dialog.h',
    'gsm-manager.c',
    'gsm-manager.h',
    'gsm-presence.c',
    'gsm-presence.h',
    'gsm-session-save.c',
    'gsm-session-save.h',
    'gsm-store.c',
    'gsm-store.h',
    'gsm-systemd.c',
    'gsm-systemd.h',
    'gsm-xsmp-client.c',
    'gsm-xsmp-client.h',
    'gsm-xsmp-server.c',
    'gsm-xsmp-server.h',
    'mdm.c',
    'mdm.h',
    'mdm-log.c',
    'mdm-log.h',
    'mdm-signal-handler.c',
    'mdm-signal-handler.h',
    'msm-gnome.c',
    'msm-gnome.h',
    'main.c',
    gsm_marshal_h,
    gsm_marshal_c,
    gsm_app_h,
    gsm_app_c,
]

nexaris_session_deps_full = nexaris_session_deps + [libgsmutil_dep, libegg_dep]
nexaris_session_sources += dbus_glue_targets + wayland_idle_sources

nexaris_session_cppflags = [
    '-DLOCALE_DIR="' + join_paths(datadir, 'locale') + '"',
    '-DDATA_DIR="' + join_paths(datadir, 'nexaris-session') + '"',
    '-DLIBEXECDIR="' + libexecdir + '"',
    '-DGTKBUILDER_DIR="' + pkgdatadir + '"',
    '-DI_KNOW_THE_DEVICEKIT_POWER_API_IS_SUBJECT_TO_CHANGE',
]

nexaris_session = executable(
    'nexaris-session',
    nexaris_session_sources,
    dependencies: nexaris_session_deps_full,
    c_args: nexaris_session_cppflags,
    install: true,
    install_dir: bindir,
)

# Noinst test programs
test_inhibit = executable(
    'test-inhibit',
    'test-inhibit.c',
    dependencies: nexaris_session_deps + [libgsmutil_dep],
)

test_client_dbus = executable(
    'test-client-dbus',
    'test-client-dbus.c',
    dependencies: nexaris_session_deps + [libgsmutil_dep],
)
