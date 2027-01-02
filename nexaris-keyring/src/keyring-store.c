#define G_LOG_DOMAIN "nexaris-keyring"

#include "keyring-store.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#include <json-glib/json-glib.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#define STORE_MAGIC "NXRK1"
#define STORE_HEADER_LEN (sizeof (STORE_MAGIC) - 1)
#define STORE_IV_LEN 12
#define STORE_TAG_LEN 16
#define STORE_KEY_LEN 32

static gchar *
strip_dashes (const gchar *uuid)
{
  gchar *result = g_strdup (uuid);
  gchar *dash;

  while ((dash = strchr (result, '-')) != NULL)
    memmove (dash, dash + 1, strlen (dash));

  return result;
}

static guchar *
read_entire_file (const gchar *path, gsize *out_length, GError **error)
{
  gchar *contents = NULL;
  gsize length = 0;

  if (!g_file_get_contents (path, &contents, &length, error))
    return NULL;

  guchar *data = (guchar *) g_malloc (length ? length : 1);
  if (length > 0)
    memcpy (data, contents, length);
  g_free (contents);

  if (out_length)
    *out_length = length;

  return data;
}

static gboolean
write_entire_file (const gchar *path, const void *data, gsize length,
                   GError **error)
{
  gchar *tmp_path = g_strdup_printf ("%s.tmp.%u", path, (guint) getpid ());
  gint fd = -1;
  gboolean success = FALSE;
  const guchar *p = data;
  gsize left = length;

  fd = open (tmp_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                   "Cannot open %s: %s", tmp_path, g_strerror (errno));
      goto out;
    }

  while (left > 0)
    {
      ssize_t written = write (fd, p, left);
      if (written < 0)
        {
          if (errno == EINTR)
            continue;
          g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                       "Cannot write %s: %s", tmp_path, g_strerror (errno));
          goto out;
        }
      p += written;
      left -= (gsize) written;
    }

  if (fsync (fd) != 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                   "Cannot sync %s: %s", tmp_path, g_strerror (errno));
      goto out;
    }

  if (close (fd) < 0)
    {
      fd = -1;
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                   "Cannot close %s: %s", tmp_path, g_strerror (errno));
      goto out;
    }
  fd = -1;

  if (rename (tmp_path, path) != 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                   "Cannot replace %s: %s", path, g_strerror (errno));
      goto out;
    }

  if (chmod (path, 0600) != 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_PERMISSION_DENIED,
                   "Cannot chmod %s: %s", path, g_strerror (errno));
      goto out;
    }

  success = TRUE;

out:
  if (fd >= 0)
    close (fd);
  if (!success)
    unlink (tmp_path);
  g_free (tmp_path);
  return success;
}

static gboolean
crypt_buffer (const guchar key[STORE_KEY_LEN],
              const guchar iv[STORE_IV_LEN],
              const guchar *input, gsize input_len,
              guchar *output, guchar *tag, gboolean encrypt,
              gsize *out_length)
{
  EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new ();
  int len = 0;
  int total = 0;
  gboolean ok = FALSE;

  if (ctx == NULL)
    return FALSE;

  if (encrypt)
    {
      if (EVP_EncryptInit_ex (ctx, EVP_aes_256_gcm (), NULL, NULL, NULL) != 1)
        goto out;
      if (EVP_CIPHER_CTX_ctrl (ctx, EVP_CTRL_GCM_SET_IVLEN, STORE_IV_LEN,
                               NULL) != 1)
        goto out;
      if (EVP_EncryptInit_ex (ctx, NULL, NULL, key, iv) != 1)
        goto out;
      if (EVP_EncryptUpdate (ctx, output, &len, input, (int) input_len) != 1)
        goto out;
      total = len;
      if (EVP_EncryptFinal_ex (ctx, output + total, &len) != 1)
        goto out;
      total += len;
      if (EVP_CIPHER_CTX_ctrl (ctx, EVP_CTRL_GCM_GET_TAG, STORE_TAG_LEN,
                              tag) != 1)
        goto out;
      ok = TRUE;
    }
  else
    {
      if (EVP_DecryptInit_ex (ctx, EVP_aes_256_gcm (), NULL, NULL, NULL) != 1)
        goto out;
      if (EVP_CIPHER_CTX_ctrl (ctx, EVP_CTRL_GCM_SET_IVLEN, STORE_IV_LEN,
                               NULL) != 1)
        goto out;
      if (EVP_DecryptInit_ex (ctx, NULL, NULL, key, iv) != 1)
        goto out;
      if (EVP_DecryptUpdate (ctx, output, &len, input, (int) input_len) != 1)
        goto out;
      total = len;
      if (EVP_CIPHER_CTX_ctrl (ctx, EVP_CTRL_GCM_SET_TAG, STORE_TAG_LEN,
                              tag) != 1)
        goto out;
      if (EVP_DecryptFinal_ex (ctx, output + total, &len) != 1)
        goto out;
      total += len;
      ok = TRUE;
    }

  if (ok && out_length != NULL)
    *out_length = (gsize) total;

out:
  EVP_CIPHER_CTX_free (ctx);
  return ok;
}

static gboolean
load_or_create_key (const gchar *path, guchar key[STORE_KEY_LEN],
                    GError **error)
{
  guchar *data = NULL;
  gsize length = 0;

  if (g_file_test (path, G_FILE_TEST_EXISTS))
    {
      data = read_entire_file (path, &length, error);
      if (data == NULL)
        return FALSE;
      if (length != STORE_KEY_LEN)
        {
          g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                       "Key file %s does not contain 32 bytes", path);
          g_free (data);
          return FALSE;
        }
      memcpy (key, data, STORE_KEY_LEN);
      g_free (data);
      return TRUE;
    }

  if (RAND_bytes (key, STORE_KEY_LEN) != 1)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                   "Cannot generate random key");
      return FALSE;
    }

  if (!write_entire_file (path, key, STORE_KEY_LEN, error))
    return FALSE;

  return TRUE;
}

static guchar *
encrypt_store (const guchar key[STORE_KEY_LEN], const gchar *plaintext,
               gsize *out_length)
{
  guchar iv[STORE_IV_LEN];
  guchar tag[STORE_TAG_LEN];
  gsize plain_len = strlen (plaintext) + 1;
  gsize cipher_len;
  gsize cipher_total = 0;
  guchar *cipher;
  guchar *blob;
  gsize offset;

  if (RAND_bytes (iv, STORE_IV_LEN) != 1)
    return NULL;

  cipher_len = plain_len + EVP_MAX_BLOCK_LENGTH;
  cipher = g_malloc0 (cipher_len);
  if (!crypt_buffer (key, iv, (const guchar *) plaintext, plain_len,
                     cipher, tag, TRUE, &cipher_total))
    {
      g_free (cipher);
      return NULL;
    }

  blob = g_malloc (STORE_HEADER_LEN + STORE_IV_LEN + cipher_total + STORE_TAG_LEN);
  memcpy (blob, STORE_MAGIC, STORE_HEADER_LEN);
  memcpy (blob + STORE_HEADER_LEN, iv, STORE_IV_LEN);
  offset = STORE_HEADER_LEN + STORE_IV_LEN;
  memcpy (blob + offset, cipher, cipher_total);
  offset += cipher_total;
  memcpy (blob + offset, tag, STORE_TAG_LEN);

  g_free (cipher);
  *out_length = STORE_HEADER_LEN + STORE_IV_LEN + cipher_total + STORE_TAG_LEN;
  return blob;
}

static guchar *
decrypt_store (const guchar key[STORE_KEY_LEN], const guchar *blob,
               gsize length)
{
  const guchar *iv;
  const guchar *cipher;
  const guchar *tag;
  gsize cipher_len;

  if (length < STORE_HEADER_LEN + STORE_IV_LEN + STORE_TAG_LEN)
    return NULL;
  if (memcmp (blob, STORE_MAGIC, STORE_HEADER_LEN) != 0)
    return NULL;

  iv = blob + STORE_HEADER_LEN;
  cipher = iv + STORE_IV_LEN;
  tag = cipher + (length - STORE_HEADER_LEN - STORE_IV_LEN - STORE_TAG_LEN);
  cipher_len = length - STORE_HEADER_LEN - STORE_IV_LEN - STORE_TAG_LEN;

  /* New writes store the exact ciphertext length.  Older builds wrote a
   * block-padded buffer followed by the tag, so retry with progressively
   * shorter ciphertexts when authentication of the full length fails. */
  for (;;)
    {
      guchar *plain = g_malloc (cipher_len + 1);

      if (crypt_buffer (key, iv, cipher, cipher_len, plain, (guchar *) tag,
                        FALSE, NULL))
        {
          plain[cipher_len] = '\0';
          return plain;
        }
      g_free (plain);

      if (cipher_len == 0)
        return NULL;
      cipher_len--;
    }
}

static JsonNode *
store_to_json (KeyringStore *store)
{
  JsonNode *root = json_node_new (JSON_NODE_OBJECT);
  json_node_init_object (root, json_object_new ());
  JsonObject *root_obj = json_node_get_object (root);
  JsonArray *collections = json_array_new ();
  GHashTableIter iter;
  gchar *name;
  gchar *id;

  json_object_set_string_member (root_obj, "version", "1");

  for (GList *l = store->collections; l != NULL; l = l->next)
    {
      StoreCollection *collection = (StoreCollection *) l->data;

      if (!collection->persistent)
        continue;

      JsonNode *c_node = json_node_new (JSON_NODE_OBJECT);
      json_node_init_object (c_node, json_object_new ());
      JsonObject *c_obj = json_node_get_object (c_node);
      JsonArray *items = json_array_new ();

      json_object_set_string_member (c_obj, "id", collection->id);
      json_object_set_string_member (c_obj, "label", collection->label);
      json_object_set_boolean_member (c_obj, "locked", collection->locked);
      json_object_set_boolean_member (c_obj, "persistent",
                                      collection->persistent);
      json_object_set_double_member (c_obj, "created", (double) collection->created);
      json_object_set_double_member (c_obj, "modified", (double) collection->modified);

      for (GList *il = collection->items; il != NULL; il = il->next)
        {
          StoreItem *item = (StoreItem *) il->data;
          JsonNode *i_node = json_node_new (JSON_NODE_OBJECT);
          json_node_init_object (i_node, json_object_new ());
          JsonObject *i_obj = json_node_get_object (i_node);
          JsonArray *attrs = json_array_new ();

          json_object_set_string_member (i_obj, "id", item->id);
          json_object_set_string_member (i_obj, "label", item->label);
          json_object_set_string_member (i_obj, "type", item->type);
          if (item->secret_len > 0)
            {
              gchar *secret_b64 =
                  g_base64_encode (item->secret, item->secret_len);
              json_object_set_string_member (i_obj, "secret", secret_b64);
              g_free (secret_b64);
            }
          else
            {
              json_object_set_string_member (i_obj, "secret", "");
            }
          json_object_set_double_member (i_obj, "created", (double) item->created);
          json_object_set_double_member (i_obj, "modified", (double) item->modified);

          g_hash_table_iter_init (&iter, item->attributes);
          while (g_hash_table_iter_next (&iter, (gpointer *) &name,
                                          (gpointer *) &id))
            {
              JsonNode *attr_node = json_node_new (JSON_NODE_OBJECT);
              json_node_init_object (attr_node, json_object_new ());
              JsonObject *attr = json_node_get_object (attr_node);
              json_object_set_string_member (attr, "k", name);
              json_object_set_string_member (attr, "v", id);
              json_array_add_element (attrs, attr_node);
            }

          json_object_set_array_member (i_obj, "attributes", attrs);
          json_array_add_element (items, i_node);
        }

      json_object_set_array_member (c_obj, "items", items);
      json_array_add_element (collections, c_node);
    }

  json_object_set_array_member (root_obj, "collections", collections);

  JsonArray *aliases = json_array_new ();
  g_hash_table_iter_init (&iter, store->aliases);
  while (g_hash_table_iter_next (&iter, (gpointer *) &name,
                                  (gpointer *) &id))
    {
      JsonNode *alias_node = json_node_new (JSON_NODE_OBJECT);
      json_node_init_object (alias_node, json_object_new ());
      JsonObject *alias = json_node_get_object (alias_node);
      json_object_set_string_member (alias, "name", name);
      json_object_set_string_member (alias, "collection", id);
      json_array_add_element (aliases, alias_node);
    }
  json_object_set_array_member (root_obj, "aliases", aliases);

  return root;
}

static void
clear_collection (StoreCollection *collection)
{
  for (GList *l = collection->items; l != NULL; )
    {
      StoreItem *item = (StoreItem *) l->data;
      l = g_list_next (l);
      collection->items = g_list_remove (collection->items, item);
      g_free (item->id);
      g_free (item->label);
      g_free (item->type);
      g_hash_table_unref (item->attributes);
      g_free (item->secret);
      g_free (item);
    }
  g_free (collection->id);
  g_free (collection->label);
  g_free (collection);
}

static void
clear_store (KeyringStore *store)
{
  for (GList *l = store->collections; l != NULL; )
    {
      StoreCollection *collection = (StoreCollection *) l->data;
      l = g_list_next (l);
      store->collections = g_list_remove (store->collections, collection);
      clear_collection (collection);
    }
  g_hash_table_remove_all (store->aliases);
}

StoreCollection *
keyring_store_create_collection (KeyringStore *store,
                                const gchar  *id,
                                const gchar  *label,
                                gboolean      persistent,
                                gboolean      locked)
{
  StoreCollection *collection = g_new0 (StoreCollection, 1);

  collection->id = g_strdup (id);
  collection->label = g_strdup (label);
  collection->persistent = persistent;
  collection->locked = locked;
  collection->created = collection->modified = g_get_real_time ();
  store->collections = g_list_append (store->collections, collection);

  return collection;
}

StoreItem *
keyring_store_create_item (KeyringStore *store,
                          StoreCollection *collection,
                          const gchar  *id,
                          const gchar  *label,
                          const gchar  *type,
                          GHashTable   *attributes,
                          const guchar *secret,
                          gsize         secret_len)
{
  StoreItem *item = g_new0 (StoreItem, 1);

  (void) store;

  item->id = g_strdup (id);
  item->label = g_strdup (label);
  item->type = g_strdup (type);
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
        g_hash_table_insert (item->attributes, g_strdup (key), g_strdup (value));
    }

  if (secret != NULL && secret_len > 0)
    {
      item->secret = g_malloc (secret_len);
      memcpy (item->secret, secret, secret_len);
    }
  item->secret_len = secret_len;
  item->created = item->modified = g_get_real_time ();
  collection->items = g_list_append (collection->items, item);

  return item;
}

void
keyring_store_item_free (StoreItem *item)
{
  if (item == NULL)
    return;

  g_free (item->id);
  g_free (item->label);
  g_free (item->type);
  g_hash_table_unref (item->attributes);
  g_free (item->secret);
  g_free (item);
}

void
keyring_store_remove_item (StoreCollection *collection, StoreItem *item)
{
  collection->items = g_list_remove (collection->items, item);
  keyring_store_item_free (item);
}

void
keyring_store_remove_collection (KeyringStore *store, StoreCollection *collection)
{
  store->collections = g_list_remove (store->collections, collection);

  for (GList *l = collection->items; l != NULL; l = l->next)
    keyring_store_item_free ((StoreItem *) l->data);
  g_list_free (collection->items);

  g_free (collection->id);
  g_free (collection->label);
  g_free (collection);
}

static void
collection_from_json (KeyringStore *store, JsonObject *c_obj)
{
  StoreCollection *collection = g_new0 (StoreCollection, 1);
  JsonArray *items;
  guint i;

  collection->id = g_strdup (json_object_get_string_member (c_obj, "id"));
  collection->label =
      g_strdup (json_object_get_string_member (c_obj, "label"));
  collection->locked =
      json_object_get_boolean_member (c_obj, "locked");
  collection->persistent =
      json_object_get_boolean_member (c_obj, "persistent");
  collection->created = (guint64) json_object_get_double_member (c_obj, "created");
  collection->modified = (guint64) json_object_get_double_member (c_obj, "modified");

  items = json_object_get_array_member (c_obj, "items");
  for (i = 0; i < json_array_get_length (items); i++)
    {
      JsonObject *i_obj = json_array_get_object_element (items, i);
      StoreItem *item = g_new0 (StoreItem, 1);
      JsonArray *attrs;

      item->id = g_strdup (json_object_get_string_member (i_obj, "id"));
      item->label = g_strdup (json_object_get_string_member (i_obj, "label"));
      item->type = g_strdup (json_object_get_string_member (i_obj, "type"));
      item->created = (guint64) json_object_get_double_member (i_obj, "created");
      item->modified = (guint64) json_object_get_double_member (i_obj, "modified");

      const gchar *secret_b64 =
          json_object_get_string_member (i_obj, "secret");
      if (secret_b64 != NULL && secret_b64[0] != '\0')
        {
          gsize secret_len = 0;
          item->secret = g_base64_decode (secret_b64, &secret_len);
          item->secret_len = secret_len;
        }

      item->attributes =
          g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);

      attrs = json_object_get_array_member (i_obj, "attributes");
      for (guint j = 0; j < json_array_get_length (attrs); j++)
        {
          JsonObject *attr = json_array_get_object_element (attrs, j);
          const gchar *k = json_object_get_string_member (attr, "k");
          const gchar *v = json_object_get_string_member (attr, "v");
          g_hash_table_insert (item->attributes, g_strdup (k), g_strdup (v));
        }

      collection->items = g_list_append (collection->items, item);
    }

  store->collections = g_list_append (store->collections, collection);
}

static gboolean
load_store_json (KeyringStore *store, JsonNode *root)
{
  JsonObject *root_obj;
  JsonArray *collections;
  JsonArray *aliases;
  guint i;

  if (root == NULL || json_node_get_node_type (root) != JSON_NODE_OBJECT)
    return FALSE;

  root_obj = json_node_get_object (root);
  collections = json_object_get_array_member (root_obj, "collections");
  aliases = json_object_get_array_member (root_obj, "aliases");

  if (collections == NULL)
    return FALSE;

  clear_store (store);

  for (i = 0; i < json_array_get_length (collections); i++)
    collection_from_json (store, json_array_get_object_element (collections, i));

  if (aliases != NULL)
    {
      for (i = 0; i < json_array_get_length (aliases); i++)
        {
          JsonObject *alias = json_array_get_object_element (aliases, i);
          const gchar *name = json_object_get_string_member (alias, "name");
          const gchar *id = json_object_get_string_member (alias, "collection");
          if (name != NULL && id != NULL)
            g_hash_table_insert (store->aliases, g_strdup (name), g_strdup (id));
        }
    }

  return TRUE;
}

static gboolean
deserialize_store (KeyringStore *store, const gchar *json)
{
  JsonNode *root = json_from_string (json, NULL);
  gboolean ok = root != NULL && load_store_json (store, root);

  if (root != NULL)
    json_node_free (root);

  return ok;
}

static gboolean
save_encrypted (KeyringStore *store, GError **error)
{
  guchar key[STORE_KEY_LEN];
  gchar *json;
  gsize json_len = 0;
  gsize blob_length = 0;
  guchar *blob;
  JsonGenerator *generator;
  gboolean ok = FALSE;

  if (!load_or_create_key (store->key_path, key, error))
    return FALSE;

  generator = json_generator_new ();
  g_object_ref_sink (generator);
  json_generator_set_root (generator, store_to_json (store));
  json = json_generator_to_data (generator, &json_len);
  g_object_unref (generator);

  blob = encrypt_store (key, json, &blob_length);
  if (blob == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                   "Cannot encrypt keyring store");
      g_free (json);
      return FALSE;
    }

  ok = write_entire_file (store->store_path, blob, blob_length, error);

  g_free (blob);
  g_free (json);
  return ok;
}

static gboolean
load_encrypted (KeyringStore *store, GError **error)
{
  guchar key[STORE_KEY_LEN];
  guchar *blob;
  gsize blob_length = 0;
  guchar *json;
  gboolean ok;

  if (!load_or_create_key (store->key_path, key, error))
    return FALSE;

  blob = read_entire_file (store->store_path, &blob_length, error);
  if (blob == NULL)
    return FALSE;

  json = decrypt_store (key, blob, blob_length);
  g_free (blob);

  if (json == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                   "Cannot decrypt keyring store %s", store->store_path);
      return FALSE;
    }

  ok = deserialize_store (store, (const gchar *) json);
  g_free (json);

  if (!ok)
    g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                 "Corrupt keyring store %s", store->store_path);

  return ok;
}

static void
import_legacy_store (KeyringStore *store)
{
  gchar *legacy =
      g_build_filename (g_get_home_dir (), ".nexaris", "keyring",
                        "secrets.conf", NULL);
  GKeyFile *key_file;
  GError *error = NULL;
  gchar **keys;
  guint i = 0;
  StoreCollection *default_collection;

  if (!g_file_test (legacy, G_FILE_TEST_EXISTS))
    {
      g_free (legacy);
      return;
    }

  key_file = g_key_file_new ();
  if (!g_key_file_load_from_file (key_file, legacy, G_KEY_FILE_NONE, &error))
    {
      g_debug ("Cannot read legacy keyring %s: %s", legacy,
               error != NULL ? error->message : "unknown error");
      g_clear_error (&error);
      g_key_file_free (key_file);
      g_free (legacy);
      return;
    }

  default_collection = keyring_store_get_default_collection (store);
  keys = g_key_file_get_keys (key_file, "secrets", NULL, NULL);

  for (i = 0; keys != NULL && i < g_strv_length (keys); i++)
    {
      const gchar *label = keys[i];
      gchar *secret = g_key_file_get_string (key_file, "secrets", label, NULL);
      StoreItem *item;
      gchar *uuid;

      if (secret == NULL)
        continue;

      item = g_new0 (StoreItem, 1);
      uuid = g_uuid_string_random ();
      item->id = strip_dashes (uuid);
      g_free (uuid);
      item->label = g_strdup (label);
      item->type = g_strdup ("text/plain");
      item->attributes =
          g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
      item->secret = (guchar *) g_strdup (secret);
      item->secret_len = strlen (secret);
      item->created = item->modified = g_get_real_time ();
      default_collection->items =
          g_list_append (default_collection->items, item);
      g_free (secret);
    }

  g_strfreev (keys);
  g_key_file_free (key_file);
  g_debug ("Imported %d secrets from legacy keyring %s", i, legacy);
  g_free (legacy);
}

KeyringStore *
keyring_store_new (const gchar *store_path, const gchar *key_path,
                   GError **error)
{
  KeyringStore *store = g_new0 (KeyringStore, 1);
  gchar *default_store;
  gchar *default_key;
  guchar key[STORE_KEY_LEN];
  gboolean is_new;

  default_store = keyring_store_default_path ();
  default_key = g_strdup_printf ("%s.key", default_store);

  store->store_path = g_strdup (store_path != NULL ? store_path : default_store);
  store->key_path = g_strdup (key_path != NULL ? key_path : default_key);

  store->collections = NULL;
  store->aliases = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
                                          g_free);

  {
    gchar *dir = g_path_get_dirname (store->store_path);

    if (g_mkdir_with_parents (dir, 0700) != 0)
      {
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
                     "Cannot create directory for %s: %s",
                     store->store_path, g_strerror (errno));
        g_free (dir);
        goto fail;
      }
    g_free (dir);
  }

  if (!load_or_create_key (store->key_path, key, error))
    goto fail;

  is_new = !g_file_test (store->store_path, G_FILE_TEST_EXISTS);

  if (is_new)
    {
      StoreCollection *collection;

      collection = g_new0 (StoreCollection, 1);
      collection->id = g_strdup ("default");
      collection->label = g_strdup ("Default");
      collection->locked = FALSE;
      collection->persistent = TRUE;
      collection->created = collection->modified = g_get_real_time ();
      store->collections = g_list_append (store->collections, collection);
      g_hash_table_insert (store->aliases, g_strdup ("default"),
                           g_strdup (collection->id));
      g_hash_table_insert (store->aliases, g_strdup ("login"),
                           g_strdup (collection->id));

      import_legacy_store (store);

      if (!save_encrypted (store, error))
        goto fail;
    }
  else if (!load_encrypted (store, error))
    {
      goto fail;
    }

  g_free (default_store);
  g_free (default_key);
  return store;

fail:
  g_free (default_store);
  g_free (default_key);
  keyring_store_free (store);
  return NULL;
}

void
keyring_store_free (KeyringStore *store)
{
  if (store == NULL)
    return;

  clear_store (store);
  g_hash_table_unref (store->aliases);
  g_free (store->store_path);
  g_free (store->key_path);
  g_free (store);
}

gboolean
keyring_store_save (KeyringStore *store, GError **error)
{
  return save_encrypted (store, error);
}

gboolean
keyring_store_reload (KeyringStore *store, GError **error)
{
  return load_encrypted (store, error);
}

StoreCollection *
keyring_store_get_collection (KeyringStore *store, const gchar *id)
{
  for (GList *l = store->collections; l != NULL; l = l->next)
    {
      StoreCollection *collection = (StoreCollection *) l->data;
      if (g_strcmp0 (collection->id, id) == 0)
        return collection;
    }
  return NULL;
}

StoreItem *
keyring_store_get_item (KeyringStore *store, const gchar *id)
{
  for (GList *l = store->collections; l != NULL; l = l->next)
    {
      StoreCollection *collection = (StoreCollection *) l->data;
      for (GList *il = collection->items; il != NULL; il = il->next)
        {
          StoreItem *item = (StoreItem *) il->data;
          if (g_strcmp0 (item->id, id) == 0)
            return item;
        }
    }
  return NULL;
}

StoreCollection *
keyring_store_get_default_collection (KeyringStore *store)
{
  return keyring_store_get_collection (store, "default");
}

gchar *
keyring_store_default_path (void)
{
  const gchar *data_dir = g_get_user_data_dir ();
  if (data_dir == NULL)
    data_dir = g_build_filename (g_get_home_dir (), ".local", "share", NULL);

  return g_build_filename (data_dir, "nexaris-keyring", "store.nrk", NULL);
}