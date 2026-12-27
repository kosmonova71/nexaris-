# Compositor configuration template (installed to pkgdatadir)
configure_file(
    input: 'wayfire.ini.in',
    output: 'wayfire.ini',
    configuration: configuration_data(),
    install: true,
    install_dir: pkgdatadir,
)

# Screenshot helper (grim + slurp -> swappy annotation editor).
# Installed as 0644; meson_post_install.py restores the exec bit.
configure_file(
    input: 'nexaris-screenshot',
    output: 'nexaris-screenshot',
    configuration: configuration_data(),
    install: true,
    install_dir: bindir,
)

# Media-keys helper, run by the media-key bindings in wayfire.ini.
# Installed as 0644; meson_post_install.py restores the exec bit.
configure_file(
    input: 'nexaris-media-keys',
    output: 'nexaris-media-keys',
    configuration: configuration_data(),
    install: true,
    install_dir: bindir,
)

# Session launcher script; executable bit is set by meson_post_install.py
startmewayland_conf = configuration_data()
startmewayland_conf.set('DEFAULT_COMPOSITOR', get_option('default-compositor'))
startmewayland_conf.set('pkgdatadir', pkgdatadir)

configure_file(
    input: 'startmatewayland.in',
    output: 'startnexariswayland',
    configuration: startmewayland_conf,
    install: true,
    install_dir: bindir,
)

# Wayland session desktop file
configure_file(
    input: 'nexaris-wayland.desktop.in',
    output: 'nexaris-wayland.desktop',
    configuration: configuration_data(),
    install: true,
    install_dir: join_paths(datadir, 'wayland-sessions'),
)
