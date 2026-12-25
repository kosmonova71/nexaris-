po_dir = join_paths(meson.source_root(), 'po')
# Sources

source_files = files(
  '../polkitnexaris-compat.c',
  '../../nexaris-libs/nexaris-sni/nexaris-sni-status-icon.c',
  'main.c',
  'polkitnexarisauthenticationdialog.c',
  'polkitnexarisauthenticator.c',
  'polkitnexarislistener.c'

)

# Build targets

executable('polkit-nexaris-authentication-agent-1',
  sources : [
    config_file,
    source_files
  ],
  dependencies : [
    glib_dep,
    gthread_dep,
    gtk_dep,
    agent_dep,
    gobject_dep,
    dbusmenu_dep,
    gdkpixbuf_dep
  ],
  include_directories : [config_inc, sni_inc],
  c_args : c_args + ['-DPOLKIT_AGENT_I_KNOW_API_IS_SUBJECT_TO_CHANGE'] + ['-DHAVE_CONFIG_H'],
  install : true,
  install_dir: libexecdir
)

# .desktop file

desktop_data = configuration_data()
desktop_data.set('FULL_LIBEXECDIR', libexecdir)
desktop_in_file = configure_file(
  input : 'polkit-nexaris-authentication-agent-1.desktop.in.in',
  output : 'polkit-nexaris-authentication-agent-1.desktop.in',
  configuration : desktop_data
)

i18n.merge_file(
  input : desktop_in_file,
  output : 'polkit-nexaris-authentication-agent-1.desktop',
  type : 'desktop',
  po_dir : po_dir,
  install : true,
  install_dir: join_paths(get_option('sysconfdir'), 'xdg', 'autostart')
)
