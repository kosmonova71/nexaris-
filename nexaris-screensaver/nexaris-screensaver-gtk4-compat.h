/*
 * nexaris-screensaver-gtk4-compat.h - thin wrapper; the implementation
 * lives in nexaris-libs/gtk4-compat/nexaris-gtk4-compat.h (shared
 * canonical copy).  NOTE: nexaris-screensaver is currently not built by
 * install.sh; this wrapper is kept consistent for when it is revived.
 * No icon pixbuf loader is implemented, so gtk_icon_theme_load_icon()
 * resolves to the NULL stub (no call sites in this component).
 */
#ifndef NexarisScreensaver_GTK4_COMPAT_WRAPPER_H
#define NexarisScreensaver_GTK4_COMPAT_WRAPPER_H

#include "../nexaris-libs/gtk4-compat/nexaris-gtk4-compat.h"

#endif /* NexarisScreensaver_GTK4_COMPAT_WRAPPER_H */
