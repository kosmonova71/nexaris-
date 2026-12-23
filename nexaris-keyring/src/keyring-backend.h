#ifndef __KEYRING_BACKEND_H__
#define __KEYRING_BACKEND_H__

#include <glib.h>
#include <gio/gio.h>

G_BEGIN_DECLS

#define KEYRING_BACKEND_GET_INSTANCE(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), KEYRING_BACKEND_TYPE, KeyringBackend))

#define KEYRING_BACKEND(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), KEYRING_BACKEND_TYPE, KeyringBackend))

#define KEYRING_BACKEND_GET_PRIVATE(o) (G_TYPE_INSTANCE_GET_PRIVATE ((o), KEYRING_BACKEND_TYPE, KeyringBackendPrivate))

#define KEYRING_BACKEND_TYPE (keyring_backend_get_type ())

typedef struct _KeyringBackend KeyringBackend;
typedef struct _KeyringBackendClass KeyringBackendClass;
typedef struct _KeyringBackendPrivate KeyringBackendPrivate;

struct _KeyringBackend {
  GObject parent_data;

  /*< private >*/
  struct _KeyringBackendPrivate *priv;
};

struct _KeyringStore;

struct _KeyringBackendPrivate {
  struct _KeyringStore *store;
  gboolean locked;
};

struct _KeyringBackendClass {
  GObjectClass parent_class;
  void (*unlocked_changed) (KeyringBackend *backend,
                              gboolean       unlocked);
};

GType keyring_backend_get_type (void);

/* Create a new keyring backend instance */
KeyringBackend *keyring_backend_new (const gchar *keyring_path);

/* Get the default keyring backend */
KeyringBackend *keyring_backend_get_default (void);

/* Unlock the keyring */
gboolean keyring_backend_unlock (KeyringBackend *backend,
                                  GCancellable   *cancellable,
                                  GError        **error);

/* Lock the keyring */
void keyring_backend_lock (KeyringBackend *backend);

/* Store a secret */
gboolean keyring_backend_store_secret (KeyringBackend *backend,
                                        const gchar      *label,
                                        const gchar      *secret,
                                        GHashTable       *attributes,
                                        GCancellable     *cancellable,
                                        GError          **error);

/* Retrieve a secret */
gboolean keyring_backend_get_secret (KeyringBackend *backend,
                                      const gchar      *label,
                                      GHashTable       *attributes,
                                      gchar            **out_secret,
                                      GError          **error);

/* Delete a secret */
gboolean keyring_backend_delete_secret (KeyringBackend *backend,
                                         const gchar      *label,
                                         GHashTable       *attributes,
                                         GCancellable     *cancellable,
                                         GError          **error);

/* List all secrets */
GList *keyring_backend_list_secrets (KeyringBackend *backend,
                                      GError          **error);

/* Check if keyring is unlocked */
gboolean keyring_backend_is_unlocked (KeyringBackend *backend);

/* Set unlocked state and emit signal */
void keyring_backend_set_unlocked (KeyringBackend *backend,
                                    gboolean       unlocked);

/* Save keyring state to disk */
gboolean keyring_backend_save (KeyringBackend *backend,
                                GCancellable    *cancellable,
                                GError         **error);

/* Load keyring state from disk */
gboolean keyring_backend_load (KeyringBackend *backend,
                                GCancellable    *cancellable,
                                GError         **error);

G_END_DECLS

#endif /* __KEYRING_BACKEND_H__ */
