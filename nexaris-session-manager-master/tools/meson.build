# GL test dependencies (autotools GL_TEST: xcomposite gl glib-2.0 epoxy)
# The nexaris-session-check-accelerated helpers are X11/GLX-only; they are
# not built on Wayland-only (no libX11) configurations.
gl_test_deps = []
if have_x11
    gl_test_deps = [glib_dep, x11_dep]
    if epoxy_dep.found()
        gl_test_deps += epoxy_dep
    endif
    if gl_dep.found()
        gl_test_deps += gl_dep
    endif
    if xcomposite_dep.found()
        gl_test_deps += xcomposite_dep
    endif
endif

nexaris_session_save = executable(
    'nexaris-session-save',
    'nexaris-session-save.c',
    dependencies: nexaris_session_deps + [libgsmutil_dep],
    c_args: '-DLOCALE_DIR="' + join_paths(datadir, 'locale') + '"',
    install: true,
    install_dir: bindir,
)

nexaris_session_inhibit = executable(
    'nexaris-session-inhibit',
    'nexaris-session-inhibit.c',
    dependencies: nexaris_session_deps,
    c_args: '-DLOCALE_DIR="' + join_paths(datadir, 'locale') + '"',
    install: true,
    install_dir: bindir,
)

if have_x11
    nexaris_session_check_accelerated = executable(
        'nexaris-session-check-accelerated',
        [
            'nexaris-session-check-accelerated-common.h',
            'nexaris-session-check-accelerated.c',
        ],
        dependencies: [gtk_dep] + gl_test_deps + gio_dep + [libgsmutil_dep],
        c_args: [
            '-DLIBEXECDIR="' + libexecdir + '"',
            '-DLOCALE_DIR="' + join_paths(datadir, 'locale') + '"',
        ],
        install: true,
        install_dir: libexecdir,
    )

    nexaris_session_check_accelerated_gl_helper = executable(
        'nexaris-session-check-accelerated-gl-helper',
        [
            'nexaris-session-check-accelerated-common.h',
            'nexaris-session-check-accelerated-gl-helper.c',
        ],
        dependencies: gl_test_deps,
        c_args: '-DPKGDATADIR="' + pkgdatadir + '"',
        install: true,
        install_dir: libexecdir,
    )
endif

if have_x11 and build_glesv2
    nexaris_session_check_accelerated_gles_helper = executable(
        'nexaris-session-check-accelerated-gles-helper',
        [
            'nexaris-session-check-accelerated-common.h',
            'nexaris-session-check-accelerated-gles-helper.c',
        ],
        dependencies: [gtk_dep, glesv2_dep, egl_dep, x11_dep] + glib_dep,
        c_args: '-DPKGDATADIR="' + pkgdatadir + '"',
        install: true,
        install_dir: libexecdir,
    )
endif
