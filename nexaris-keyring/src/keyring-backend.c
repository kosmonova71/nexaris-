#define G_LOG_DOMAIN "nexaris-keyring"

#include "keyring-backend.h"

#include <string.h>

#include "keyring-store.h"

static GQuark keyring_error_quark = 0;

static GQuark
keyring_get_quark (void)
{
  if (!keyring_error_quark)
    keyring_error_quark = g_quark_from_static_string ("nexaris-keyring-error");
  return keyring_error_quark;
}

enum
{
  SIGNAL_UNLOCKED_CHANGED
};

static guint keyring_backend_signals[1];

static gpointer keyring_backend_parent_class = NULL;

static void
keyring_backend_finalize (GObject *object)
{
  KeyringBackend *self = KEYRING_BACKEND (object);

  if (self->priv->store != NULL)
    keyring_store_free (self->priv->store);

  self->priv->store = NULL;
  g_free (self->priv);

  G_OBJECT_CLASS (keyring_backend_parent_class)->finalize (object);
}

static void
keyring_backend_class_init (KeyringBackendClass *klass)
{
  keyring_backend_parent_class = g_type_class_peek_parent (klass);

  G_OBJECT_CLASS (klass)->finalize = keyring_backend_finalize;

  keyring_backend_signals[SIGNAL_UNLOCKED_CHANGED] =
    g_signal_new ("unlocked-changed",
                  G_TYPE_FROM_CLASS (klass),
                  G_SIGNAL_RUN_LAST,
                  G_STRUCT_OFFSET (KeyringBackendClass, unlocked_changed),
                  NULL, NULL,
                  g_cclosure_marshal_generic,
                  G_TYPE_NONE, 1, G_TYPE_BOOLEAN);
}

static void
keyring_backend_instance_init (KeyringBackend *self)
{
  self->priv = g_new0 (KeyringBackendPrivate, 1);
}

GType
keyring_backend_get_type (void)
{
  static GType type = 0;

  if (type == 0)
    {
      GTypeInfo info = {
        .class_size     = sizeof (KeyringBackendClass),
        .base_init      = NULL,
        .base_finalize  = NULL,
        .class_init     = (GClassInitFunc) keyring_backend_class_init,
        .class_finalize = NULL,
        .class_data     = NULL,
        .instance_size  = sizeof (KeyringBackend),
        .n_preallocs    = 0,
        .instance_init  = (GInstanceInitFunc) keyring_backend_instance_init,
        .value_table    = NULL
      };

      type = g_type_register_static (G_TYPE_OBJECT, "KeyringBackend", &info, 0);
    }

  return type;
}

static gboolean
set_error (GError **error, const gchar *message)
{
  g_set_error (error, keyring_get_quark (), 0, "%s", message);
  return FALSE;
}

static StoreCollection *
get_collection (KeyringBackend *backend, GError **error)
{
  StoreCollection *collection;

  if (backend->priv->store == NULL)
    {
      set_error (error, "Keyring backend has no store");
      return NULL;
    }

  collection = keyring_store_get_default_collection (backend->priv->store);
  if (collection == NULL)
    {
      set_error (error, "Keyring has no default collection");
      return NULL;
    }

  if (collection->locked)
    {
      set_error (error, "Keyring is locked");
      return NULL;
    }

  return collection;
}

static gboolean
attributes_match (const GHashTable *attributes, const GHashTable *expected)
{
  if (expected == NULL)
    return TRUE;

  GHashTableIter iter;
  gchar *key;
  gchar *value;

  g_hash_table_iter_init (&iter, (GHashTable *) expected);
  while (g_hash_table_iter_next (&iter, (gpointer *) &key,
                                (gpointer *) &value))
    {
      const gchar *actual = g_hash_table_lookup ((GHashTable *) attributes, key);
      if (actual == NULL || g_strcmp0 (actual, value) != 0)
        return FALSE;
    }

  return TRUE;
}

static StoreItem *
find_item (StoreCollection *collection, const gchar *label,
           const GHashTable *attributes)
{
  for (GList *l = collection->items; l != NULL; l = l->next)
    {
      StoreItem *item = (StoreItem *) l->data;
      if (g_strcmp0 (item->label, label) == 0 &&
          attributes_match (item->attributes, attributes))
        return item;
    }
  return NULL;
}

static void
set_item_secret (StoreItem *item, const gchar *secret)
{
  gsize length = strlen (secret);

  g_free (item->secret);
  item->secret = (guchar *) g_malloc (length + 1);
  if (length > 0)
    memcpy (item->secret, secret, length);
  item->secret[length] = '\0';
  item->secret_len = length;
  item->modified = g_get_real_time ();
}

KeyringBackend *
keyring_backend_new (const gchar *keyring_path)
{
  KeyringBackend *self;
  GError *error = NULL;
  KeyringStore *store = NULL;
  gchar *store_path = NULL;
  gchar *key_path = NULL;

  if (keyring_path == NULL)
    {
      store = keyring_store_new (NULL, NULL, &error);
    }
  else
    {
      store_path = g_build_filename (keyring_path, "secrets.nrk", NULL);
      key_path = g_strdup_printf ("%s.key", store_path);
      store = keyring_store_new (store_path, key_path, &error);
    }

  if (store == NULL)
    {
      g_free (store_path);
      g_free (key_path);
      if (error != NULL)
        g_warning ("Cannot create keyring backend: %s", error->message);
      g_clear_error (&error);
      return NULL;
    }

  self = g_object_new (KEYRING_BACKEND_TYPE, NULL);
  self->priv->store = store;

  {
    StoreCollection *collection = keyring_store_get_default_collection (store);
    if (collection != NULL)
      collection->locked = FALSE;
    self->priv->locked = FALSE;
  }

  g_free (store_path);
  g_free (key_path);
  return self;
}

KeyringBackend *
keyring_backend_get_default (void)
{
  static KeyringBackend *default_backend = NULL;

  if (!default_backend)
    default_backend = keyring_backend_new (NULL);

  return default_backend;
}

gboolean
keyring_backend_unlock (KeyringBackend *backend,
                        GCancellable   *cancellable,
                        GError        **error)
{
  StoreCollection *collection;

  g_return_val_if_fail (backend, FALSE);
  g_return_val_if_fail (error, FALSE);

  (void) cancellable;

  collection = keyring_store_get_default_collection (backend->priv->store);
  if (collection == NULL)
    return set_error (error, "Keyring has no default collection");

  collection->locked = FALSE;
  backend->priv->locked = FALSE;
  g_signal_emit (backend, keyring_backend_signals[SIGNAL_UNLOCKED_CHANGED], 0,
                 TRUE);
  return TRUE;
}

void
keyring_backend_lock (KeyringBackend *backend)
{
  StoreCollection *collection;

  g_return_if_fail (backend);

  collection = keyring_store_get_default_collection (backend->priv->store);
  if (collection == NULL)
    return;

  collection->locked = TRUE;
  backend->priv->locked = TRUE;
  g_signal_emit (backend, keyring_backend_signals[SIGNAL_UNLOCKED_CHANGED], 0,
                 FALSE);
}

gboolean
keyring_backend_store_secret (KeyringBackend *backend,
                              const gchar      *label,
                              const gchar      *secret,
                              GHashTable       *attributes,
                              GCancellable     *cancellable,
                              GError          **error)
{
  StoreCollection *collection;
  StoreItem *item;
  GHashTable *item_attributes;

  g_return_val_if_fail (backend, FALSE);
  g_return_val_if_fail (label != NULL, FALSE);
  g_return_val_if_fail (secret != NULL, FALSE);
  g_return_val_if_fail (error, FALSE);

  (void) cancellable;

  collection = get_collection (backend, error);
  if (collection == NULL)
    return FALSE;

  item = find_item (collection, label, attributes);
  if (item != NULL)
    {
      g_free (item->label);
      item->label = g_strdup (label);
      g_free (item->type);
      item->type = g_strdup ("text/plain");
      g_hash_table_unref (item->attributes);
      item_attributes =
          g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
      if (attributes != NULL)
        {
          GHashTableIter iter;
          gchar *key;
          gchar *value;
          g_hash_table_iter_init (&iter, attributes);
          while (g_hash_table_iter_next (&iter, (gpointer *) &key,
                                        (gpointer *) &value))
            g_hash_table_insert (item_attributes, g_strdup (key), g_strdup (value));
        }
      item->attributes = item_attributes;
      set_item_secret (item, secret);
    }
  else
    {
      item = g_new0 (StoreItem, 1);
      item->id = g_uuid_string_random ();
      item->label = g_strdup (label);
      item->type = g_strdup ("text/plain");
      item->attributes =
          g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
      if (attributes != NULL)
        {
          GHashTableIter iter;
          gchar *key;
          gchar *value;
          g_hash_table_iter_init (&iter, attributes);
          while (g_hash_table_iter_next (&iter, (gpointer *) &key,
                                        (gpointer *) &value))
            g_hash_table_insert (item->attributes, g_strdup (key),
                                 g_strdup (value));
        }
      set_item_secret (item, secret);
      item->created = item->modified = g_get_real_time ();
      collection->items = g_list_append (collection->items, item);
    }

  if (!keyring_store_save (backend->priv->store, error))
    return FALSE;

  return TRUE;
}

gboolean
keyring_backend_get_secret (KeyringBackend *backend,
                            const gchar      *label,
                            GHashTable       *attributes,
                            gchar            **out_secret,
                            GError          **error)
{
  StoreCollection *collection;
  StoreItem *item;

  g_return_val_if_fail (backend, FALSE);
  g_return_val_if_fail (label != NULL, FALSE);
  g_return_val_if_fail (out_secret != NULL, FALSE);
  g_return_val_if_fail (error, FALSE);

  *out_secret = NULL;

  collection = get_collection (backend, error);
  if (collection == NULL)
    return FALSE;

  item = find_item (collection, label, attributes);
  if (item == NULL)
    return set_error (error, "Secret not found");

  *out_secret = g_new (gchar, item->secret_len + 1);
  if (item->secret_len > 0)
    memcpy (*out_secret, item->secret, item->secret_len);
  (*out_secret)[item->secret_len] = '\0';

  return TRUE;
}

gboolean
keyring_backend_delete_secret (KeyringBackend *backend,
                               const gchar      *label,
                               GHashTable       *attributes,
                               GCancellable     *cancellable,
                               GError          **error)
{
  StoreCollection *collection;
  StoreItem *item;

  g_return_val_if_fail (backend, FALSE);
  g_return_val_if_fail (label != NULL, FALSE);
  g_return_val_if_fail (error, FALSE);

  (void) cancellable;

  collection = get_collection (backend, error);
  if (collection == NULL)
    return FALSE;

  item = find_item (collection, label, attributes);
  if (item == NULL)
    return set_error (error, "Secret not found");

  collection->items = g_list_remove (collection->items, item);
  g_free (item->id);
  g_free (item->label);
  g_free (item->type);
  g_hash_table_unref (item->attributes);
  g_free (item->secret);
  g_free (item);

  if (!keyring_store_save (backend->priv->store, error))
    return FALSE;

  return TRUE;
}

GList *
keyring_backend_list_secrets (KeyringBackend *backend,
                              GError          **error)
{
  StoreCollection *collection;
  GList *list = NULL;

  g_return_val_if_fail (backend, NULL);
  g_return_val_if_fail (error, NULL);

  collection = get_collection (backend, error);
  if (collection == NULL)
    return NULL;

  for (GList *l = collection->items; l != NULL; l = l->next)
    {
      StoreItem *item = (StoreItem *) l->data;
      list = g_list_append (list, g_strdup (item->label));
    }

  return list;
}

gboolean
keyring_backend_is_unlocked (KeyringBackend *backend)
{
  StoreCollection *collection;

  g_return_val_if_fail (backend, FALSE);
  collection = keyring_store_get_default_collection (backend->priv->store);
  return collection != NULL && !collection->locked;
}

void
keyring_backend_set_unlocked (KeyringBackend *backend,
                               gboolean       unlocked)
{
  StoreCollection *collection;

  g_return_if_fail (backend);

  collection = keyring_store_get_default_collection (backend->priv->store);
  if (collection == NULL)
    return;

  if (collection->locked == !unlocked)
    return;

  collection->locked = !unlocked;
  backend->priv->locked = collection->locked;
  g_signal_emit (backend, keyring_backend_signals[SIGNAL_UNLOCKED_CHANGED], 0,
                 unlocked);
}

gboolean
keyring_backend_save (KeyringBackend *backend,
                       GCancellable    *cancellable,
                       GError         **error)
{
  StoreCollection *collection;
  gboolean was_locked;
  gboolean result;

  g_return_val_if_fail (backend, FALSE);
  g_return_val_if_fail (error, FALSE);

  (void) cancellable;

  collection = keyring_store_get_default_collection (backend->priv->store);
  if (collection == NULL)
    return set_error (error, "Keyring has no default collection");

  was_locked = collection->locked;
  collection->locked = FALSE;

  result = keyring_store_save (backend->priv->store, error);

  collection->locked = was_locked;

  return result;
}

gboolean
keyring_backend_load (KeyringBackend *backend,
                       GCancellable    *cancellable,
                       GError         **error)
{
  KeyringStore *store;
  StoreCollection *collection;

  g_return_val_if_fail (backend, FALSE);
  g_return_val_if_fail (error, FALSE);

  (void) cancellable;

  store = keyring_store_new (backend->priv->store->store_path,
                             backend->priv->store->key_path, error);
  if (store == NULL)
    return FALSE;

  keyring_store_free (backend->priv->store);
  backend->priv->store = store;

  collection = keyring_store_get_default_collection (store);
  if (collection != NULL)
    collection->locked = FALSE;
  backend->priv->locked = FALSE;

  return TRUE;
}