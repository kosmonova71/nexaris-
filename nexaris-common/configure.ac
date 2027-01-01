AC_PREREQ(2.54)
AC_INIT([nexaris-common], [1.28.1], [https://github.com/nexaris-desktop/nexaris-common])

AC_CONFIG_SRCDIR([macros/nexaris-autogen])
AC_CONFIG_MACRO_DIR([macros])

nexaris_COMMON_INIT

AM_INIT_AUTOMAKE([1.9 foreign no-dist-gzip dist-xz check-news])

m4_ifdef([AM_SILENT_RULES], [AM_SILENT_RULES([no])])

if test -z "$enable_maintainer_mode"; then
    enable_maintainer_mode=yes
fi

AM_MAINTAINER_MODE([enable])

AC_PROG_CC
nexaris_COMPILE_WARNINGS

AC_CONFIG_FILES([
Makefile
macros/Makefile
doc-build/Makefile
doc-build/nexaris-doc-common
doc/Makefile
])

AC_OUTPUT
