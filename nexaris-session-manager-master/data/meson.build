i18n = import('i18n')

# Session scripts and UI data (pkgdatadir)
install_data('nexaris-wm', install_dir: bindir, rename: 'nexaris-wm')

install_data(
    [
        'session-properties.ui',
        'gsm-inhibit-dialog.ui',
        'hardware-compatibility',
    ],
    install_dir: pkgdatadir,
)

# X session desktop file
i18n.merge_file(
    type: 'desktop',
    po_dir: '../po',
    install_dir: join_paths(datadir, 'xsessions'),
    input: 'nexaris.desktop.in',
    output: 'nexaris.desktop',
)

# Application desktop files
i18n.merge_file(
    type: 'desktop',
    po_dir: '../po',
    install_dir: join_paths(datadir, 'applications'),
    input: 'nexaris-session-properties.desktop.in',
    output: 'nexaris-session-properties.desktop',
)

i18n.merge_file(
    type: 'desktop',
    po_dir: '../po',
    install_dir: join_paths(datadir, 'applications'),
    input: 'nexaris-wm.desktop.in',
    output: 'nexaris-wm.desktop',
)

# GSettings schema
gschema_conf = configuration_data()
gschema_conf.set('GETTEXT_PACKAGE', package_name)
gschema_conf.set('DEFAULT_WM', get_option('default-wm'))
gschema_conf.set('DEFAULT_COMPOSITOR', get_option('default-compositor'))

gschema = configure_file(
    input: 'org.nexaris.session.gschema.xml.in',
    output: 'org.nexaris.session.gschema.xml',
    configuration: gschema_conf,
    install: true,
    install_dir: join_paths(datadir, 'glib-2.0', 'schemas'),
)

# Application icons
hicolor = join_paths(datadir, 'icons', 'hicolor')
foreach size : ['16x16', '22x22', '24x24', '32x32', '48x48']
    install_data(
        'icons/' + size + '/apps/nexaris-session-properties.png',
        install_dir: join_paths(hicolor, size, 'apps'),
        rename: 'nexaris-session-properties.png',
    )
endforeach
install_data(
    'icons/scalable/apps/nexaris-session-properties.svg',
    install_dir: join_paths(hicolor, 'scalable', 'apps'),
    rename: 'nexaris-session-properties.svg',
)
