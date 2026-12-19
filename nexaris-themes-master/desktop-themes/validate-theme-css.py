#!/usr/bin/env python3
"""Parse Nexaris GTK theme CSS with the matching GTK CSS provider."""

import argparse
from pathlib import Path

import gi


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--gtk-version", choices=("3", "4"), required=True)
    args = parser.parse_args()

    gi.require_version("Gtk", f"{args.gtk_version}.0")
    from gi.repository import Gtk

    root = Path(__file__).resolve().parent
    errors = []
    checked = 0

    if args.gtk_version == "4":
        themes = {path.name for path in root.iterdir() if path.is_dir() and path.name != "gdm"}
        expected_libadapta = themes - {"BlueMenta-dark", "HighContrastInverse"}
        actual_libadapta = {
            path.parent.parent.name
            for path in root.glob("*/gtk-4.0/libadapta-1.5")
        }
        expected_native = {"YaruGreen", "YaruOk"}
        actual_native = {
            path.parent.parent.name for path in root.glob("*/gtk-4.0/gtk.css")
        }
        if actual_libadapta != expected_libadapta:
            missing = sorted(expected_libadapta - actual_libadapta)
            extra = sorted(actual_libadapta - expected_libadapta)
            parser.error(f"LibAdapta theme inventory mismatch; missing={missing}, extra={extra}")
        if actual_native != expected_native:
            parser.error(
                f"native GTK4 theme inventory mismatch; expected={sorted(expected_native)}, "
                f"actual={sorted(actual_native)}"
            )

        paths = []
        for theme in sorted(expected_libadapta):
            css_dir = root / theme / "gtk-4.0/libadapta-1.5"
            for name in ("general.css", "other.css", "border.css"):
                path = css_dir / name
                if not path.is_file():
                    parser.error(f"missing stylesheet: {path}")
                paths.append(path)
        paths += sorted(root.glob("*/gtk-4.0/gtk.css"))
        for path in paths:
            provider = Gtk.CssProvider()
            provider.connect(
                "parsing-error",
                lambda _provider, section, error, source=path: errors.append(
                    (source, section.get_start_location().lines + 1, str(error))
                ),
            )
            provider.load_from_path(str(path))
            checked += 1
    else:
        palette = b"""\
@define-color theme_bg_color #eeeeee;
@define-color theme_fg_color #222222;
@define-color theme_base_color #ffffff;
@define-color theme_text_color #111111;
@define-color theme_selected_bg_color #287a38;
@define-color theme_selected_fg_color #ffffff;
"""
        paths = sorted(root.glob("*/gtk-3.0/nexaris-lightdm.css"))
        for entrypoint in root.glob("*/gtk-3.0/gtk.css"):
            import_line = '@import url("nexaris-lightdm.css");'
            if import_line not in entrypoint.read_text():
                parser.error(f"missing LightDM stylesheet import: {entrypoint}")
            fragment = entrypoint.with_name("nexaris-lightdm.css")
            if not fragment.is_file():
                parser.error(f"missing LightDM stylesheet: {fragment}")
        for path in paths:
            provider = Gtk.CssProvider()
            provider.connect(
                "parsing-error",
                lambda _provider, section, error, source=path: errors.append(
                    (source, section.get_start_location().lines + 1, str(error))
                ),
            )
            provider.load_from_data(palette + path.read_bytes())
            checked += 1

    if not checked:
        parser.error("no theme CSS files found")

    for path, line, error in errors:
        print(f"{path}:{line}: {error}")
    if errors:
        print(f"FAIL: {len(errors)} GTK{args.gtk_version} CSS parsing error(s) in {checked} file(s)")
        return 1

    print(f"PASS: GTK{args.gtk_version} CSS parsed cleanly ({checked} file(s))")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
