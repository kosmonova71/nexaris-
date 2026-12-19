# Minimal GOBJECT_INTROSPECTION_CHECK stub for environments without
# gobject-introspection.  Disables introspection; build verification only.
AC_DEFUN([GOBJECT_INTROSPECTION_CHECK],
[AC_ARG_ENABLE(introspection,
  AS_HELP_STRING([--enable-introspection],[build introspection data @<:@default=disabled@:>@]),
  [enable_introspection=$enableval],
  [enable_introspection=no])
AM_CONDITIONAL([HAVE_INTROSPECTION], [test "x$enable_introspection" = "xyes"])
found_introspection=no
INTROSPECTION_SCANNER=
INTROSPECTION_COMPILER=
INTROSPECTION_TYPELIB=
AC_SUBST(INTROSPECTION_SCANNER)
AC_SUBST(INTROSPECTION_COMPILER)
AC_SUBST(INTROSPECTION_TYPELIB)
AC_SUBST(INTROSPECTION_GIRS)
AC_SUBST(INTROSPECTION_GIRDIR)
AC_SUBST(INTROSPECTION_MAKEFILE, [/dev/null])
AC_MSG_RESULT([introspection: disabled])
])
