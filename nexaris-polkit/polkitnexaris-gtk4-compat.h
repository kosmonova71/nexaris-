/*
 * polkitnexaris-gtk4-compat.h - thin wrapper; the implementation lives in
 * nexaris-libs/gtk4-compat/nexaris-gtk4-compat.h (shared canonical copy).
 * Icon pixbuf loader is implemented in polkitnexaris-compat.c.
 */
#ifndef POLKITNEXARIS_GTK4_COMPAT_WRAPPER_H
#define POLKITNEXARIS_GTK4_COMPAT_WRAPPER_H

#define NEXARIS_GTK4_COMPAT_ICON_PIXBUF polkitnexaris_icon_theme_load_icon_pixbuf

#include "../nexaris-libs/gtk4-compat/nexaris-gtk4-compat.h"

#endif /* POLKITNEXARIS_GTK4_COMPAT_WRAPPER_H */
