dnl Process this file with autoconf to produce a configure script.
AC_PREREQ(2.59)

AC_INIT([nexaris-icon-theme], [1.28.0], [https://nexaris-desktop.org])
AC_CONFIG_SRCDIR([index.theme.in.in])
AM_EXTRA_RECURSIVE_TARGETS([clean-png-icons build-png-icons])

AM_INIT_AUTOMAKE([1.9 tar-ustar dist-xz no-dist-gzip foreign check-news])
AC_CONFIG_MACRO_DIR([m4])

PKG_PROG_PKG_CONFIG([0.19])

AM_GNU_GETTEXT_VERSION([0.19.8])
AM_GNU_GETTEXT_REQUIRE_VERSION([0.19.8])
AM_GNU_GETTEXT([external])

GETTEXT_PACKAGE="${PACKAGE}"
AC_SUBST(GETTEXT_PACKAGE)
localedir='$(datadir)/locale'
AC_SUBST(localedir)

# Workaround to make aclocal get the right flags
AC_SUBST(ACLOCAL_AMFLAGS, "-I m4 \${ACLOCAL_FLAGS}")

# Define the toplevel path here
AC_SUBST(themedir, "\${datadir}/icons/nexaris")

# Input and Output dirs for the rendering
AC_SUBST(SVGSRCDIR, "src")
AC_SUBST(SVGOUTDIR, "nexaris")

# Icon sizes we want to install
AC_SUBST([render_sizes], ["8x8 16x16 22x22 24x24 32x32 48x48 256x256"])

# Allow icon mapping to be disabled
AC_ARG_ENABLE([icon-mapping],
    AS_HELP_STRING([--enable-icon-mapping],
                   [Enable compatibility symlinks [default=auto]]),
                   [enable_mapping=$enableval],
                   [enable_mapping=yes])

ICONMAP="true"
if test "x$enable_mapping" != "xno"; then
   UTILS_REQUIRED=0.8.7

   AC_MSG_CHECKING([icon-naming-utils >= $UTILS_REQUIRED])
   PKG_CHECK_EXISTS(icon-naming-utils >= $UTILS_REQUIRED,
                    have_utils=yes, have_utils=no)
   if test "x$have_utils" = "xyes"; then
      UTILS_PATH="`$PKG_CONFIG --variable=program_path icon-naming-utils`"
      ICONMAP="$UTILS_PATH/icon-name-mapping"
      AC_MSG_RESULT([yes])
   else
      AC_MSG_RESULT([no])
      AC_MSG_ERROR([icon-naming-utils >= $UTILS_REQUIRED is required to build
                    and install nexaris-icon-theme])
   fi
else
   ICONMAP="false"
fi

AC_SUBST(ICONMAP)

AC_CONFIG_FILES([
Makefile
po/Makefile.in
src/Makefile
menta/Makefile
nexaris/Makefile
nexaris/8x8/Makefile
nexaris/8x8/emblems/Makefile
nexaris/16x16/Makefile
nexaris/16x16/actions/Makefile
nexaris/16x16/apps/Makefile
nexaris/16x16/categories/Makefile
nexaris/16x16/devices/Makefile
nexaris/16x16/emblems/Makefile
nexaris/16x16/mimetypes/Makefile
nexaris/16x16/places/Makefile
nexaris/16x16/status/Makefile
nexaris/22x22/Makefile
nexaris/22x22/actions/Makefile
nexaris/22x22/apps/Makefile
nexaris/22x22/categories/Makefile
nexaris/22x22/devices/Makefile
nexaris/22x22/emblems/Makefile
nexaris/22x22/mimetypes/Makefile
nexaris/22x22/places/Makefile
nexaris/22x22/status/Makefile
nexaris/24x24/Makefile
nexaris/24x24/actions/Makefile
nexaris/24x24/apps/Makefile
nexaris/24x24/categories/Makefile
nexaris/24x24/devices/Makefile
nexaris/24x24/emblems/Makefile
nexaris/24x24/mimetypes/Makefile
nexaris/24x24/places/Makefile
nexaris/24x24/status/Makefile
nexaris/32x32/Makefile
nexaris/32x32/actions/Makefile
nexaris/32x32/apps/Makefile
nexaris/32x32/categories/Makefile
nexaris/32x32/devices/Makefile
nexaris/32x32/emblems/Makefile
nexaris/32x32/mimetypes/Makefile
nexaris/32x32/places/Makefile
nexaris/32x32/status/Makefile
nexaris/48x48/Makefile
nexaris/48x48/actions/Makefile
nexaris/48x48/apps/Makefile
nexaris/48x48/categories/Makefile
nexaris/48x48/devices/Makefile
nexaris/48x48/emblems/Makefile
nexaris/48x48/mimetypes/Makefile
nexaris/48x48/places/Makefile
nexaris/48x48/status/Makefile
nexaris/64x64/Makefile
nexaris/64x64/status/Makefile
nexaris/96x96/Makefile
nexaris/96x96/status/Makefile
nexaris/256x256/Makefile
nexaris/256x256/actions/Makefile
nexaris/256x256/apps/Makefile
nexaris/256x256/categories/Makefile
nexaris/256x256/devices/Makefile
nexaris/256x256/emblems/Makefile
nexaris/256x256/mimetypes/Makefile
nexaris/256x256/places/Makefile
nexaris/256x256/status/Makefile
nexaris/scalable/Makefile
nexaris/scalable-up-to-32/Makefile
])

AC_OUTPUT
