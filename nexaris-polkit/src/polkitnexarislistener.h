/*
 * Copyright (C) 2009 Red Hat, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General
 * Public License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Author: David Zeuthen <davidz@redhat.com>
 */

#ifndef __POLKIT_Nexaris_LISTENER_H
#define __POLKIT_Nexaris_LISTENER_H

#include <polkitagent/polkitagent.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLKIT_Nexaris_TYPE_LISTENER          (polkit_nexaris_listener_get_type())
#define POLKIT_Nexaris_LISTENER(o)            (G_TYPE_CHECK_INSTANCE_CAST ((o), POLKIT_Nexaris_TYPE_LISTENER, PolkitNexarisListener))
#define POLKIT_Nexaris_LISTENER_CLASS(k)      (G_TYPE_CHECK_CLASS_CAST((k), POLKIT_Nexaris_TYPE_LISTENER, PolkitNexarisListenerClass))
#define POLKIT_Nexaris_LISTENER_GET_CLASS(o)  (G_TYPE_INSTANCE_GET_CLASS ((o), POLKIT_Nexaris_TYPE_LISTENER, PolkitNexarisListenerClass))
#define POLKIT_Nexaris_IS_LISTENER(o)         (G_TYPE_CHECK_INSTANCE_TYPE ((o), POLKIT_Nexaris_TYPE_LISTENER))
#define POLKIT_Nexaris_IS_LISTENER_CLASS(k)   (G_TYPE_CHECK_CLASS_TYPE ((k), POLKIT_Nexaris_TYPE_LISTENER))

typedef struct _PolkitNexarisListener PolkitNexarisListener;
typedef struct _PolkitNexarisListenerClass PolkitNexarisListenerClass;

GType                 polkit_nexaris_listener_get_type   (void) G_GNUC_CONST;
PolkitAgentListener  *polkit_nexaris_listener_new        (void);

#ifdef __cplusplus
}
#endif

#endif /* __POLKIT_Nexaris_LISTENER_H */
