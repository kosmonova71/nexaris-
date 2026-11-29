# GL test dependencies (autotools GL_TEST: xcomposite gl glib-2.0 epoxy)
# The mate-session-check-accelerated helpers are X11/GLX-only; they are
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

mate_session_save = executable(
    'mate-session-save',
    'mate-session-save.c',
    dependencies: mate_session_deps + [libgsmutil_dep],
    c_args: '-DLOCALE_DIR="' + join_paths(datadir, 'locale') + '"',
    install: true,
    install_dir: bindir,
)

mate_session_inhibit = executable(
    'mate-session-inhibit',
    'mate-session-inhibit.c',
    dependencies: mate_session_deps,
    c_args: '-DLOCALE_DIR="' + join_paths(datadir, 'locale') + '"',
    install: true,
    install_dir: bindir,
)

if have_x11
    mate_session_check_accelerated = executable(
        'mate-session-check-accelerated',
        [
            'mate-session-check-accelerated-common.h',
            'mate-session-check-accelerated.c',
        ],
        dependencies: [gtk_dep] + gl_test_deps + gio_dep + [libgsmutil_dep],
        c_args: [
            '-DLIBEXECDIR="' + libexecdir + '"',
            '-DLOCALE_DIR="' + join_paths(datadir, 'locale') + '"',
        ],
        install: true,
        install_dir: libexecdir,
    )

    mate_session_check_accelerated_gl_helper = executable(
        'mate-session-check-accelerated-gl-helper',
        [
            'mate-session-check-accelerated-common.h',
            'mate-session-check-accelerated-gl-helper.c',
        ],
        dependencies: gl_test_deps,
        c_args: '-DPKGDATADIR="' + pkgdatadir + '"',
        install: true,
        install_dir: libexecdir,
    )
endif

if have_x11 and build_glesv2
    mate_session_check_accelerated_gles_helper = executable(
        'mate-session-check-accelerated-gles-helper',
        [
            'mate-session-check-accelerated-common.h',
            'mate-session-check-accelerated-gles-helper.c',
        ],
        dependencies: [gtk_dep, glesv2_dep, egl_dep, x11_dep] + glib_dep,
        c_args: '-DPKGDATADIR="' + pkgdatadir + '"',
        install: true,
        install_dir: libexecdir,
    )
endif
