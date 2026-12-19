# Optional GDM greeter styling

The GDM greeter is GNOME Shell, not a GTK application. The installed
`nexaris-gdm-theme@nexaris` extension therefore styles GNOME Shell controls
separately from GTK3 LightDM and GTK4/libAdapta theme CSS.

The extension is installed but is not enabled automatically. To opt in on a
system using GDM, merge its UUID into the existing `enabled-extensions` list
in `/etc/dconf/db/gdm.d/90-nexaris-greeter` (preserve any other enabled
extensions):

```ini
[org/gnome/shell]
enabled-extensions=['nexaris-gdm-theme@nexaris']
```

Then run `sudo dconf update` and restart GDM from a TTY. To disable the
styling, remove the extension UUID from that setting, run `sudo dconf update`,
and restart GDM. Do not edit the compiled GNOME Shell theme resource. The
extension has not been runtime-tested under the active GDM greeter.
