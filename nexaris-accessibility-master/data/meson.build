dbus_services_dir = join_paths(get_option('datadir'), 'dbus-1', 'services')
applications_dir = join_paths(get_option('datadir'), 'applications')
schemas_dir = join_paths(get_option('datadir'), 'glib-2.0', 'schemas')

install_data('org.nexaris.Accessibility.service',
  install_dir: dbus_services_dir)

install_data('org.nexaris.accessibility.gschema.xml',
  install_dir: schemas_dir)

install_data('nexaris-accessibility.desktop',
  install_dir: applications_dir)
