# Minimal gtk-doc.m4 stub for environments without gtk-doc.
# Disables GTK-Doc unconditionally; sufficient for build verification.
AC_DEFUN([GTK_DOC_CHECK],
[AC_ARG_ENABLE(gtk-doc,
  AS_HELP_STRING([--enable-gtk-doc],[build GTK documentation @<:@default=disabled@:>@]),
  [enable_gtk_doc=$enableval],
  [enable_gtk_doc=no])
AM_CONDITIONAL([ENABLE_GTK_DOC], [test "x$enable_gtk_doc" = "xyes"])
AC_MSG_RESULT([gtk-doc: $enable_gtk_doc])
])
