#ifndef KEYRING_STORE_H
#define KEYRING_STORE_H

#include <glib.h>

typedef struct _StoreItem StoreItem;
typedef struct _StoreCollection StoreCollection;
typedef struct _KeyringStore KeyringStore;

struct _StoreItem {
  gchar *id;
  gchar *label;
  gchar *type;
  GHashTable *attributes;
  guchar *secret;
  gsize secret_len;
  guint64 created;
  guint64 modified;
};

struct _StoreCollection {
  gchar *id;
  gchar *label;
  gboolean locked;
  gboolean persistent;
  guint64 created;
  guint64 modified;
  GList *items;
};

struct _KeyringStore {
  GList *collections;
  GHashTable *aliases;
  gchar *store_path;
  gchar *key_path;
};

StoreCollection *keyring_store_create_collection (KeyringStore *store,
                                                  const gchar  *id,
                                                  const gchar  *label,
                                                  gboolean      persistent,
                                                  gboolean      locked);
StoreItem *keyring_store_create_item (KeyringStore *store,
                                      StoreCollection *collection,
                                      const gchar  *id,
                                      const gchar  *label,
                                      const gchar  *type,
                                      GHashTable   *attributes,
                                      const guchar *secret,
                                      gsize         secret_len);
void keyring_store_item_free (StoreItem *item);
void keyring_store_remove_item (StoreCollection *collection, StoreItem *item);
void keyring_store_remove_collection (KeyringStore *store, StoreCollection *collection);

KeyringStore *keyring_store_new (const gchar *store_path,
                                const gchar *key_path,
                                GError     **error);
void keyring_store_free (KeyringStore *store);

gboolean keyring_store_save (KeyringStore *store, GError **error);
gboolean keyring_store_reload (KeyringStore *store, GError **error);

StoreCollection *keyring_store_get_collection (KeyringStore *store,
                                              const gchar  *id);
StoreItem *keyring_store_get_item (KeyringStore *store, const gchar *id);
StoreCollection *keyring_store_get_default_collection (KeyringStore *store);

gchar *keyring_store_default_path (void);

#endif /* KEYRING_STORE_H */