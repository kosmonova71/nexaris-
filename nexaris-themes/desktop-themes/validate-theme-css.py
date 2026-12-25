#!/usr/bin/env python3
"""Parse Nexaris GTK theme CSS with the matching GTK CSS provider and check palettes."""

import argparse
import os
import re
from pathlib import Path

import gi


GTK4_VARS = (
    "theme_base_color",
    "theme_bg_color",
    "theme_selected_bg_color",
    "theme_text_color",
    "theme_fg_color",
    "theme_selected_fg_color",
)

FULL_NATIVE_GTK4_THEMES = {"YaruGreen", "YaruOk"}

GTK2_ONLY_THEMES = {"HighContrastInverse"}

NON_THEME_DIRS = {"gdm", "__pycache__", "nexaris theme"}

COLOR_RE = re.compile(
    r"^(?:"
    r"#[0-9a-fA-F]{3,8}"
    r"|rgba?\(\s*[-+0-9.,eE\s]+\s*\)"
    r"|hsla?\([^)]*\)"
    r"|transparent|currentColor|none"
    r"|[a-zA-Z]+"
    r")$"
)


def strip_comments(text):
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def define_colors(path):
    """Return the @define-color values declared directly in *path*."""
    text = strip_comments(Path(path).read_text(errors="replace"))
    return {
        match.group(1): match.group(2).strip()
        for match in re.finditer(r"@define-color\s+(\w+)\s+([^;]+);", text)
    }


def is_theme_dir(path):
    return (path / "index.theme").is_file() or (path / "index.theme.in").is_file()


def theme_dirs(root):
    return sorted(
        path
        for path in root.iterdir()
        if path.is_dir() and path.name not in NON_THEME_DIRS and is_theme_dir(path)
    )


def gtk4_themes(root):
    return [
        path
        for path in theme_dirs(root)
        if (path / "gtk-4.0").is_dir() and path.name not in GTK2_ONLY_THEMES
    ]


def check_palette(path, errors):
    colors = define_colors(path)
    missing = [name for name in GTK4_VARS if name not in colors]
    if missing:
        add_error(errors, path, 0, f"missing palette colors: {', '.join(missing)}")
        return
    for name in GTK4_VARS:
        value = colors[name]
        if value.startswith("@"):
            add_error(
                errors, path, 0, f"{name} uses unresolved Sass variable {value}"
            )
        elif not COLOR_RE.match(value):
            add_error(errors, path, 0, f"{name} is not a concrete color: {value}")


def add_error(errors, source, line, message):
    errors.append((source, line, message))


def load_css(path, errors, checked):
    provider = Gtk.CssProvider()
    provider.connect(
        "parsing-error",
        lambda _provider, section, error, source=path: add_error(
            errors, source, section.get_start_location().lines + 1, str(error)
        ),
    )
    provider.load_from_path(str(path))
    checked.append(path)


def main():
    os.environ.pop("GTK_THEME", None)

    parser = argparse.ArgumentParser()
    parser.add_argument("--gtk-version", choices=("3", "4"), required=True)
    args = parser.parse_args()

    global Gtk
    gi.require_version("Gtk", f"{args.gtk_version}.0")
    from gi.repository import Gtk

    root = Path(__file__).resolve().parent
    errors = []
    checked = []

    if args.gtk_version == "4":
        themes = gtk4_themes(root)
        expected_libadapta = {path.name for path in themes}
        actual_libadapta = {
            path.parent.parent.name
            for path in root.glob("*/gtk-4.0/libadapta-1.5")
            if path.parent.parent.name in expected_libadapta
        }
        if actual_libadapta != expected_libadapta:
            missing = sorted(expected_libadapta - actual_libadapta)
            extra = sorted(actual_libadapta - expected_libadapta)
            add_error(
                errors,
                root,
                0,
                "LibAdapta theme inventory mismatch; "
                f"missing={missing}, extra={extra}",
            )

        expected_native = expected_libadapta
        actual_native = {
            path.parent.parent.name
            for path in root.glob("*/gtk-4.0/gtk.css")
            if path.parent.parent.name in expected_libadapta
        }
        if actual_native != expected_native:
            missing = sorted(expected_native - actual_native)
            extra = sorted(actual_native - expected_native)
            add_error(
                errors,
                root,
                0,
                "native GTK4 theme inventory mismatch; "
                f"missing={missing}, extra={extra}",
            )

        for theme in themes:
            css_dir = theme / "gtk-4.0"
            for name in ("general.css", "other.css", "border.css"):
                path = css_dir / "libadapta-1.5" / name
                if not path.is_file():
                    add_error(errors, path, 0, f"missing stylesheet: {path}")
                else:
                    load_css(path, errors, checked)

            gtk_css = css_dir / "gtk.css"
            if not gtk_css.is_file():
                add_error(errors, gtk_css, 0, "missing stylesheet")
                continue
            load_css(gtk_css, errors, checked)
            check_palette(gtk_css, errors)

            if theme.name not in FULL_NATIVE_GTK4_THEMES:
                imports = gtk_css.read_text(errors="replace")
                for name in ("general.css", "other.css", "border.css"):
                    if f'libadapta-1.5/{name}' not in imports:
                        add_error(
                            errors,
                            gtk_css,
                            0,
                            f"does not import libadapta-1.5/{name}",
                        )
    else:
        paths = sorted(root.glob("*/gtk-3.0/nexaris-lightdm.css"))
        for entrypoint in root.glob("*/gtk-3.0/gtk.css"):
            import_line = '@import url("nexaris-lightdm.css");'
            if import_line not in entrypoint.read_text():
                add_error(
                    errors, entrypoint, 0, "missing LightDM stylesheet import"
                )
            fragment = entrypoint.with_name("nexaris-lightdm.css")
            if not fragment.is_file():
                add_error(errors, entrypoint, 0, "missing LightDM stylesheet")
        for path in paths:
            palette = b"""\
@define-color theme_bg_color #eeeeee;
@define-color theme_fg_color #222222;
@define-color theme_base_color #ffffff;
@define-color theme_text_color #111111;
@define-color theme_selected_bg_color #287a38;
@define-color theme_selected_fg_color #ffffff;
"""
            load_css_data(palette + path.read_bytes(), errors, checked, path)

    if not checked:
        add_error(errors, root, 0, "no theme CSS files found")

    for source, line, message in errors:
        print(f"{source}:{line}: {message}")
    if errors:
        print(
            f"FAIL: {len(errors)} GTK{args.gtk_version} CSS problem(s) "
            f"in {len(checked)} file(s)"
        )
        return 1

    print(f"PASS: GTK{args.gtk_version} CSS parsed cleanly ({len(checked)} file(s))")
    return 0


def load_css_data(data, errors, checked, source):
    provider = Gtk.CssProvider()
    provider.connect(
        "parsing-error",
        lambda _provider, section, error, source=source: errors.append(
            (source, section.get_start_location().lines + 1, str(error))
        ),
    )
    provider.load_from_data(data)
    checked.append(source)


if __name__ == "__main__":
    raise SystemExit(main())
