schemas_data = configuration_data()
schemas_data.set('GETTEXT_PACKAGE', meson.project_name())
schemas_data.set('datadir', nexaris_dt_datadir)

schemas_in = [
  'org.nexaris.background.gschema.xml',
]

schemas = []
foreach s: schemas_in
  schemas += configure_file(
    input: '@0@.in'.format(s),
    output: '@0@'.format(s),
    configuration: schemas_data,
  )
endforeach

schemas += [
  'org.nexaris.accessibility-keyboard.gschema.xml',
  'org.nexaris.accessibility-startup.gschema.xml',
  'org.nexaris.applications-at-mobility.gschema.xml',
  'org.nexaris.applications-at-visual.gschema.xml',
  'org.nexaris.applications-browser.gschema.xml',
  'org.nexaris.applications-calculator.gschema.xml',
  'org.nexaris.applications-messenger.gschema.xml',
  'org.nexaris.applications-office.gschema.xml',
  'org.nexaris.applications-terminal.gschema.xml',
  'org.nexaris.debug.gschema.xml',
  'org.nexaris.file-views.gschema.xml',
  'org.nexaris.interface.gschema.xml',
  'org.nexaris.lockdown.gschema.xml',
  'org.nexaris.sound.gschema.xml',
  'org.nexaris.thumbnail-cache.gschema.xml',
  'org.nexaris.thumbnailers.gschema.xml',
  'org.nexaris.typing-break.gschema.xml',
]

install_data(schemas,
  install_dir: join_paths(get_option('datadir'), 'glib-2.0/schemas'),
)
