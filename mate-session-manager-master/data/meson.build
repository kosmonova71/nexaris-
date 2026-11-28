i18n = import('i18n')

# Session scripts and UI data (pkgdatadir)
install_data('mate-wm', install_dir: bindir)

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
    input: 'mate.desktop.in',
    output: 'mate.desktop',
)

# Application desktop files
i18n.merge_file(
    type: 'desktop',
    po_dir: '../po',
    install_dir: join_paths(datadir, 'applications'),
    input: 'mate-session-properties.desktop.in',
    output: 'mate-session-properties.desktop',
)

i18n.merge_file(
    type: 'desktop',
    po_dir: '../po',
    install_dir: join_paths(datadir, 'applications'),
    input: 'mate-wm.desktop.in',
    output: 'mate-wm.desktop',
)

# GSettings schema
gschema_conf = configuration_data()
gschema_conf.set('GETTEXT_PACKAGE', package_name)
gschema_conf.set('DEFAULT_WM', get_option('default-wm'))
gschema_conf.set('DEFAULT_COMPOSITOR', get_option('default-compositor'))

gschema = configure_file(
    input: 'org.mate.session.gschema.xml.in',
    output: 'org.mate.session.gschema.xml',
    configuration: gschema_conf,
    install: true,
    install_dir: join_paths(datadir, 'glib-2.0', 'schemas'),
)

# Application icons
hicolor = join_paths(datadir, 'icons', 'hicolor')
foreach size : ['16x16', '22x22', '24x24', '32x32', '48x48']
    install_data(
        'icons/' + size + '/apps/mate-session-properties.png',
        install_dir: join_paths(hicolor, size, 'apps'),
    )
endforeach
install_data(
    'icons/scalable/apps/mate-session-properties.svg',
    install_dir: join_paths(hicolor, 'scalable', 'apps'),
)
