#!/usr/bin/env bash
# Nexaris Desktop Installer (GTK4)
# Builds all GTK4 components in dependency order and installs them to a prefix.
#
# Usage: ./install.sh [options]
#
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

# If invoked through sudo, drop back to the invoking user for the whole
# run. Builds and tests must stay unprivileged: a root-run build leaves
# root-owned artifacts in builddir_installer/ and autotools .libs/ that
# make every later unprivileged build fail (the preflight check below
# reports this, but cannot fix it). Install steps still escalate
# individually via run_root. Genuine root invocations (no SUDO_USER)
# are left alone.
if [[ "$(id -u)" -eq 0 && -n "${SUDO_USER:-}" && "${SUDO_USER}" != "root" ]]; then
    exec sudo -u "$SUDO_USER" "$SCRIPT_DIR/install.sh" "$@"
fi

PREFIX="/usr"
BUILD_TYPE="debugoptimized"
JOBS="$(nproc)"
DRY_RUN=false
NO_TESTS=false
NO_INSTALL=false
NO_DEPS=false
KEEP_GOING=false
SKIP_UNAVAILABLE=false
RESTART_GDM=false
LIST_ONLY=false
WITH_DOCUMENTATION=false
WIPE=false
RECONFIGURE=false
NO_SUDO_KEEPALIVE=false
ONLY_PROJECTS=()

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

fail() {
    printf 'ERROR: %s\n' "$*" >&2
    exit 1
}

log() {
    printf '%s\n' "$*"
}

run() {
    if [[ "$DRY_RUN" == true ]]; then
        printf '  %q' "$@"
        printf '\n'
    else
        "$@"
    fi
}

# Run a command that writes outside the build tree (install steps, dnf,
# cache refresh) with sudo when not root. Builds and tests always run
# unprivileged so builddir_installer/ and .libs/ stay owned by the invoking
# user; a whole-script sudo re-exec poisons them root-owned and every later
# unprivileged build fails with PermissionError.
run_root() {
    if [[ "$(id -u)" -eq 0 ]] || [[ -w "$(dirname -- "$PREFIX")" ]]; then
        run "$@"
    else
        run sudo "$@"
    fi
}

usage() {
    cat <<'EOF'
Usage: ./install.sh [options]

Builds and installs all GTK4 Nexaris components in dependency order.

Options:
  --prefix PATH           Installation prefix (default: /usr)
  --buildtype TYPE        Meson buildtype (default: debugoptimized)
  --with-documentation    Enable gtk-doc
  --no-tests              Skip test suites
  --no-install            Build and test only, do not install
  --no-deps               Skip dnf dependency installation
  --restart-gdm           Restart GDM after system install (PREFIX=/usr, root only)
  --keep-going            Continue building after a project failure
  --skip-unavailable      Skip projects whose source/build system is missing
  --jobs N                Parallel build jobs
  --list                  List projects in dependency order and exit
  --wipe                  Force a clean meson reconfigure (wipe build dir)
  --reconfigure           Force meson setup --reconfigure without wiping
                         (overrides --wipe)
  --no-sudo-keepalive     Disable the background sudo timestamp keepalive
  --only NAME...       Build only the named project(s) (repeatable or
                         space-separated). Dependencies must already be
                         built/installed for the selected prefix; they are
                         not rebuilt automatically.
  --dry-run               Print commands without executing
  -h, --help              Show this help
EOF
}

# ---------------------------------------------------------------------------
# Argument parsing
# ---------------------------------------------------------------------------

while (($#)); do
    case "$1" in
        --prefix)
            (($# >= 2)) || fail "--prefix requires a path"
            PREFIX="$2"
            shift 2
            ;;
        --prefix=*)
            PREFIX="${1#*=}"
            shift
            ;;
        --buildtype)
            (($# >= 2)) || fail "--buildtype requires a value"
            BUILD_TYPE="$2"
            shift 2
            ;;
        --buildtype=*)
            BUILD_TYPE="${1#*=}"
            shift
            ;;
        --with-documentation)
            WITH_DOCUMENTATION=true
            shift
            ;;
        --no-tests)
            NO_TESTS=true
            shift
            ;;
        --no-install)
            NO_INSTALL=true
            shift
            ;;
        --no-deps)
            NO_DEPS=true
            shift
            ;;
        --restart-gdm)
            RESTART_GDM=true
            shift
            ;;
        --keep-going)
            KEEP_GOING=true
            shift
            ;;
        --skip-unavailable)
            SKIP_UNAVAILABLE=true
            shift
            ;;
        --jobs)
            (($# >= 2)) || fail "--jobs requires a number"
            JOBS="$2"
            shift 2
            ;;
        --jobs=*)
            JOBS="${1#*=}"
            shift
            ;;
        --list)
            LIST_ONLY=true
            shift
            ;;
        --wipe|--force-reconfigure)
            WIPE=true
            shift
            ;;
        --reconfigure)
            RECONFIGURE=true
            shift
            ;;
        --no-sudo-keepalive)
            NO_SUDO_KEEPALIVE=true
            shift
            ;;
        --only)
            (($# >= 2)) || fail "--only requires a project name"
            shift
            [[ "$1" == --* ]] && fail "--only requires a project name"
            while (($# >= 1)) && [[ "$1" != --* ]]; do
                ONLY_PROJECTS+=("$1")
                shift
            done
            ;;
        --only=*)
            [[ -n "${1#*=}" ]] || fail "--only requires a project name"
            ONLY_PROJECTS+=("${1#*=}")
            shift
            ;;
        --dry-run)
            DRY_RUN=true
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            fail "Unknown option: $1"
            ;;
    esac
done

case "$BUILD_TYPE" in
    debug|debugoptimized|release|plain|minsize) ;;
    *) fail "Invalid build type: $BUILD_TYPE" ;;
esac

[[ "$JOBS" =~ ^[0-9]+$ ]] && ((JOBS >= 1)) || fail "Invalid jobs value: $JOBS (positive integer expected)"
[[ -n "$PREFIX" ]] || fail "--prefix requires a path"
[[ "$PREFIX" == /* ]] || fail "Installation prefix must be an absolute path"

# ---------------------------------------------------------------------------
# Project list (dependency order) and aliases
# ---------------------------------------------------------------------------

projects=(
    "nexaris-common"
    "nexaris-themes"
    "nexaris-backgrounds"
    "nexaris-icon-theme"
    "nexaris-user-guide"
    "nexaris-display-settings"
    "nexaris-weather-gtk4"
    "nexaris-desktop"
    "nexaris-menus"
    "nexaris-panel"
    "nexaris-applets"
    "nexaris-compositor"
    "nexaris-session-manager"
    "nexaris-libmixer"
    "nexaris-settings-daemon"
    "nexaris-accessibility"
    "nexaris-keyring"
    "nexaris"
    "nexaris-extensions"
    "caja-dropbox"
    "caja-actions"
    "nexaris-user-share"
    "nexaris-terminal"
    "nexaris-control-center"
    "nexaris-osk"
    "nexaris-polkit"
    "nexaris-notification-daemon"
    "mozo"
    "python-caja"
)

declare -A project_aliases=(
    [libnexarisweather-gtk4]="nexaris-weather-gtk4"
    [caja]="nexaris"
    [libnexarismixer]="nexaris-libmixer"
    # Historical '-master' suffixed names kept as aliases so '--only
    # nexaris-desktop-master' (and friends from commands.txt) still work.
    [nexaris-common-master]="nexaris-common"
    [nexaris-themes-master]="nexaris-themes"
    [nexaris-display-settings-master]="nexaris-display-settings"
    [nexaris-desktop-master]="nexaris-desktop"
    [nexaris-menus-master]="nexaris-menus"
    [nexaris-panel-master]="nexaris-panel"
    [nexaris-applets-master]="nexaris-applets"
    [nexaris-session-manager-master]="nexaris-session-manager"
    [nexaris-compositor-master]="nexaris-compositor"
    [nexaris-settings-daemon-master]="nexaris-settings-daemon"
    [nexaris-accessibility-master]="nexaris-accessibility"
    [nexaris-keyring-master]="nexaris-keyring"
    [nexaris-terminal-master]="nexaris-terminal"
    [nexaris-control-center-master]="nexaris-control-center"
    [nexaris-osk-master]="nexaris-osk"
    [nexaris-polkit-master]="nexaris-polkit"
    [nexaris-notification-daemon-master]="nexaris-notification-daemon"
    [python-caja-master]="python-caja"
    [caja-dropbox-master]="caja-dropbox"
    [caja-actions-master]="caja-actions"
)

# Some component directories kept their historical name after the rename.
# Map the canonical project name to the source directory so install.sh and
# the build dirs stay consistent.
declare -A project_dirs=(
    [nexaris]="nexaris-master"
    [mozo]="mozo"
    [python-caja]="python-caja"
    [caja-dropbox]="caja-dropbox"
)

project_dir() {
    printf '%s\n' "${project_dirs[$1]:-$1}"
}

all_projects=("${projects[@]}")

if ((${#ONLY_PROJECTS[@]})); then
    declare -A wanted=()
    for name in "${ONLY_PROJECTS[@]}"; do
        if [[ -v project_aliases["$name"] ]]; then
            name="${project_aliases["$name"]}"
        fi
        wanted["$name"]=1
    done
    filtered_projects=()
    for project in "${projects[@]}"; do
        if [[ -v wanted["$project"] ]]; then
            filtered_projects+=("$project")
        fi
    done
    for name in "${ONLY_PROJECTS[@]}"; do
        if [[ -v project_aliases["$name"] ]]; then
            name="${project_aliases["$name"]}"
        fi
        found=false
        for project in "${projects[@]}"; do
            [[ "$project" == "$name" ]] && found=true && break
        done
        [[ "$found" == true ]] || fail "Unknown project: $name (valid: ${all_projects[*]})"
    done
    projects=("${filtered_projects[@]}")
fi

if [[ "$LIST_ONLY" == true ]]; then
    printf 'Projects in dependency order (%d):\n' "${#projects[@]}"
    for i in "${!projects[@]}"; do
        printf '%3d. %s  (dir: %s)\n' "$((i + 1))" "${projects[$i]}" "$(project_dir "${projects[$i]}")"
    done
    exit 0
fi

# Report the --wipe/--reconfigure precedence here (after the --list early
# exit) so the note only shows when a build will actually run.
if [[ "$WIPE" == true && "$RECONFIGURE" == true ]]; then
    printf 'NOTE: --reconfigure takes precedence over --wipe\n' >&2
fi

# The project list is in build order, but not every earlier project is a
# dependency of a later one, so avoid guessing which skipped projects are
# required. Warn only that the rest are skipped.
if [[ "${#projects[@]}" -lt "${#all_projects[@]}" ]]; then
    printf 'NOTE: --only builds %d of %d projects; everything else is skipped.\n' \
        "${#projects[@]}" "${#all_projects[@]}" >&2
    printf '      Build the rest first (or add them to --only) if this build needs them.\n' >&2
fi

# ---------------------------------------------------------------------------
# Environment / build prerequisites
# ---------------------------------------------------------------------------

if [[ "$DRY_RUN" != true ]] && [[ "$LIST_ONLY" != true ]] && [[ "$NO_INSTALL" != true ]] && [[ "$(id -u)" -ne 0 ]]; then
    if [[ ! -w "$(dirname -- "$PREFIX")" ]] && ! command -v sudo >/dev/null 2>&1; then
        fail "Installing outside a user prefix requires root; install sudo or use sudo directly"
    fi
fi

require_command() {
    command -v "$1" >/dev/null 2>&1 || fail "Required command not found: $1"
}

check_meson_project() {
    [[ -f "$1/meson.build" ]]
}

project_available() {
    local directory="$1"
    [[ -d "$directory" ]] || return 1
    check_meson_project "$directory" && return 0
    [[ -x "$directory/autogen.sh" ]]
}

# Keep shared-library lookups usable by Python-based install scripts.
export LD_LIBRARY_PATH="$PREFIX/lib64:$PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# Stage prefix must be visible to pkg-config during builds so that
# already-built dependencies can be found.
export PKG_CONFIG_PATH="$SCRIPT_DIR/stage/usr/lib64/pkgconfig:$SCRIPT_DIR/stage/usr/lib/pkgconfig:$SCRIPT_DIR/stage/usr/share/pkgconfig:$PREFIX/lib/pkgconfig:$PREFIX/lib64/pkgconfig:$PREFIX/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
# Vendored dependency packages unpacked under local-rpms/ must be visible.
if [[ -d "$SCRIPT_DIR/local-rpms/usr/lib64/pkgconfig" ]]; then
    export PKG_CONFIG_PATH="$SCRIPT_DIR/local-rpms/usr/lib64/pkgconfig:$SCRIPT_DIR/local-rpms/usr/lib/pkgconfig:$SCRIPT_DIR/local-rpms/usr/share/pkgconfig:$PKG_CONFIG_PATH"
fi
if [[ -d "$SCRIPT_DIR/local-tools/lib64/pkgconfig" ]]; then
    export PKG_CONFIG_PATH="$SCRIPT_DIR/local-tools/lib64/pkgconfig:$SCRIPT_DIR/local-tools/share/pkgconfig:$PKG_CONFIG_PATH"
fi
# Autotools components source nexaris-autogen and need the nexaris-*.m4 macros.
export PATH="$PREFIX/bin:$SCRIPT_DIR/stage/usr/bin:$SCRIPT_DIR/nexaris-common/macros:$PATH"
export ACLOCAL_PATH="$SCRIPT_DIR/nexaris-common/macros:$PREFIX/share/aclocal:$SCRIPT_DIR/stage/usr/share/aclocal${ACLOCAL_PATH:+:$ACLOCAL_PATH}"

# ---------------------------------------------------------------------------
# Sudo credential priming
# ---------------------------------------------------------------------------
# Install steps escalate per-command via run_root.  Prime the sudo timestamp
# once here and keep it alive for the whole run: builds routinely exceed the
# default ~5 minute timestamp timeout, which is what caused a second password
# prompt in the middle of installs.  With the keepalive every sudo call hits
# a fresh timestamp, so the user is asked at most once.
sudo_keepalive_pid=""
if [[ "$NO_SUDO_KEEPALIVE" != true && "$DRY_RUN" != true && "$NO_INSTALL" != true && "$(id -u)" -ne 0 ]] &&
   [[ ! -w "$(dirname -- "$PREFIX")" ]] && command -v sudo >/dev/null 2>&1; then
    if sudo -v; then
        # 'sudo -n' only succeeds when timestamps are recorded; if the admin
        # disabled them (timeout 0) the keepalive would just add prompts.
        if sudo -n true 2>/dev/null; then
            ( while sleep 240; do sudo -v 2>/dev/null || break; done ) &
            sudo_keepalive_pid=$!
        fi
    fi
fi
if [[ -n "$sudo_keepalive_pid" ]]; then
    trap 'kill "$sudo_keepalive_pid" 2>/dev/null || true' EXIT
fi

# ---------------------------------------------------------------------------
# Dependency installation
# ---------------------------------------------------------------------------

log "Installing build tools and Nexaris dependencies with dnf"
# shellcheck disable=SC2206
packages=(
    autoconf-archive
    automake
    cairo-gobject-devel
    dconf-devel
    dbus-glib-devel
    desktop-file-utils
    expat-devel
    gcc
    gcc-c++
    git
    gobject-introspection-devel
    grim
    gtk4-layer-shell-devel
    gtk4-devel
    iso-codes-devel
    itstool
    json-glib-devel
    libSM-devel
    libcanberra-devel
    libexif-devel
    libgtop2-devel
    libnotify-devel
    libsecret-devel
    libselinux-devel
    libxkbcommon-devel
    libsoup3-devel
    startup-notification-devel
    libudisks2-devel
    libX11-devel
    libXdamage-devel
    libXext-devel
    libXinerama-devel
    libXrandr-devel
    libXtst-devel
    make
    meson
    ninja-build
    pkgconf-pkg-config
    openssl-devel
    pam-devel
    polkit-devel
    pulseaudio-libs-devel
    python3
    python3-docutils
    python3-gobject-devel
    redhat-rpm-config
    slurp
    swappy
    vte291-gtk4-devel
    wayland-devel
    wayland-protocols-devel
    wl-clipboard
    xorg-x11-proto-devel
    yelp-tools
    icon-naming-utils
)

if [[ "$NO_DEPS" == true ]]; then
    log "Skipping dnf dependency install (--no-deps)"
elif [[ "$(id -u)" -eq 0 ]]; then
    run dnf install -y "${packages[@]}"
elif [[ "$NO_INSTALL" != true && "$PREFIX" == "/usr" ]] && command -v sudo >/dev/null 2>&1; then
    run_root dnf install -y "${packages[@]}"
else
    log "Skipping dnf dependency install (not root); using existing system packages"
fi

if [[ "$DRY_RUN" != true ]]; then
    require_command meson
    require_command ninja
    require_command make
    require_command pkg-config
fi

# ---------------------------------------------------------------------------
# Per-project meson options
# ---------------------------------------------------------------------------

meson_options() {
    local project="$1"
    local gtk_doc_opt=disabled
    if [[ "$WITH_DOCUMENTATION" == true ]]; then
        gtk_doc_opt=enabled
    fi
    local -a options=(
        --prefix="$PREFIX"
        --buildtype="$BUILD_TYPE"
    )

    case "$project" in
        nexaris-weather-gtk4)
            ;;
        nexaris-desktop)
            options+=(
                -Dgtk-doc="$WITH_DOCUMENTATION"
                -Dintrospection=false
                -Denable-deprecation-flags=true
                -Dstartup-notification=enabled
                -Dsystemd=enabled
            )
            ;;
        nexaris-menus)
            options+=(
                -Dintrospection=true
                -Dvapi=false
                -Dcollection=false
                -Dtests=true
            )
            ;;
        nexaris-panel)
            options+=(
                -Dgtk-doc="$gtk_doc_opt"
                -Dhelp=disabled
                -Dintrospection=disabled
                -Denable-deprecation-flags=true
                -Dcompile-warnings=yes
                -Denable-debug=disabled
                -Denable-x11=disabled
                -Denable-wayland=auto
                -Denable-eds=disabled
                -Din-process-applets=all
            )
            ;;
        nexaris-compositor)
            options+=(
                -Duse_system_wlroots=enabled
                # Always build the in-tree wf-config subproject so the
                # matching libwf-config is installed into the same prefix.
                # The auto mode can pick up a staged/system wf-config .pc at
                # build time while the binary later resolves a different
                # libwf-config.so.1 at runtime (ABI mismatch -> segfault).
                -Duse_system_wfconfig=disabled
            )
            ;;
        nexaris-session-manager)
            options+=(
                -Denable-deprecation-flags=true
                -Dstartup-notification=enabled
                -Dsystemd=enabled
                -Ddefault-compositor=nexaris-compositor
            )
            ;;
        nexaris-terminal)
            options+=(
                -Dskey=false
                -Dsm=true
            )
            ;;
        nexaris-control-center)
            # Matches the verified builddir_gtk4 configuration: the
            # wayland option gates nexaris-wayland-protocols (not installed),
            # accountsservice is an optional extra.
            options+=(
                -Daccountsservice=disabled
                -Dwayland=disabled
            )
            if [[ "$PREFIX" != "/usr" ]]; then
                options+=(--sysconfdir=etc)
            fi
            ;;
        nexaris-applets)
            # GTK4 port; deps come from the staged tree plus system
            # libgtop/upower/json-glib/soup development packages.
            ;;
        *)
            # Projects without special option requirements get only the
            # standard prefix/buildtype options.
            ;;
    esac

    printf '%s\n' "${options[@]}"
}

# ---------------------------------------------------------------------------
# Build functions
# ---------------------------------------------------------------------------

configure_meson_project() {
    local project="$1"
    local directory="$2"
    local build_dir="$3"
    shift 3
    local -a options=()
    while IFS= read -r option; do
        options+=("$option")
    done < <(meson_options "$project")
    local -a extra=("$@")

    if [[ -d "$build_dir" ]] && { [[ -f "$build_dir/meson-info/intro.json" ]] || [[ -f "$build_dir/meson-info/meson-info.json" ]]; }; then
        # Build dir already configured: reconfigure in place to pick up
        # option/source changes while preserving incremental build state.
        # Only wipe when explicitly requested (first run never wipes since
        # there is nothing to wipe). --reconfigure overrides --wipe.
        if [[ "$WIPE" == true && "$RECONFIGURE" != true ]]; then
            run meson setup --wipe "$build_dir" "$directory" "${options[@]}" "${extra[@]}"
        else
            run meson setup --reconfigure "$build_dir" "$directory" "${options[@]}" "${extra[@]}"
        fi
    else
        run meson setup "$build_dir" "$directory" "${options[@]}" "${extra[@]}"
    fi
}

build_meson_project() {
    local project="$1"
    local directory="$2"
    local build_dir="$3"
    log "Building $(basename "$directory")"
    run meson compile -C "$build_dir" --jobs="$JOBS" || return 1
    if [[ "$NO_TESTS" == false ]]; then
        run meson test -C "$build_dir" --print-errorlogs --num-processes="$JOBS" || return 1
    fi
    if [[ "$NO_INSTALL" == false ]]; then
        run_root meson install -C "$build_dir" || return 1
        # 'meson install' runs as root for system prefixes and leaves
        # root-owned files inside the build dir; hand them back so later
        # unprivileged builds do not fail the preflight ownership check.
        run_root chown -R "$(id -un):$(id -gn)" "$build_dir" || true
    fi
}

build_autotools_project() {
    local directory="$1"
    shift
    log "Building $(basename "$directory")"
    local build_dir="$directory/builddir_installer"
    local stamp="$build_dir/.autotools-config"
    local config="$PREFIX|$*|CC=${CC-}|CXX=${CXX-}|CFLAGS=${CFLAGS-}|CXXFLAGS=${CXXFLAGS-}|LDFLAGS=${LDFLAGS-}"
    (
        cd "$directory" || exit 1
        if [[ ! -x ./autogen.sh ]]; then
            printf 'ERROR: Missing executable autogen.sh in %s\n' "$directory" >&2
            exit 1
        fi
        run ./autogen.sh "--prefix=$PREFIX" "$@" || exit 1
        if [[ "$DRY_RUN" != true ]]; then
            mkdir -p "$build_dir"
        fi
        if [[ -f "$stamp" ]] && [[ "$(cat "$stamp")" == "$config" ]]; then
            # Same prefix and toolchain as the last successful build: the
            # generated build files are current, so keep objects and let
            # make rebuild incrementally instead of wiping everything.
            log "  Incremental build (configuration unchanged)"
            run make -j"$JOBS" || exit 1
        elif [[ -f "$stamp" ]]; then
            # Prefix, flags, or toolchain changed: drop stale objects and
            # libtool .la files so links regenerate against the new values.
            log "  Clean build (configuration changed)"
            run make clean || exit 1
            run make -j"$JOBS" || exit 1
        else
            log "  Clean build (no existing build)"
            run make clean || exit 1
            run make -j"$JOBS" || exit 1
        fi
        if [[ "$NO_TESTS" == false ]]; then
            run make check || exit 1
        fi
        if [[ "$DRY_RUN" != true ]]; then
            printf '%s\n' "$config" > "$stamp"
        fi
        if [[ "$NO_INSTALL" == false ]]; then
            run_root make install || exit 1
            # 'make install' runs as root for system prefixes and leaves
            # root-owned artifacts (.libs/, *.la, ...) in the source tree;
            # hand them back so later unprivileged builds keep working.
            run_root chown -R "$(id -un):$(id -gn)" . || true
        fi
    )
}

build_project() {
    local project="$1"
    local directory="$2"
    shift 2
    local build_dir="$directory/builddir_installer"

    if ! [[ -d "$directory" ]]; then
        printf 'ERROR: Project directory not found: %s\n' "$directory" >&2
        return 1
    fi

    if check_meson_project "$directory"; then
        configure_meson_project "$project" "$directory" "$build_dir" "$@" || return 1
        build_meson_project "$project" "$directory" "$build_dir" || return 1
    elif [[ -x "$directory/autogen.sh" ]]; then
        build_autotools_project "$directory" "$@" || return 1
    else
        printf 'ERROR: Unsupported build system in %s\n' "$directory" >&2
        return 1
    fi
}

# ---------------------------------------------------------------------------
# Preflight
# ---------------------------------------------------------------------------

built_count=0
declare -a skipped_projects=()
declare -a failed_projects=()

# Report every unavailable selected project up front instead of aborting
# mid-build on the first missing one.
unavailable_projects=()
for project in "${projects[@]}"; do
    project_available "$SCRIPT_DIR/$(project_dir "$project")" || unavailable_projects+=("$project")
done
if ((${#unavailable_projects[@]})) && [[ "$SKIP_UNAVAILABLE" != true ]]; then
    fail "Unavailable project(s): ${unavailable_projects[*]} (use --skip-unavailable to continue without them)"
fi

# Preflight: builds run under sudo leave root-owned artifacts behind, after
# which unprivileged rebuilds die with opaque meson/make PermissionErrors.
if [[ "$(id -u)" -ne 0 ]]; then
    unwritable_projects=()
    for project in "${projects[@]}"; do
        directory="$SCRIPT_DIR/$(project_dir "$project")"
        [[ -d "$directory" ]] || continue
        build_dir="$directory/builddir_installer"
        if [[ -d "$build_dir" ]] && [[ -n "$(find "$build_dir" \! -writable -print -quit 2>/dev/null)" ]]; then
            unwritable_projects+=("$directory")
            continue
        fi
        if [[ -n "$(find "$directory" -user root -print -quit 2>/dev/null)" ]]; then
            unwritable_projects+=("$directory")
            continue
        fi
        if ! check_meson_project "$directory"; then
            libs_dir="$(find "$directory" -maxdepth 3 -type d -name .libs \! -writable -print -quit 2>/dev/null)"
            [[ -n "$libs_dir" ]] && unwritable_projects+=("$directory")
        fi
    done
    if ((${#unwritable_projects[@]})); then
        fail "Unwritable or root-owned build artifacts from a previous root/sudo build in: ${unwritable_projects[*]}. Reclaim them with: sudo chown -R \"$(id -un)\" ${unwritable_projects[*]}"
    fi
fi

# ---------------------------------------------------------------------------
# Build loop
# ---------------------------------------------------------------------------

for project in "${projects[@]}"; do
    directory="$SCRIPT_DIR/$(project_dir "$project")"
    if [[ "$SKIP_UNAVAILABLE" == true ]] && ! project_available "$directory"; then
        skipped_projects+=("$project")
        log "SKIPPED: $project (source or build system unavailable)"
        continue
    fi
    log "Preparing $project"
    if [[ "$KEEP_GOING" == true ]]; then
        if build_project "$project" "$directory"; then
            built_count=$((built_count + 1))
        else
            failed_projects+=("$project")
            log "FAILED: $project (continuing)"
        fi
    else
        build_project "$project" "$directory"
        built_count=$((built_count + 1))
    fi
done

# ---------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------

log "Summary: $built_count built, ${#skipped_projects[@]} skipped, ${#failed_projects[@]} failed"
if ((${#skipped_projects[@]})); then
    printf '  skipped: %s\n' "${skipped_projects[*]}"
fi
if ((${#failed_projects[@]})); then
    printf 'ERROR: %d project(s) failed: %s\n' "${#failed_projects[@]}" "${failed_projects[*]}" >&2
    exit 1
fi

if [[ "$NO_INSTALL" == true ]]; then
    log "Build and test complete (--no-install: nothing installed)"
    exit 0
fi

# ---------------------------------------------------------------------------
# Post-install housekeeping
# ---------------------------------------------------------------------------

log "Refreshing desktop database and icon cache"
if command -v update-desktop-database >/dev/null 2>&1 &&
   [[ -d "$PREFIX/share/applications" ]]; then
    run_root update-desktop-database "$PREFIX/share/applications"
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1 &&
   [[ -d "$PREFIX/share/icons/hicolor" ]]; then
    run_root gtk-update-icon-cache -f -t "$PREFIX/share/icons/hicolor"
fi

# Ensure the Wayland session launcher and desktop file are on the install
# prefix so the display manager can list the Nexaris session.
if [[ -x "$PREFIX/bin/startnexariswayland" ]]; then
    :
elif [[ -x "$SCRIPT_DIR/nexaris-session-manager/builddir_installer/wayfire/startnexariswayland" ]]; then
    run_root install -m 0755 "$SCRIPT_DIR/nexaris-session-manager/builddir_installer/wayfire/startnexariswayland" "$PREFIX/bin/startnexariswayland"
fi

# Bare-metal helper: install the minimal Wayfire debug launcher and config so
# a session can be started without a display manager on bare hardware.
if [[ -f "$SCRIPT_DIR/debug-session/start-nexaris-debug.sh" ]]; then
    run_root install -d "$PREFIX/share/nexaris-session-manager"
    run_root install -m 0755 "$SCRIPT_DIR/debug-session/start-nexaris-debug.sh" "$PREFIX/share/nexaris-session-manager/start-nexaris-debug.sh"
    run_root install -m 0644 "$SCRIPT_DIR/debug-session/wayfire-debug.ini" "$PREFIX/share/nexaris-session-manager/wayfire-debug.ini"
    if [[ -f "$SCRIPT_DIR/debug-session/nexaris-debug.desktop" ]]; then
        run_root install -d "$PREFIX/share/applications"
        run_root install -m 0644 "$SCRIPT_DIR/debug-session/nexaris-debug.desktop" "$PREFIX/share/applications/nexaris-debug.desktop"
    fi
fi

# When installing to the system prefix as root with --restart-gdm, restart
# GDM so the greeter rescans the wayland-sessions directory.
if [[ "$RESTART_GDM" == true ]] && [[ "$(id -u)" -eq 0 ]] && [[ "$PREFIX" == /usr ]] && command -v systemctl >/dev/null 2>&1; then
    if systemctl is-active --quiet gdm 2>/dev/null; then
        log "Restarting GDM to refresh the session list"
        run systemctl restart gdm
    fi
elif [[ "$(id -u)" -eq 0 ]] && [[ "$PREFIX" == /usr ]] && command -v systemctl >/dev/null 2>&1 && systemctl is-active --quiet gdm 2>/dev/null; then
    log "Note: GDM is running; pass --restart-gdm to refresh the session list (ends the current session)"
fi

log "Installation complete"
cat <<EOF
Nexaris components were installed under $PREFIX.
To use the locally built session, select the Nexaris session at the display
manager or start it with your preferred session launcher.
EOF
