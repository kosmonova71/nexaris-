#define G_LOG_DOMAIN "nexaris-keyring"

#include "keyring-store.h"

#include <gio/gio.h>
#include <glib-unix.h>

#include <openssl/bn.h>
#include <openssl/evp.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SERVICE_NAME "org.freedesktop.secrets"
#define SERVICE_PATH "/org/freedesktop/secrets"
#define COLLECTION_PATH_PREFIX "/org/freedesktop/secrets/collection/"
#define ITEM_PATH_PREFIX "/org/freedesktop/secrets/item/"
#define SESSION_PATH_PREFIX "/org/freedesktop/secrets/session/"
#define PROMPT_PATH_PREFIX "/org/freedesktop/secrets/prompt/"
#define ALIAS_PATH_PREFIX "/org/freedesktop/secrets/aliases/"

#define DEFAULT_COLLECTION_ID "default"
#define SESSION_COLLECTION_ID "session"
#define PROMPT_AUTO_COMPLETE_MS 60000

typedef enum {
  OBJ_SERVICE,
  OBJ_COLLECTION,
  OBJ_ITEM,
  OBJ_SESSION,
  OBJ_PROMPT
} ObjectKind;

typedef struct Daemon Daemon;

typedef struct {
  gchar *path;
  gchar *sender;
  gboolean closed;
  gboolean dh2;
  guchar *dh_key;
  gsize dh_key_len;
} SecretSession;

typedef struct {
  Daemon *daemon;
  gchar *path;
  gboolean completed;
  guint timeout_source;
  gboolean result_is_array;
  gchar *result_path;
  GList *result_paths;
} SecretPrompt;

typedef struct {
  ObjectKind kind;
  gpointer obj;
  Daemon *daemon;
  gchar *path;
  guint registration_id;
} DaemonObject;

struct Daemon {
  GDBusConnection *connection;
  KeyringStore *store;
  GHashTable *objects;
  GHashTable *sessions;
  GHashTable *prompts;
  guint name_id;
  GMainLoop *loop;
};

static GDBusNodeInfo *node_info = NULL;
static const GDBusInterfaceInfo *service_iface = NULL;
static const GDBusInterfaceInfo *collection_iface = NULL;
static const GDBusInterfaceInfo *item_iface = NULL;
static const GDBusInterfaceInfo *session_iface = NULL;
static const GDBusInterfaceInfo *prompt_iface = NULL;

static const gchar *interface_xml =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<node>"
    "  <interface name=\"org.freedesktop.Secret.Service\">"
    "    <property name=\"Collections\" type=\"ao\" access=\"read\"/>"
    "    <method name=\"OpenSession\">"
    "      <arg name=\"algorithm\" type=\"s\" direction=\"in\"/>"
    "      <arg name=\"input\" type=\"v\" direction=\"in\"/>"
    "      <arg name=\"output\" type=\"v\" direction=\"out\"/>"
    "      <arg name=\"result\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"CreateCollection\">"
    "      <arg name=\"properties\" type=\"a{sv}\" direction=\"in\"/>"
    "      <arg name=\"alias\" type=\"s\" direction=\"in\"/>"
    "      <arg name=\"collection\" type=\"o\" direction=\"out\"/>"
    "      <arg name=\"prompt\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"SearchItems\">"
    "      <arg name=\"attributes\" type=\"a{ss}\" direction=\"in\"/>"
    "      <arg name=\"unlocked\" type=\"ao\" direction=\"out\"/>"
    "      <arg name=\"locked\" type=\"ao\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"Unlock\">"
    "      <arg name=\"objects\" type=\"ao\" direction=\"in\"/>"
    "      <arg name=\"unlocked\" type=\"ao\" direction=\"out\"/>"
    "      <arg name=\"prompt\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"Lock\">"
    "      <arg name=\"objects\" type=\"ao\" direction=\"in\"/>"
    "      <arg name=\"locked\" type=\"ao\" direction=\"out\"/>"
    "      <arg name=\"Prompt\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"LockService\"/>"
    "    <method name=\"ChangeLock\">"
    "      <arg name=\"collection\" type=\"o\" direction=\"in\"/>"
    "      <arg name=\"prompt\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"GetSecrets\">"
    "      <arg name=\"items\" type=\"ao\" direction=\"in\"/>"
    "      <arg name=\"session\" type=\"o\" direction=\"in\"/>"
    "      <arg name=\"secrets\" type=\"a{o(oayays)}\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"ReadAlias\">"
    "      <arg name=\"name\" type=\"s\" direction=\"in\"/>"
    "      <arg name=\"collection\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"SetAlias\">"
    "      <arg name=\"name\" type=\"s\" direction=\"in\"/>"
    "      <arg name=\"collection\" type=\"o\" direction=\"in\"/>"
    "    </method>"
    "    <signal name=\"CollectionCreated\">"
    "      <arg name=\"collection\" type=\"o\"/>"
    "    </signal>"
    "    <signal name=\"CollectionDeleted\">"
    "      <arg name=\"collection\" type=\"o\"/>"
    "    </signal>"
    "    <signal name=\"CollectionChanged\">"
    "      <arg name=\"collection\" type=\"o\"/>"
    "    </signal>"
    "  </interface>"
    "  <interface name=\"org.freedesktop.Secret.Collection\">"
    "    <property name=\"Items\" type=\"ao\" access=\"read\"/>"
    "    <property name=\"Label\" type=\"s\" access=\"readwrite\"/>"
    "    <property name=\"Locked\" type=\"b\" access=\"read\"/>"
    "    <property name=\"Created\" type=\"t\" access=\"read\"/>"
    "    <property name=\"Modified\" type=\"t\" access=\"read\"/>"
    "    <method name=\"Delete\">"
    "      <arg name=\"prompt\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"SearchItems\">"
    "      <arg name=\"attributes\" type=\"a{ss}\" direction=\"in\"/>"
    "      <arg name=\"results\" type=\"ao\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"CreateItem\">"
    "      <arg name=\"properties\" type=\"a{sv}\" direction=\"in\"/>"
    "      <arg name=\"secret\" type=\"(oayays)\" direction=\"in\"/>"
    "      <arg name=\"replace\" type=\"b\" direction=\"in\"/>"
    "      <arg name=\"item\" type=\"o\" direction=\"out\"/>"
    "      <arg name=\"prompt\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <signal name=\"ItemCreated\">"
    "      <arg name=\"item\" type=\"o\"/>"
    "    </signal>"
    "    <signal name=\"ItemDeleted\">"
    "      <arg name=\"item\" type=\"o\"/>"
    "    </signal>"
    "    <signal name=\"ItemChanged\">"
    "      <arg name=\"item\" type=\"o\"/>"
    "    </signal>"
    "  </interface>"
    "  <interface name=\"org.freedesktop.Secret.Item\">"
    "    <property name=\"Locked\" type=\"b\" access=\"read\"/>"
    "    <property name=\"Attributes\" type=\"a{ss}\" access=\"readwrite\"/>"
    "    <property name=\"Label\" type=\"s\" access=\"readwrite\"/>"
    "    <property name=\"Type\" type=\"s\" access=\"readwrite\"/>"
    "    <property name=\"Created\" type=\"t\" access=\"read\"/>"
    "    <property name=\"Modified\" type=\"t\" access=\"read\"/>"
    "    <method name=\"Delete\">"
    "      <arg name=\"Prompt\" type=\"o\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"GetSecret\">"
    "      <arg name=\"session\" type=\"o\" direction=\"in\"/>"
    "      <arg name=\"secret\" type=\"(oayays)\" direction=\"out\"/>"
    "    </method>"
    "    <method name=\"SetSecret\">"
    "      <arg name=\"secret\" type=\"(oayays)\" direction=\"in\"/>"
    "    </method>"
    "  </interface>"
    "  <interface name=\"org.freedesktop.Secret.Session\">"
    "    <method name=\"Close\"/>"
    "  </interface>"
    "  <interface name=\"org.freedesktop.Secret.Prompt\">"
    "    <method name=\"Prompt\">"
    "      <arg name=\"window_id\" type=\"s\" direction=\"in\"/>"
    "    </method>"
    "    <method name=\"Dismiss\"/>"
    "    <signal name=\"Completed\">"
    "      <arg name=\"dismissed\" type=\"b\"/>"
    "      <arg name=\"result\" type=\"v\"/>"
    "    </signal>"
    "  </interface>"
    "</node>";

static void
method_call (GDBusConnection *connection, const gchar *sender,
             const gchar *object_path, const gchar *interface_name,
             const gchar *method_name, GVariant *parameters,
             GDBusMethodInvocation *invocation, gpointer user_data);

static GVariant *
get_property (GDBusConnection *connection, const gchar *sender,
              const gchar *object_path, const gchar *interface_name,
              const gchar *property_name, GError **error, gpointer user_data);

static gboolean
set_property (GDBusConnection *connection, const gchar *sender,
              const gchar *object_path, const gchar *interface_name,
              const gchar *property_name, GVariant *value, GError **error,
              gpointer user_data);

static const GDBusInterfaceVTable interface_vtable = {
  method_call,
  get_property,
  set_property,
  { 0 }, /* padding */
};

static gchar *
strip_dashes (const gchar *uuid)
{
  gchar *result = g_strdup (uuid);
  gchar *dash;

  while ((dash = strchr (result, '-')) != NULL)
    memmove (dash, dash + 1, strlen (dash));

  return result;
}

static gchar *
new_id (void)
{
  return strip_dashes (g_uuid_string_random ());
}

static gchar *
collection_path (const gchar *id)
{
  return g_strconcat (COLLECTION_PATH_PREFIX, id, NULL);
}

static gchar *
item_path (const gchar *id)
{
  return g_strconcat (ITEM_PATH_PREFIX, id, NULL);
}

static gchar *
session_path (const gchar *id)
{
  return g_strconcat (SESSION_PATH_PREFIX, id, NULL);
}

static gchar *
prompt_path (const gchar *id)
{
  return g_strconcat (PROMPT_PATH_PREFIX, id, NULL);
}

static gchar *
alias_path (const gchar *name)
{
  return g_strconcat (ALIAS_PATH_PREFIX, name, NULL);
}

static gchar *
path_id (const gchar *path, const gchar *prefix)
{
  if (g_str_has_prefix (path, prefix))
    return g_strdup (path + strlen (prefix));

  return NULL;
}

static void
return_error (GDBusMethodInvocation *invocation, const gchar *name,
              const gchar *message)
{
  g_dbus_method_invocation_return_error (invocation,
                                         g_quark_from_static_string (name),
                                         0, "%s", message);
}

typedef struct {
  gchar *session_path;
  const gchar *cipher;
  GVariant *params;
  guchar *body;
  gsize body_len;
  guchar *iv;
  gsize iv_len;
} ParsedSecret;

static void
parsed_secret_free (ParsedSecret *secret)
{
  g_free (secret->session_path);
  secret->session_path = NULL;
  g_variant_unref (secret->params);
  secret->params = NULL;
  g_free (secret->body);
  secret->body = NULL;
  secret->body_len = 0;
  g_free (secret->iv);
  secret->iv = NULL;
  secret->iv_len = 0;
}

static gboolean
bn_from_bytes (const guchar *data, gsize len, BIGNUM **out)
{
  *out = BN_bin2bn (data, len, NULL);
  return *out != NULL;
}

static gboolean
mod_exp_bytes (const guchar *base, gsize base_len,
               const guchar *exp, gsize exp_len,
               const guchar *mod, gsize mod_len,
               guchar *out, gsize *out_len)
{
  BIGNUM *b = NULL, *e = NULL, *m = NULL, *r = NULL;
  gboolean ok = FALSE;

  if (!bn_from_bytes (base, base_len, &b) ||
      !bn_from_bytes (exp, exp_len, &e) ||
      !bn_from_bytes (mod, mod_len, &m))
    goto out;
  r = BN_new ();
  if (r == NULL || !BN_mod_exp (r, b, e, m, NULL))
    goto out;
  {
    int n = BN_num_bytes (r);
    if (*out_len < (gsize) n)
      {
        *out_len = n;
        goto out;
      }
    BN_bn2bin (r, out);
    *out_len = n;
    ok = TRUE;
  }

out:
  BN_free (b);
  BN_free (e);
  BN_free (m);
  BN_free (r);
  return ok;
}

static guchar *
derive_dh_key (const guchar *shared, gsize shared_len, gsize *out_len)
{
  unsigned char digest[EVP_MAX_MD_SIZE];
  unsigned int digest_len = 0;
  guchar *key = NULL;

  if (!EVP_Digest (shared, shared_len, digest, &digest_len, EVP_sha256 (),
                   NULL))
    return NULL;

  *out_len = 16;
  key = g_malloc (16);
  memcpy (key, digest, 16);
  return key;
}

static gboolean
aes_128_cbc (const guchar *key, const guchar *iv,
             const guchar *input, gsize input_len,
             guchar *output, gsize *output_len, gboolean encrypt)
{
  EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new ();
  int outl1 = 0, outl2 = 0;
  gboolean ok = FALSE;

  if (ctx == NULL)
    return FALSE;
  if (!EVP_CipherInit_ex (ctx, EVP_aes_128_cbc (), NULL, key, iv, encrypt))
    goto out;
  EVP_CIPHER_CTX_set_padding (ctx, 0);
  if (!EVP_CipherUpdate (ctx, output, &outl1, input, input_len))
    goto out;
  if (!EVP_CipherFinal_ex (ctx, output + outl1, &outl2))
    goto out;
  *output_len = outl1 + outl2;
  ok = TRUE;

out:
  EVP_CIPHER_CTX_free (ctx);
  return ok;
}

static gboolean
aes_128_cbc_decrypt_pkcs7 (const guchar *key, const guchar *iv,
                           const guchar *input, gsize input_len,
                           guchar **output, gsize *output_len)
{
  guchar *buf = NULL;
  gsize buf_len = 0;
  gsize pad = 0;

  if (input_len == 0 || input_len % 16 != 0)
    return FALSE;
  buf = g_malloc (input_len);
  if (!aes_128_cbc (key, iv, input, input_len, buf, &buf_len, FALSE))
    {
      g_free (buf);
      return FALSE;
    }
  pad = buf[buf_len - 1];
  if (pad < 1 || pad > 16 || pad > buf_len)
    {
      g_free (buf);
      return FALSE;
    }
  for (gsize i = 0; i < pad; i++)
    {
      if (buf[buf_len - 1 - i] != pad)
        {
          g_free (buf);
          return FALSE;
        }
    }
  *output = g_malloc (buf_len - pad ? buf_len - pad : 1);
  if (buf_len - pad > 0)
    memcpy (*output, buf, buf_len - pad);
  *output_len = buf_len - pad;
  g_free (buf);
  return TRUE;
}

static gboolean
aes_128_cbc_encrypt_pkcs7 (const guchar *key, const guchar *iv,
                           const guchar *input, gsize input_len,
                           guchar **output, gsize *output_len)
{
  gsize pad = 16 - (input_len % 16);
  gsize padded_len = input_len + pad;
  guchar *padded = NULL;
  guchar *ct = NULL;
  gsize ct_len = 0;

  padded = g_malloc (padded_len);
  memcpy (padded, input, input_len);
  memset (padded + input_len, pad, pad);

  ct = g_malloc (padded_len);
  if (!aes_128_cbc (key, iv, padded, padded_len, ct, &ct_len, TRUE))
    {
      g_free (padded);
      g_free (ct);
      return FALSE;
    }

  g_free (padded);
  *output = ct;
  *output_len = ct_len;
  return TRUE;
}

static GVariant *
bytes_new (const guchar *data, gsize len)
{
  static const guchar empty_byte = 0;

  if (data == NULL || len == 0)
    {
      data = &empty_byte;
      len = 0;
    }

  return g_variant_new_fixed_array (G_VARIANT_TYPE_BYTE, data, len, 1);
}

static const guchar *
bytes_get (GVariant *value, gsize *len)
{
  return g_variant_get_fixed_array (value, len, 1);
}

static gboolean
parse_secret (GVariant *secret, ParsedSecret *out)
{
  GVariant *children[4];
  const gchar *session;
  const guchar *body_data = NULL;
  const guchar *param_data = NULL;
  gsize body_len = 0, param_len = 0;

  memset (out, 0, sizeof (*out));

  children[0] = g_variant_get_child_value (secret, 0);
  children[1] = g_variant_get_child_value (secret, 1);
  children[2] = g_variant_get_child_value (secret, 2);
  children[3] = g_variant_get_child_value (secret, 3);

  if (children[0] == NULL || children[1] == NULL || children[2] == NULL ||
      children[3] == NULL)
    {
      for (guint i = 0; i < 4; i++)
        g_variant_unref (children[i]);
      return FALSE;
    }

  session = g_variant_get_string (children[0], NULL);
  param_data = bytes_get (children[1], &param_len);
  body_data = bytes_get (children[2], &body_len);

  out->session_path = g_strdup (session);
  out->cipher = NULL;
  out->params = g_variant_new ("a{sv}", NULL);
  out->iv_len = param_len;
  out->iv = g_malloc (param_len ? param_len : 1);
  if (param_len > 0)
    memcpy (out->iv, param_data, param_len);
  out->body_len = body_len;
  out->body = g_malloc (body_len ? body_len : 1);
  if (body_len > 0)
    memcpy (out->body, body_data, body_len);

  g_variant_unref (children[0]);
  g_variant_unref (children[1]);
  g_variant_unref (children[2]);
  g_variant_unref (children[3]);

  return TRUE;
}

static GVariant *
lookup_property (GVariant *properties, const gchar *full,
                 const gchar *short_name)
{
  GVariantIter iter;
  const gchar *key;
  GVariant *value;

  g_variant_iter_init (&iter, properties);
  while (g_variant_iter_next (&iter, "{&sv}", &key, &value))
    {
      if (g_strcmp0 (key, full) == 0 || g_strcmp0 (key, short_name) == 0)
        return value;
      g_variant_unref (value);
    }

  return NULL;
}

static gboolean
attributes_equal (GHashTable *a, GHashTable *b)
{
  if (a == b)
    return TRUE;
  if (a == NULL || b == NULL)
    return FALSE;
  if (g_hash_table_size (a) != g_hash_table_size (b))
    return FALSE;

  GHashTableIter iter;
  gchar *key;
  gchar *value;

  g_hash_table_iter_init (&iter, a);
  while (g_hash_table_iter_next (&iter, (gpointer *) &key,
                                (gpointer *) &value))
    {
      const gchar *other = g_hash_table_lookup (b, key);
      if (other == NULL || g_strcmp0 (other, value) != 0)
        return FALSE;
    }

  return TRUE;
}

static gboolean
attributes_match (StoreItem *item, GVariant *attributes)
{
  GVariantIter iter;
  const gchar *key;
  const gchar *value;

  g_variant_iter_init (&iter, attributes);
  while (g_variant_iter_next (&iter, "{&ss}", &key, &value))
    {
      const gchar *actual = g_hash_table_lookup (item->attributes, key);
      if (actual == NULL || g_strcmp0 (actual, value) != 0)
        return FALSE;
    }

  return TRUE;
}

static GVariant *
attributes_to_variant (GHashTable *attributes)
{
  GVariantBuilder *builder =
      g_variant_builder_new (G_VARIANT_TYPE ("a{ss}"));
  GHashTableIter iter;
  gchar *key;
  gchar *value;

  g_hash_table_iter_init (&iter, attributes);
  while (g_hash_table_iter_next (&iter, (gpointer *) &key,
                                (gpointer *) &value))
    g_variant_builder_add (builder, "{ss}", key, value);

  return g_variant_builder_end (builder);
}

static GVariant *
paths_to_variant (GList *paths)
{
  GVariantBuilder *builder = g_variant_builder_new (G_VARIANT_TYPE ("ao"));
  GList *l;

  for (l = paths; l != NULL; l = l->next)
    g_variant_builder_add (builder, "o", l->data);

  return g_variant_builder_end (builder);
}

static GVariant *
build_secret (const gchar *session_path, SecretSession *session,
              const guchar *plaintext, gsize plaintext_len,
              const gchar *content_type)
{
  GVariantBuilder builder;
  guchar iv[16];
  guchar *ciphertext = NULL;
  gsize ciphertext_len = 0;
  gboolean encrypt = (session != NULL && session->dh2);

  if (encrypt)
    {
      for (gsize i = 0; i < 16; i++)
        iv[i] = (guchar) g_random_int_range (0, 256);
      if (!aes_128_cbc_encrypt_pkcs7 (session->dh_key, iv, plaintext,
                                      plaintext_len, &ciphertext,
                                      &ciphertext_len))
        return NULL;
    }

  g_variant_builder_init (&builder, G_VARIANT_TYPE ("(oayays)"));
  g_variant_builder_add (&builder, "o", session_path);

  if (encrypt)
    {
      g_variant_builder_add_value (&builder, bytes_new (iv, 16));
      g_variant_builder_add_value (&builder,
                                   bytes_new (ciphertext, ciphertext_len));
    }
  else
    {
      g_variant_builder_add_value (&builder, bytes_new (NULL, 0));
      g_variant_builder_add_value (&builder,
                                   bytes_new (plaintext, plaintext_len));
    }

  g_variant_builder_add (&builder, "s",
                         content_type != NULL ? content_type : "text/plain");

  g_free (ciphertext);

  return g_variant_builder_end (&builder);
}

static StoreCollection *
collection_for_item (KeyringStore *store, StoreItem *item)
{
  for (GList *l = store->collections; l != NULL; l = l->next)
    {
      StoreCollection *collection = (StoreCollection *) l->data;
      for (GList *il = collection->items; il != NULL; il = il->next)
        if ((StoreItem *) il->data == item)
          return collection;
    }
  return NULL;
}

static StoreCollection *
collection_for_path (Daemon *daemon, const gchar *path)
{
  gchar *id = path_id (path, COLLECTION_PATH_PREFIX);
  StoreCollection *collection = NULL;

  if (id != NULL)
    {
      collection = keyring_store_get_collection (daemon->store, id);
      g_free (id);
      return collection;
    }

  id = path_id (path, ITEM_PATH_PREFIX);
  if (id != NULL)
    {
      StoreItem *item = keyring_store_get_item (daemon->store, id);
      if (item != NULL)
        collection = collection_for_item (daemon->store, item);
      g_free (id);
    }

  return NULL;
}

static DaemonObject *
register_object (Daemon *daemon, ObjectKind kind, gpointer obj,
                 const gchar *path,
                 const GDBusInterfaceInfo *iface)
{
  DaemonObject *object = g_new0 (DaemonObject, 1);
  GError *error = NULL;

  object->daemon = daemon;
  object->kind = kind;
  object->obj = obj;
  object->path = g_strdup (path);

  object->registration_id =
      g_dbus_connection_register_object (daemon->connection, path,
                                         (GDBusInterfaceInfo *) iface,
                                         &interface_vtable, object, NULL,
                                         &error);

  if (object->registration_id == 0)
    {
      g_warning ("Cannot register %s: %s", path,
                 error != NULL ? error->message : "unknown error");
      g_clear_error (&error);
      g_free (object->path);
      g_free (object);
      return NULL;
    }

  g_hash_table_insert (daemon->objects, g_strdup (path), object);
  return object;
}

static void
unregister_object (Daemon *daemon, DaemonObject *object)
{
  if (object->registration_id != 0)
    g_dbus_connection_unregister_object (daemon->connection,
                                        object->registration_id);
  g_hash_table_remove (daemon->objects, object->path);
  g_free (object->path);
  g_free (object);
}

static void
remove_aliases_for_collection (KeyringStore *store, const gchar *collection_id)
{
  GList *names = g_hash_table_get_keys (store->aliases);
  GList *l;

  for (l = names; l != NULL; l = l->next)
    {
      const gchar *id = g_hash_table_lookup (store->aliases, l->data);
      if (g_strcmp0 (id, collection_id) == 0)
        g_hash_table_remove (store->aliases, l->data);
    }
  g_list_free (names);
}

static void
remove_item (Daemon *daemon, StoreCollection *collection, StoreItem *item)
{
  DaemonObject *object =
      g_hash_table_lookup (daemon->objects, item_path (item->id));
  if (object != NULL)
    unregister_object (daemon, object);
  keyring_store_remove_item (collection, item);
}

static void
remove_collection (Daemon *daemon, StoreCollection *collection)
{
  for (GList *il = collection->items; il != NULL; il = il->next)
    {
      StoreItem *item = (StoreItem *) il->data;
      DaemonObject *object =
          g_hash_table_lookup (daemon->objects, item_path (item->id));
      if (object != NULL)
        unregister_object (daemon, object);
    }

  DaemonObject *object =
      g_hash_table_lookup (daemon->objects, collection_path (collection->id));
  if (object != NULL)
    unregister_object (daemon, object);

  remove_aliases_for_collection (daemon->store, collection->id);
  keyring_store_remove_collection (daemon->store, collection);
}

static void
destroy_session (Daemon *daemon, SecretSession *session)
{
  DaemonObject *object =
      g_hash_table_lookup (daemon->objects, session->path);
  if (object != NULL)
    unregister_object (daemon, object);
  g_hash_table_remove (daemon->sessions, session->path);
  g_free (session->path);
  g_free (session->sender);
  g_free (session->dh_key);
  g_free (session);
}

static void
prompt_complete (Daemon *daemon, SecretPrompt *prompt, gboolean dismissed);

static gboolean
prompt_auto_complete (gpointer data)
{
  SecretPrompt *prompt = (SecretPrompt *) data;

  prompt_complete (prompt->daemon, prompt, FALSE);
  return G_SOURCE_REMOVE;
}

static SecretPrompt *
create_prompt (Daemon *daemon)
{
  SecretPrompt *prompt = g_new0 (SecretPrompt, 1);
  DaemonObject *object;

  prompt->daemon = daemon;
  prompt->path = prompt_path (new_id ());

  object = register_object (daemon, OBJ_PROMPT, prompt, prompt->path,
                            prompt_iface);
  if (object == NULL)
    {
      g_free (prompt->path);
      g_free (prompt);
      return NULL;
    }

  prompt->timeout_source =
      g_timeout_add (PROMPT_AUTO_COMPLETE_MS, prompt_auto_complete, prompt);
  g_hash_table_insert (daemon->prompts, g_strdup (prompt->path), prompt);

  return prompt;
}

static void
prompt_set_result_object (SecretPrompt *prompt, const gchar *path)
{
  prompt->result_is_array = FALSE;
  g_free (prompt->result_path);
  prompt->result_path = g_strdup (path);
  prompt->result_paths = NULL;
}

static void
prompt_set_result_array (SecretPrompt *prompt, GList *paths)
{
  prompt->result_is_array = TRUE;
  g_free (prompt->result_path);
  prompt->result_path = NULL;
  prompt->result_paths = paths;
}

static void
prompt_complete (Daemon *daemon, SecretPrompt *prompt, gboolean dismissed)
{
  GVariant *params;

  if (prompt->completed)
    return;

  prompt->completed = TRUE;

  if (prompt->timeout_source != 0)
    {
      g_source_remove (prompt->timeout_source);
      prompt->timeout_source = 0;
    }

  GVariant *result;
  if (prompt->result_is_array)
    {
      GVariantBuilder *result_builder =
          g_variant_builder_new (G_VARIANT_TYPE ("ao"));
      GList *l;

      for (l = prompt->result_paths; l != NULL; l = l->next)
        g_variant_builder_add (result_builder, "o", l->data);
      result = g_variant_builder_end (result_builder);
      g_variant_builder_unref (result_builder);
    }
  else if (prompt->result_path != NULL)
    result = g_variant_new ("o", prompt->result_path);
  else
    {
      GVariantBuilder *result_builder =
          g_variant_builder_new (G_VARIANT_TYPE ("ao"));
      result = g_variant_builder_end (result_builder);
      g_variant_builder_unref (result_builder);
    }

  params = g_variant_new ("(bv)", dismissed, result);
  g_dbus_connection_emit_signal (daemon->connection, NULL, prompt->path,
                                 "org.freedesktop.Secret.Prompt", "Completed",
                                 params, NULL);

  g_free (prompt->result_path);
  g_list_free (prompt->result_paths);
  prompt->result_path = NULL;
  prompt->result_paths = NULL;

  DaemonObject *object =
      g_hash_table_lookup (daemon->objects, prompt->path);
  if (object != NULL)
    unregister_object (daemon, object);
  g_hash_table_remove (daemon->prompts, prompt->path);
  g_free (prompt->path);
  g_free (prompt);
}

static SecretSession *
create_session (Daemon *daemon, const gchar *sender)
{
  SecretSession *session = g_new0 (SecretSession, 1);
  DaemonObject *object;

  session->path = session_path (new_id ());
  session->sender = g_strdup (sender);

  object = register_object (daemon, OBJ_SESSION, session, session->path,
                           session_iface);
  if (object == NULL)
    {
      g_free (session->path);
      g_free (session->sender);
      g_free (session);
      return NULL;
    }

  g_hash_table_insert (daemon->sessions, g_strdup (session->path), session);
  return session;
}

static SecretSession *
get_session (Daemon *daemon, const gchar *path, const gchar *sender,
             GDBusMethodInvocation *invocation)
{
  SecretSession *session = g_hash_table_lookup (daemon->sessions, path);

  if (session == NULL || session->closed ||
      g_strcmp0 (session->sender, sender) != 0)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Invalid secret session");
      return NULL;
    }

  return session;
}

static gboolean
validate_secret (Daemon *daemon, GVariant *secret, const gchar *sender,
                 GDBusMethodInvocation *invocation, ParsedSecret *out)
{
  SecretSession *session;
  gboolean is_dh2;

  if (!parse_secret (secret, out))
    {
      return_error (invocation, "org.freedesktop.Secret.Error.InvalidArguments",
                    "Malformed secret");
      return FALSE;
    }

  session = get_session (daemon, out->session_path, sender, invocation);
  if (session == NULL)
    {
      parsed_secret_free (out);
      return FALSE;
    }

  is_dh2 = session->dh2;
  if (is_dh2)
    {
      const guchar *iv_data = out->iv;
      gsize iv_len = out->iv_len;

      if (iv_data == NULL || iv_len != 16)
        {
          parsed_secret_free (out);
          return_error (invocation, "org.freedesktop.Secret.Error.InvalidArguments",
                        "Malformed dh-2 secret");
          return FALSE;
        }

      guchar *plain = NULL;
      gsize plain_len = 0;

      if (!aes_128_cbc_decrypt_pkcs7 (session->dh_key, iv_data, out->body,
                                      out->body_len, &plain, &plain_len))
        {
          parsed_secret_free (out);
          return_error (invocation, "org.freedesktop.Secret.Error.InvalidArguments",
                        "Cannot decrypt dh-2 secret");
          return FALSE;
        }

      g_free (out->body);
      out->body = plain ? plain : g_malloc (1);
      out->body_len = plain_len;
    }

  return TRUE;
}

static void
emit_item_changed (Daemon *daemon, StoreCollection *collection,
                   StoreItem *item)
{
  g_dbus_connection_emit_signal (
      daemon->connection, NULL, collection_path (collection->id),
      "org.freedesktop.Secret.Collection", "ItemChanged",
      g_variant_new ("(o)", item_path (item->id)), NULL);
}

static void
emit_item_created (Daemon *daemon, StoreCollection *collection,
                   StoreItem *item)
{
  g_dbus_connection_emit_signal (
      daemon->connection, NULL, collection_path (collection->id),
      "org.freedesktop.Secret.Collection", "ItemCreated",
      g_variant_new ("(o)", item_path (item->id)), NULL);
}

static void
emit_item_deleted (Daemon *daemon, StoreCollection *collection,
                   const gchar *item_path_)
{
  g_dbus_connection_emit_signal (
      daemon->connection, NULL, collection_path (collection->id),
      "org.freedesktop.Secret.Collection", "ItemDeleted",
      g_variant_new ("(o)", item_path_), NULL);
}

static void
emit_collection_changed (Daemon *daemon, const gchar *collection_path_)
{
  g_dbus_connection_emit_signal (
      daemon->connection, NULL, SERVICE_PATH, "org.freedesktop.Secret.Service",
      "CollectionChanged", g_variant_new ("(o)", collection_path_), NULL);
}

static void
emit_collection_created (Daemon *daemon, const gchar *collection_path_)
{
  g_dbus_connection_emit_signal (
      daemon->connection, NULL, SERVICE_PATH, "org.freedesktop.Secret.Service",
      "CollectionCreated", g_variant_new ("(o)", collection_path_), NULL);
}

static void
emit_collection_deleted (Daemon *daemon, const gchar *collection_path_)
{
  g_dbus_connection_emit_signal (
      daemon->connection, NULL, SERVICE_PATH, "org.freedesktop.Secret.Service",
      "CollectionDeleted", g_variant_new ("(o)", collection_path_), NULL);
}

static GVariant *
collection_items_variant (StoreCollection *collection)
{
  GList *paths = NULL;
  GList *l;

  for (l = collection->items; l != NULL; l = l->next)
    paths = g_list_append (paths, item_path (((StoreItem *) l->data)->id));

  GVariant *result = paths_to_variant (paths);
  g_list_free_full (paths, g_free);
  return result;
}

static GVariant *
collection_properties (StoreCollection *collection, const gchar *property)
{
  if (g_strcmp0 (property, "Items") == 0)
    return collection_items_variant (collection);

  if (g_strcmp0 (property, "Label") == 0)
    return g_variant_new ("s", collection->label);

  if (g_strcmp0 (property, "Locked") == 0)
    return g_variant_new ("b", collection->locked);

  if (g_strcmp0 (property, "Created") == 0)
    return g_variant_new ("t", collection->created);

  if (g_strcmp0 (property, "Modified") == 0)
    return g_variant_new ("t", collection->modified);

  return NULL;
}

static GVariant *
item_properties (KeyringStore *store, StoreItem *item, const gchar *property)
{
  StoreCollection *collection = collection_for_item (store, item);

  if (g_strcmp0 (property, "Locked") == 0)
    return g_variant_new ("b", collection != NULL && collection->locked);

  if (g_strcmp0 (property, "Attributes") == 0)
    return attributes_to_variant (item->attributes);

  if (g_strcmp0 (property, "Label") == 0)
    return g_variant_new ("s", item->label);

  if (g_strcmp0 (property, "Type") == 0)
    return g_variant_new ("s", item->type);

  if (g_strcmp0 (property, "Created") == 0)
    return g_variant_new ("t", item->created);

  if (g_strcmp0 (property, "Modified") == 0)
    return g_variant_new ("t", item->modified);

  return NULL;
}

static GVariant *
get_property (GDBusConnection *connection, const gchar *sender,
              const gchar *object_path, const gchar *interface_name,
              const gchar *property_name, GError **error, gpointer user_data)
{
  DaemonObject *object = (DaemonObject *) user_data;
  Daemon *daemon = object->daemon;
  GVariant *value = NULL;
  (void) connection;
  (void) sender;
  (void) object_path;
  (void) interface_name;

  switch (object->kind)
    {
    case OBJ_SERVICE:
      if (g_strcmp0 (property_name, "Collections") == 0)
        {
          GList *paths = NULL;
          for (GList *l = daemon->store->collections; l != NULL; l = l->next)
            paths = g_list_append (paths, collection_path (((StoreCollection *) l->data)->id));
          value = paths_to_variant (paths);
          g_list_free_full (paths, g_free);
        }
      break;

    case OBJ_COLLECTION:
      value = collection_properties (object->obj, property_name);
      break;

    case OBJ_ITEM:
      value = item_properties (daemon->store, object->obj, property_name);
      break;

    default:
      break;
    }

  if (value == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                   "Unknown property %s", property_name);
      return NULL;
    }

  return value;
}

static gboolean
set_property (GDBusConnection *connection, const gchar *sender,
              const gchar *object_path, const gchar *interface_name,
              const gchar *property_name, GVariant *value, GError **error,
              gpointer user_data)
{
  DaemonObject *object = (DaemonObject *) user_data;
  Daemon *daemon = object->daemon;
  (void) connection;
  (void) sender;
  (void) object_path;
  (void) interface_name;

  switch (object->kind)
    {
    case OBJ_COLLECTION:
      if (g_strcmp0 (property_name, "Label") == 0)
        {
          StoreCollection *collection = object->obj;
          const gchar *label = g_variant_get_string (value, NULL);
          if (g_strcmp0 (collection->label, label) != 0)
            {
              g_free (collection->label);
              collection->label = g_strdup (label);
              collection->modified = g_get_real_time ();
              if (!keyring_store_save (daemon->store, error))
                return FALSE;
              emit_collection_changed (daemon, collection_path (collection->id));
            }
          return TRUE;
        }
      break;

    case OBJ_ITEM:
      {
        StoreItem *item = object->obj;
        StoreCollection *collection =
            collection_for_item (daemon->store, item);

        if (collection == NULL)
          return FALSE;

        if (g_strcmp0 (property_name, "Label") == 0 ||
            g_strcmp0 (property_name, "Type") == 0)
          {
            if (g_strcmp0 (property_name, "Label") == 0)
              {
                const gchar *label = g_variant_get_string (value, NULL);
                g_free (item->label);
                item->label = g_strdup (label);
              }
            else
              {
                const gchar *type = g_variant_get_string (value, NULL);
                g_free (item->type);
                item->type = g_strdup (type);
              }
            item->modified = g_get_real_time ();
            if (!keyring_store_save (daemon->store, error))
              return FALSE;
            emit_item_changed (daemon, collection, item);
            return TRUE;
          }

        if (g_strcmp0 (property_name, "Attributes") == 0)
          {
            GHashTable *attributes =
                g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
            GVariantIter iter;
            const gchar *key;
            const gchar *val;

            g_variant_iter_init (&iter, value);
            while (g_variant_iter_next (&iter, "{&ss}", &key, &val))
              g_hash_table_insert (attributes, g_strdup (key), g_strdup (val));

            g_hash_table_unref (item->attributes);
            item->attributes = attributes;
            item->modified = g_get_real_time ();
            if (!keyring_store_save (daemon->store, error))
              return FALSE;
            emit_item_changed (daemon, collection, item);
            return TRUE;
          }
      }
      break;

    default:
      break;
    }

  g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
               "Property %s is not writable", property_name);
  return FALSE;
}

static void
handle_open_session (Daemon *daemon, GVariant *parameters,
                     GDBusMethodInvocation *invocation, const gchar *sender)
{
  const gchar *algorithm;
  GVariant *input;
  GVariant *output = NULL;
  SecretSession *session;

  g_variant_get (parameters, "(&sv)", &algorithm, &input);

  if (g_strcmp0 (algorithm, "plain") != 0 &&
      g_strcmp0 (algorithm, "dh-2") != 0)
    {
      return_error (invocation,
                    "org.freedesktop.Secret.Error.InvalidArguments",
                    "Unsupported session algorithm");
      return;
    }

  session = create_session (daemon, sender);
  if (session == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot create session");
      return;
    }

  if (g_strcmp0 (algorithm, "dh-2") == 0)
    {
      GVariantIter iter;
      const gchar *key;
      GVariant *value;
      GVariant *p = NULL, *g = NULL, *y = NULL;
      guchar *server_y = NULL;
      gsize server_y_len = 0;
      guchar *client_x = NULL;
      gsize client_x_len = 0;
      guchar *shared = NULL;
      gsize shared_len = 0;
      guchar *work_buf = NULL;
      gsize work_len = 0;
      GVariant *dh_params = input;
      gboolean dh_params_owned = FALSE;

      if (g_variant_is_of_type (input, G_VARIANT_TYPE_VARIANT))
        {
          g_variant_get (input, "v", &dh_params);
          dh_params_owned = TRUE;
        }

      g_variant_iter_init (&iter, dh_params);
      while (g_variant_iter_next (&iter, "{&sv}", &key, &value))
        {
          if (g_strcmp0 (key, "p") == 0)
            p = value;
          else if (g_strcmp0 (key, "g") == 0)
            g = value;
          else if (g_strcmp0 (key, "y") == 0)
            y = value;
          else
            g_variant_unref (value);
        }

      if (p == NULL || g == NULL || y == NULL)
        {
          if (p != NULL)
            g_variant_unref (p);
          if (g != NULL)
            g_variant_unref (g);
          if (y != NULL)
            g_variant_unref (y);
          if (dh_params_owned)
            g_variant_unref (dh_params);
          return_error (invocation,
                        "org.freedesktop.Secret.Error.InvalidArguments",
                        "dh-2 parameters missing");
          return;
        }

      client_x_len = g_variant_get_size (p);
      client_x = g_malloc (client_x_len ? client_x_len : 1);
      for (gsize i = 0; i < client_x_len; i++)
        client_x[i] = (guchar) g_random_int_range (0, 256);

      {
        const guchar *p_data, *g_data, *y_data, *x_data;
        gsize p_len, g_len, y_len;
        p_data = g_variant_get_fixed_array (p, &p_len, 1);
        g_data = g_variant_get_fixed_array (g, &g_len, 1);
        y_data = g_variant_get_fixed_array (y, &y_len, 1);
        x_data = client_x;

        work_len = p_len;
        work_buf = g_malloc (work_len ? work_len : 1);
        if (!mod_exp_bytes (g_data, g_len, x_data, client_x_len,
                            p_data, p_len, work_buf, &work_len))
          {
            g_free (work_buf);
            g_free (client_x);
            g_variant_unref (p);
            g_variant_unref (g);
            g_variant_unref (y);
            if (dh_params_owned)
              g_variant_unref (dh_params);
            return_error (invocation,
                          "org.freedesktop.Secret.Error.InvalidArguments",
                          "dh-2 key generation failed");
            return;
          }
        server_y = work_buf;
        server_y_len = work_len;

        work_len = p_len;
        g_free (work_buf);
        work_buf = g_malloc (work_len ? work_len : 1);
        if (!mod_exp_bytes (y_data, y_len, x_data, client_x_len,
                            p_data, p_len, work_buf, &work_len))
          {
            g_free (work_buf);
            g_free (client_x);
            g_variant_unref (p);
            g_variant_unref (g);
            g_variant_unref (y);
            if (dh_params_owned)
              g_variant_unref (dh_params);
            return_error (invocation,
                          "org.freedesktop.Secret.Error.InvalidArguments",
                          "dh-2 shared secret failed");
            return;
          }
        shared = work_buf;
        shared_len = work_len;
      }

      session->dh2 = TRUE;
      session->dh_key = derive_dh_key (shared, shared_len, &session->dh_key_len);

      {
        GVariantBuilder builder;
        GVariant *y_value = bytes_new (server_y, server_y_len);
        g_variant_builder_init (&builder, G_VARIANT_TYPE ("a{sv}"));
        g_variant_builder_add (&builder, "{sv}", "y", y_value);
        output = g_variant_builder_end (&builder);
      }

      g_free (work_buf);
      g_free (client_x);
      g_variant_unref (p);
      g_variant_unref (g);
      g_variant_unref (y);
      if (dh_params_owned)
        g_variant_unref (dh_params);
    }
  else
    {
      output = g_variant_new ("a{sv}", NULL);
    }

  g_debug ("OpenSession returning variant");
  g_dbus_method_invocation_return_value (
      invocation, g_variant_new ("(vo)", output, session->path));
  g_debug ("OpenSession returned");
}

static void
handle_create_collection (Daemon *daemon, GVariant *parameters,
                         GDBusMethodInvocation *invocation)
{
  GVariant *properties;
  const gchar *alias;
  GVariant *label_value;
  GVariant *locked_value;
  gchar *label = NULL;
  gboolean locked = FALSE;
  StoreCollection *collection;
  gchar *collection_path_;
  SecretPrompt *prompt;

  g_variant_get (parameters, "(@a{sv}&s)", &properties, &alias);

  label_value = lookup_property (properties,
                                 "org.freedesktop.Secret.Collection.Label",
                                 "Label");
  if (label_value != NULL)
    label = g_variant_dup_string (label_value, NULL);

  locked_value = lookup_property (properties,
                                  "org.freedesktop.Secret.Collection.Locked",
                                  "Locked");
  if (locked_value != NULL)
    locked = g_variant_get_boolean (locked_value);

  if (label_value != NULL)
    g_variant_unref (label_value);
  if (locked_value != NULL)
    g_variant_unref (locked_value);
  g_variant_unref (properties);

  if (alias != NULL && alias[0] != '\0' &&
      g_hash_table_contains (daemon->store->aliases, alias))
    {
      StoreCollection *existing =
          keyring_store_get_collection (daemon->store,
                                        g_hash_table_lookup (daemon->store->aliases,
                                                             alias));

      if (existing == NULL)
        {
          g_free (label);
          return_error (invocation,
                        "org.freedesktop.Secret.Error.AlreadyExists",
                        "Alias already in use");
          return;
        }

      collection_path_ = g_strdup (collection_path (existing->id));

      prompt = create_prompt (daemon);
      if (prompt == NULL)
        {
          g_free (label);
          g_free (collection_path_);
          return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                        "Cannot create prompt");
          return;
        }

      prompt_set_result_object (prompt, collection_path_);

      g_dbus_method_invocation_return_value (
          invocation, g_variant_new ("(oo)", collection_path_, prompt->path));
      g_free (collection_path_);
      g_free (label);
      return;
    }

  if (label == NULL)
    label = g_strdup ((alias != NULL && alias[0] != '\0') ? alias : "Collection");

  collection = keyring_store_create_collection (daemon->store, new_id (), label,
                                                TRUE, locked);
  g_free (label);
  collection_path_ = collection_path (collection->id);

  if (alias != NULL && alias[0] != '\0')
    g_hash_table_insert (daemon->store->aliases, g_strdup (alias),
                         g_strdup (collection->id));

  if (register_object (daemon, OBJ_COLLECTION, collection, collection_path_,
                      collection_iface) == NULL)
    {
      g_free (collection_path_);
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot register collection");
      return;
    }

  emit_collection_created (daemon, collection_path_);
  if (!keyring_store_save (daemon->store, NULL))
    {
      g_free (collection_path_);
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot persist keyring");
      return;
    }

  prompt = create_prompt (daemon);
  if (prompt == NULL)
    {
      g_free (collection_path_);
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot create prompt");
      return;
    }
  prompt_set_result_object (prompt, collection_path_);
  g_dbus_method_invocation_return_value (
      invocation, g_variant_new ("(oo)", collection_path_, prompt->path));
  g_free (collection_path_);
}

static void
append_matches (StoreCollection *collection, GVariant *attributes,
                GList **unlocked, GList **locked)
{
  for (GList *l = collection->items; l != NULL; l = l->next)
    {
      StoreItem *item = (StoreItem *) l->data;
      if (!attributes_match (item, attributes))
        continue;
      if (collection->locked)
        *locked = g_list_append (*locked, item_path (item->id));
      else
        *unlocked = g_list_append (*unlocked, item_path (item->id));
    }
}

static void
reply_search (GDBusMethodInvocation *invocation, GList *unlocked,
              GList *locked)
{
  GVariantBuilder *unlocked_builder =
      g_variant_builder_new (G_VARIANT_TYPE ("ao"));
  GVariantBuilder *locked_builder = g_variant_builder_new (G_VARIANT_TYPE ("ao"));
  GList *l;

  for (l = unlocked; l != NULL; l = l->next)
    g_variant_builder_add (unlocked_builder, "o", l->data);
  for (l = locked; l != NULL; l = l->next)
    g_variant_builder_add (locked_builder, "o", l->data);

  g_dbus_method_invocation_return_value (
      invocation,
      g_variant_new ("(aoao)", unlocked_builder, locked_builder));

  g_variant_builder_unref (unlocked_builder);
  g_variant_builder_unref (locked_builder);
  g_list_free_full (unlocked, g_free);
  g_list_free_full (locked, g_free);
}

static void
handle_service_search_items (Daemon *daemon, GVariant *parameters,
                             GDBusMethodInvocation *invocation)
{
  GVariant *attributes;
  GList *unlocked = NULL;
  GList *locked = NULL;
  GList *l;

  g_variant_get (parameters, "(@a{ss})", &attributes);

  for (l = daemon->store->collections; l != NULL; l = l->next)
    append_matches ((StoreCollection *) l->data, attributes, &unlocked,
                   &locked);

  g_variant_unref (attributes);
  reply_search (invocation, unlocked, locked);
}

static void
handle_collection_search_items (Daemon *daemon, DaemonObject *object,
                                GVariant *parameters,
                                GDBusMethodInvocation *invocation)
{
  GVariant *attributes;
  GList *unlocked = NULL;
  GList *locked = NULL;

  (void) daemon;

  g_variant_get (parameters, "(@a{ss})", &attributes);
  append_matches (object->obj, attributes, &unlocked, &locked);
  g_variant_unref (attributes);

  GVariantBuilder *builder = g_variant_builder_new (G_VARIANT_TYPE ("ao"));
  GList *l;
  for (l = unlocked; l != NULL; l = l->next)
    g_variant_builder_add (builder, "o", l->data);
  g_dbus_method_invocation_return_value (
      invocation, g_variant_new ("(ao)", builder));
  g_variant_builder_unref (builder);

  g_list_free_full (unlocked, g_free);
  g_list_free_full (locked, g_free);
}

static void
handle_unlock_lock (Daemon *daemon, GVariant *parameters,
                    GDBusMethodInvocation *invocation, gboolean unlock)
{
  GVariant *objects;
  GVariantIter iter;
  const gchar *path;
  GList *result = NULL;
  SecretPrompt *prompt;

  g_variant_get (parameters, "(@ao)", &objects);

  g_variant_iter_init (&iter, objects);
  while (g_variant_iter_next (&iter, "&o", &path))
    {
      StoreCollection *collection = collection_for_path (daemon, path);
      if (collection == NULL)
        {
          return_error (invocation,
                        "org.freedesktop.Secret.Error.NoSuchObject",
                        "Object does not exist");
          g_list_free_full (result, g_free);
          g_variant_unref (objects);
          return;
        }
      collection->locked = !unlock;
      result = g_list_append (result, g_strdup (path));
    }

  prompt = create_prompt (daemon);
  if (prompt == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot create prompt");
      g_list_free_full (result, g_free);
      g_variant_unref (objects);
      return;
    }

  if (!keyring_store_save (daemon->store, NULL))
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot persist keyring");
      g_list_free_full (result, g_free);
      g_variant_unref (objects);
      return;
    }

  prompt_set_result_array (prompt, result);

  GVariantBuilder *unlocked_builder =
      g_variant_builder_new (G_VARIANT_TYPE ("ao"));
  GList *l;

  for (l = result; l != NULL; l = l->next)
    g_variant_builder_add (unlocked_builder, "o", l->data);

  g_dbus_method_invocation_return_value (
      invocation,
      g_variant_new ("(aoo)", unlocked_builder, prompt->path));

  g_variant_builder_unref (unlocked_builder);
  g_variant_unref (objects);
}

static void
handle_lock_service (Daemon *daemon, GDBusMethodInvocation *invocation)
{
  for (GList *l = daemon->store->collections; l != NULL; l = l->next)
    ((StoreCollection *) l->data)->locked = TRUE;

  if (!keyring_store_save (daemon->store, NULL))
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot persist keyring");
      return;
    }

  g_dbus_method_invocation_return_value (invocation, g_variant_new ("()"));
}

static void
handle_service_change_lock (Daemon *daemon, GVariant *parameters,
                            GDBusMethodInvocation *invocation)
{
  const gchar *collection_path;
  StoreCollection *collection;

  g_variant_get (parameters, "(&o)", &collection_path);
  collection = collection_for_path (daemon, collection_path);
  if (collection == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Collection does not exist");
      return;
    }

  collection->locked = !collection->locked;

  if (!keyring_store_save (daemon->store, NULL))
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot persist keyring");
      return;
    }

  g_dbus_method_invocation_return_value (invocation, g_variant_new ("(o)", "/"));
}

static void
handle_get_secrets (Daemon *daemon, GVariant *parameters,
                    GDBusMethodInvocation *invocation,
                    const gchar *sender)
{
  GVariant *items;
  const gchar *session_path;
  GVariantIter iter;
  const gchar *item_path_;
  GVariantBuilder dict;
  SecretSession *session;

  g_variant_get (parameters, "(@ao&o)", &items, &session_path);

  g_debug ("GetSecrets items=%p session=%s", (void *) items, session_path);

  session = g_hash_table_lookup (daemon->sessions, session_path);
  if (session == NULL || session->closed ||
      g_strcmp0 (session->sender, sender) != 0)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Invalid secret session");
      g_variant_unref (items);
      return;
    }

  g_variant_builder_init (&dict, G_VARIANT_TYPE ("a{o(oayays)}"));

  g_variant_iter_init (&iter, items);
  while (g_variant_iter_next (&iter, "&o", &item_path_))
    {
      gchar *id = path_id (item_path_, ITEM_PATH_PREFIX);
      StoreItem *item = NULL;

      if (id != NULL)
        {
          item = keyring_store_get_item (daemon->store, id);
          g_free (id);
        }

      if (item == NULL)
        continue;

      StoreCollection *collection = collection_for_item (daemon->store, item);
      if (collection == NULL || collection->locked)
        continue;

      GVariant *secret =
          build_secret (session_path, session, item->secret, item->secret_len,
                  item->type);
      if (secret == NULL)
        continue;

      {
        GVariantBuilder entry;
        g_variant_builder_init (&entry, G_VARIANT_TYPE ("{o(oayays)}"));
        g_variant_builder_add (&entry, "o", item_path_);
        g_variant_builder_add_value (&entry, secret);
        g_variant_builder_add_value (&dict, g_variant_builder_end (&entry));
      }
    }

  g_dbus_method_invocation_return_value (
      invocation, g_variant_new ("(a{o(oayays)})", &dict));

  g_variant_unref (items);
}

static void
handle_read_alias (Daemon *daemon, const gchar *name,
                   GDBusMethodInvocation *invocation)
{
  const gchar *id = g_hash_table_lookup (daemon->store->aliases, name);

  if (id == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Alias does not exist");
      return;
    }

  g_dbus_method_invocation_return_value (
      invocation, g_variant_new ("(o)", collection_path (id)));
}

static void
register_alias_path (Daemon *daemon, const gchar *name,
                     StoreCollection *collection);

static void
handle_set_alias (Daemon *daemon, const gchar *name, const gchar *path,
                  GDBusMethodInvocation *invocation)
{
  gchar *id = path_id (path, COLLECTION_PATH_PREFIX);
  StoreCollection *collection;

  if (id == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Not a collection");
      return;
    }

  collection = keyring_store_get_collection (daemon->store, id);
  g_free (id);

  if (collection == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Collection does not exist");
      return;
    }

  g_hash_table_insert (daemon->store->aliases, g_strdup (name),
                       g_strdup (collection->id));
  register_alias_path (daemon, name, collection);
  g_dbus_method_invocation_return_value (invocation, g_variant_new ("()"));
}

static void
handle_collection_delete (Daemon *daemon, DaemonObject *object,
                          GDBusMethodInvocation *invocation)
{
  StoreCollection *collection = object->obj;
  SecretPrompt *prompt;
  gchar *path;

  prompt = create_prompt (daemon);
  if (prompt == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot create prompt");
      return;
    }

  path = collection_path (collection->id);
  remove_collection (daemon, collection);
  emit_collection_deleted (daemon, path);
  g_free (path);

  if (!keyring_store_save (daemon->store, NULL))
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot persist keyring");
      return;
    }

  g_dbus_method_invocation_return_value (
      invocation, g_variant_new ("(o)", prompt->path));
}

static void
handle_item_delete (Daemon *daemon, DaemonObject *object,
                    GDBusMethodInvocation *invocation)
{
  StoreItem *item = object->obj;
  StoreCollection *collection = collection_for_item (daemon->store, item);
  SecretPrompt *prompt;
  gchar *path;

  if (collection == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Item has no collection");
      return;
    }

  prompt = create_prompt (daemon);
  if (prompt == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot create prompt");
      return;
    }

  path = item_path (item->id);
  remove_item (daemon, collection, item);
  emit_item_deleted (daemon, collection, path);
  g_free (path);

  if (!keyring_store_save (daemon->store, NULL))
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot persist keyring");
      return;
    }

  g_dbus_method_invocation_return_value (
      invocation, g_variant_new ("(o)", prompt->path));
}

static void
handle_collection_create_item (Daemon *daemon, DaemonObject *object,
                               GVariant *parameters,
                               GDBusMethodInvocation *invocation,
                               const gchar *sender)
{
  GVariant *properties;
  GVariant *secret_struct;
  gboolean replace;
  GVariant *label_value;
  GVariant *attributes_value;
  GVariant *type_value;
  gchar *label = NULL;
  gchar *type;
  GHashTable *attributes;
  ParsedSecret secret;
  StoreItem *existing = NULL;
  StoreItem *item;
  SecretPrompt *prompt;
  gchar *item_path_;

  GVariant *c0 = g_variant_get_child_value (parameters, 0);
  GVariant *c1 = g_variant_get_child_value (parameters, 1);
  GVariant *c2 = g_variant_get_child_value (parameters, 2);
  g_variant_get (c2, "b", &replace);
  g_variant_unref (c2);
  properties = c0;
  secret_struct = c1;

  label_value = lookup_property (properties,
                                 "org.freedesktop.Secret.Item.Label",
                                 "Label");
  if (label_value != NULL)
    label = g_variant_dup_string (label_value, NULL);

  attributes_value = lookup_property (properties,
                                      "org.freedesktop.Secret.Item.Attributes",
                                      "Attributes");
  type_value = lookup_property (properties, "org.freedesktop.Secret.Item.Type",
                               "Type");
  if (type_value != NULL)
    type = g_variant_dup_string (type_value, NULL);
  else
    type = g_strdup ("text/plain");

  if (label_value != NULL)
    g_variant_unref (label_value);
  if (type_value != NULL)
    g_variant_unref (type_value);

  attributes =
      g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
  if (attributes_value != NULL)
    {
      GVariantIter iter;
      const gchar *key;
      const gchar *value;

      g_variant_iter_init (&iter, attributes_value);
      while (g_variant_iter_next (&iter, "{&ss}", &key, &value))
        g_hash_table_insert (attributes, g_strdup (key), g_strdup (value));

      g_variant_unref (attributes_value);
    }

  if (!validate_secret (daemon, secret_struct, sender, invocation,
                        &secret))
    {
      g_hash_table_unref (attributes);
      g_variant_unref (properties);
      g_variant_unref (secret_struct);
      g_free (label);
      g_free (type);
      return;
    }

  if (replace)
    {
      for (GList *l = ((StoreCollection *) object->obj)->items; l != NULL; l = l->next)
        {
          StoreItem *candidate = (StoreItem *) l->data;
          if (attributes_equal (candidate->attributes, attributes))
            {
              existing = candidate;
              break;
            }
        }
    }

  if (existing != NULL)
    {
      GHashTable *old_attributes = existing->attributes;
      existing->attributes = attributes;
      attributes = old_attributes;

      g_free (existing->secret);
      existing->secret = g_malloc (secret.body_len ? secret.body_len : 1);
      if (secret.body_len > 0)
        memcpy (existing->secret, secret.body, secret.body_len);
      existing->secret_len = secret.body_len;
      existing->modified = g_get_real_time ();
      if (label != NULL)
        {
          g_free (existing->label);
          existing->label = g_strdup (label);
        }
      if (type != NULL)
        {
          g_free (existing->type);
          existing->type = g_strdup (type);
        }
      item = existing;
      item_path_ = item_path (item->id);
      emit_item_changed (daemon, object->obj, item);
    }
  else
    {
      item = keyring_store_create_item (daemon->store, object->obj,
                                        new_id (), label != NULL ? label : "",
                                        type, attributes, secret.body,
                                        secret.body_len);
      item_path_ = item_path (item->id);
      if (register_object (daemon, OBJ_ITEM, item, item_path_, item_iface) ==
          NULL)
        {
          g_free (item_path_);
          g_hash_table_unref (attributes);
          g_free (label);
          g_free (type);
          return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                        "Cannot register item");
          g_variant_unref (properties);
          g_variant_unref (secret_struct);
          parsed_secret_free (&secret);
          return;
        }
      emit_item_created (daemon, object->obj, item);
    }

  if (!keyring_store_save (daemon->store, NULL))
    {
      g_free (item_path_);
      g_hash_table_unref (attributes);
      g_free (label);
      g_free (type);
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot persist keyring");
      g_variant_unref (properties);
      g_variant_unref (secret_struct);
      parsed_secret_free (&secret);
      return;
    }

  if (!((StoreCollection *) object->obj)->locked)
    {
      g_dbus_method_invocation_return_value (
          invocation, g_variant_new ("(oo)", item_path_, "/"));
      g_free (item_path_);
      g_hash_table_unref (attributes);
      g_free (label);
      g_free (type);
      g_variant_unref (properties);
      g_variant_unref (secret_struct);
      parsed_secret_free (&secret);
      return;
    }

  prompt = create_prompt (daemon);
  if (prompt == NULL)
    {
      g_free (item_path_);
      g_hash_table_unref (attributes);
      g_free (label);
      g_free (type);
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot create prompt");
      g_variant_unref (properties);
      g_variant_unref (secret_struct);
      parsed_secret_free (&secret);
      return;
    }

  prompt_set_result_object (prompt, item_path_);
  g_dbus_method_invocation_return_value (
      invocation,
      g_variant_new ("(oo)", item_path_, prompt->path));

  g_free (item_path_);
  g_hash_table_unref (attributes);
  g_free (label);
  g_free (type);
  g_variant_unref (properties);
  g_variant_unref (secret_struct);
  parsed_secret_free (&secret);
}

static void
handle_item_get_secret (Daemon *daemon, DaemonObject *object,
                        GVariant *parameters,
                        GDBusMethodInvocation *invocation,
                        const gchar *sender)
{
  const gchar *session_path;
  SecretSession *session;
  StoreCollection *collection;
  StoreItem *item = (StoreItem *) object->obj;

  g_variant_get (parameters, "(&o)", &session_path);

  session = get_session (daemon, session_path, sender, invocation);
  if (session == NULL)
    return;

  collection = collection_for_item (daemon->store, object->obj);
  if (collection == NULL)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Item has no collection");
      return;
    }

  if (collection->locked)
    {
      return_error (invocation, "org.freedesktop.Secret.Error.Deny",
                    "Item is locked");
      return;
    }

  {
    GVariant *value = build_secret (session_path, session, item->secret,
                                    item->secret_len, item->type);

    if (value == NULL)
      {
        return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                      "Cannot encode secret");
        return;
      }

    g_dbus_method_invocation_return_value (
        invocation, g_variant_new ("(@(oayays))", value));
  }
}

static void
handle_item_set_secret (Daemon *daemon, DaemonObject *object,
                        GVariant *parameters,
                        GDBusMethodInvocation *invocation,
                        const gchar *sender)
{
  GVariant *secret_struct;
  ParsedSecret secret;
  StoreCollection *collection;
  StoreItem *item = (StoreItem *) object->obj;

  g_variant_get (parameters, "(@(oayays))", &secret_struct);

  if (!validate_secret (daemon, secret_struct, sender, invocation,
                        &secret))
    {
      g_variant_unref (secret_struct);
      return;
    }

  g_variant_unref (secret_struct);

  collection = collection_for_item (daemon->store, object->obj);
  if (collection == NULL)
    {
      parsed_secret_free (&secret);
      return_error (invocation, "org.freedesktop.Secret.Error.NoSuchObject",
                    "Item has no collection");
      return;
    }

  if (collection->locked)
    {
      parsed_secret_free (&secret);
      return_error (invocation, "org.freedesktop.Secret.Error.Deny",
                    "Collection is locked");
      return;
    }

  g_free (item->secret);
  item->secret = g_malloc (secret.body_len ? secret.body_len : 1);
  if (secret.body_len > 0)
    memcpy (item->secret, secret.body, secret.body_len);
  item->secret_len = secret.body_len;
  item->modified = g_get_real_time ();
  emit_item_changed (daemon, collection, item);
  parsed_secret_free (&secret);

  if (!keyring_store_save (daemon->store, NULL))
    {
      return_error (invocation, "org.freedesktop.Secret.Error.NoMemory",
                    "Cannot persist keyring");
      return;
    }

  g_dbus_method_invocation_return_value (invocation, g_variant_new ("()"));
}

static void
handle_session_close (Daemon *daemon, DaemonObject *object,
                      GDBusMethodInvocation *invocation)
{
  SecretSession *session = object->obj;

  destroy_session (daemon, session);
  g_dbus_method_invocation_return_value (invocation, g_variant_new ("()"));
}

static void
handle_prompt_prompt (Daemon *daemon, DaemonObject *object,
                      GDBusMethodInvocation *invocation)
{
  SecretPrompt *prompt = object->obj;

  prompt_complete (daemon, prompt, FALSE);
  g_dbus_method_invocation_return_value (invocation, g_variant_new ("()"));
}

static void
handle_prompt_dismiss (Daemon *daemon, DaemonObject *object,
                       GDBusMethodInvocation *invocation)
{
  SecretPrompt *prompt = object->obj;

  prompt_complete (daemon, prompt, TRUE);
  g_dbus_method_invocation_return_value (invocation, g_variant_new ("()"));
}

static void
method_call (GDBusConnection *connection, const gchar *sender,
             const gchar *object_path, const gchar *interface_name,
             const gchar *method_name, GVariant *parameters,
             GDBusMethodInvocation *invocation, gpointer user_data)
{
  DaemonObject *object = (DaemonObject *) user_data;
  Daemon *daemon = object->daemon;
  (void) connection;
  (void) object_path;
  (void) interface_name;

  switch (object->kind)
    {
    case OBJ_SERVICE:
      if (g_strcmp0 (method_name, "OpenSession") == 0)
        handle_open_session (daemon, parameters, invocation, sender);
      else if (g_strcmp0 (method_name, "CreateCollection") == 0)
        handle_create_collection (daemon, parameters, invocation);
      else if (g_strcmp0 (method_name, "SearchItems") == 0)
        handle_service_search_items (daemon, parameters, invocation);
      else if (g_strcmp0 (method_name, "Unlock") == 0)
        handle_unlock_lock (daemon, parameters, invocation, TRUE);
      else if (g_strcmp0 (method_name, "Lock") == 0)
        handle_unlock_lock (daemon, parameters, invocation, FALSE);
      else if (g_strcmp0 (method_name, "LockService") == 0)
        handle_lock_service (daemon, invocation);
      else if (g_strcmp0 (method_name, "ChangeLock") == 0)
        handle_service_change_lock (daemon, parameters, invocation);
      else if (g_strcmp0 (method_name, "GetSecrets") == 0)
        handle_get_secrets (daemon, parameters, invocation, sender);
      else if (g_strcmp0 (method_name, "ReadAlias") == 0)
        {
          const gchar *name;
          g_variant_get (parameters, "(&s)", &name);
          handle_read_alias (daemon, name, invocation);
        }
      else if (g_strcmp0 (method_name, "SetAlias") == 0)
        {
          const gchar *name;
          const gchar *path;
          g_variant_get (parameters, "(&s&o)", &name, &path);
          handle_set_alias (daemon, name, path, invocation);
        }
      else
        return_error (invocation, "org.freedesktop.DBus.Error.UnknownMethod",
                      method_name);
      break;

    case OBJ_COLLECTION:
      if (g_strcmp0 (method_name, "Delete") == 0)
        handle_collection_delete (daemon, object, invocation);
      else if (g_strcmp0 (method_name, "SearchItems") == 0)
        handle_collection_search_items (daemon, object, parameters, invocation);
      else if (g_strcmp0 (method_name, "CreateItem") == 0)
        handle_collection_create_item (daemon, object, parameters, invocation,
                                       sender);
      else
        return_error (invocation, "org.freedesktop.DBus.Error.UnknownMethod",
                      method_name);
      break;

    case OBJ_ITEM:
      if (g_strcmp0 (method_name, "Delete") == 0)
        handle_item_delete (daemon, object, invocation);
      else if (g_strcmp0 (method_name, "GetSecret") == 0)
        handle_item_get_secret (daemon, object, parameters, invocation, sender);
      else if (g_strcmp0 (method_name, "SetSecret") == 0)
        handle_item_set_secret (daemon, object, parameters, invocation, sender);
      else
        return_error (invocation, "org.freedesktop.DBus.Error.UnknownMethod",
                      method_name);
      break;

    case OBJ_SESSION:
      if (g_strcmp0 (method_name, "Close") == 0)
        handle_session_close (daemon, object, invocation);
      else
        return_error (invocation, "org.freedesktop.DBus.Error.UnknownMethod",
                      method_name);
      break;

    case OBJ_PROMPT:
      if (g_strcmp0 (method_name, "Prompt") == 0)
        handle_prompt_prompt (daemon, object, invocation);
      else if (g_strcmp0 (method_name, "Dismiss") == 0)
        handle_prompt_dismiss (daemon, object, invocation);
      else
        return_error (invocation, "org.freedesktop.DBus.Error.UnknownMethod",
                      method_name);
      break;
    }
}

static gboolean
ensure_collections (Daemon *daemon)
{
  StoreCollection *default_collection =
      keyring_store_get_collection (daemon->store, DEFAULT_COLLECTION_ID);
  StoreCollection *session_collection;

  if (default_collection == NULL)
    {
      default_collection = keyring_store_create_collection (
          daemon->store, DEFAULT_COLLECTION_ID, "Login", TRUE, FALSE);
      g_hash_table_insert (daemon->store->aliases, g_strdup ("default"),
                           g_strdup (DEFAULT_COLLECTION_ID));
      g_hash_table_insert (daemon->store->aliases, g_strdup ("login"),
                           g_strdup (DEFAULT_COLLECTION_ID));
    }

  session_collection =
      keyring_store_get_collection (daemon->store, SESSION_COLLECTION_ID);
  if (session_collection == NULL)
    keyring_store_create_collection (daemon->store, SESSION_COLLECTION_ID,
                                     "Session", FALSE, FALSE);

  for (GList *l = daemon->store->collections; l != NULL; l = l->next)
    ((StoreCollection *) l->data)->locked = FALSE;

  return TRUE;
}

static void
register_alias_path (Daemon *daemon, const gchar *name,
                     StoreCollection *collection)
{
  if (collection == NULL)
    return;

  DaemonObject *existing =
      g_hash_table_lookup (daemon->objects, alias_path (name));
  if (existing != NULL)
    {
      existing->obj = collection;
      return;
    }

  register_object (daemon, OBJ_COLLECTION, collection, alias_path (name),
                   collection_iface);
}

static void
register_all_objects (Daemon *daemon)
{
  for (GList *l = daemon->store->collections; l != NULL; l = l->next)
    {
      StoreCollection *collection = (StoreCollection *) l->data;

      if (register_object (daemon, OBJ_COLLECTION, collection,
                           collection_path (collection->id),
                           collection_iface) == NULL)
        continue;

      for (GList *il = collection->items; il != NULL; il = il->next)
        {
          StoreItem *item = (StoreItem *) il->data;
          register_object (daemon, OBJ_ITEM, item, item_path (item->id),
                           item_iface);
        }
    }

  GList *names = g_hash_table_get_keys (daemon->store->aliases);
  for (GList *l = names; l != NULL; l = l->next)
    {
      const gchar *name = l->data;
      const gchar *id =
          g_hash_table_lookup (daemon->store->aliases, name);
      StoreCollection *collection =
          id != NULL ? keyring_store_get_collection (daemon->store, id) : NULL;
      register_alias_path (daemon, name, collection);
    }
  g_list_free (names);
}

static void
on_name_acquired (GDBusConnection *connection, const gchar *name,
                  gpointer user_data)
{
  Daemon *daemon = (Daemon *) user_data;
  (void) connection;
  (void) name;
  (void) daemon;
}

static void
on_name_lost (GDBusConnection *connection, const gchar *name, gpointer user_data)
{
  Daemon *daemon = (Daemon *) user_data;
  (void) connection;
  (void) name;

  g_printerr ("Lost the org.freedesktop.secrets name\n");
  if (daemon->loop != NULL)
    g_main_loop_quit (daemon->loop);
}

static Daemon *
daemon_new (KeyringStore *store, gboolean replace, GError **error)
{
  Daemon *daemon = g_new0 (Daemon, 1);

  daemon->store = store;
  daemon->objects = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
                                            NULL);
  daemon->sessions = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
                                            NULL);
  daemon->prompts = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
                                           NULL);

  daemon->connection = g_bus_get_sync (G_BUS_TYPE_SESSION, NULL, error);
  if (daemon->connection == NULL)
    goto fail;

  node_info = g_dbus_node_info_new_for_xml (interface_xml, error);
  if (node_info == NULL)
    goto fail;

  service_iface =
      g_dbus_node_info_lookup_interface (node_info, "org.freedesktop.Secret.Service");
  collection_iface =
      g_dbus_node_info_lookup_interface (node_info, "org.freedesktop.Secret.Collection");
  item_iface =
      g_dbus_node_info_lookup_interface (node_info, "org.freedesktop.Secret.Item");
  session_iface =
      g_dbus_node_info_lookup_interface (node_info, "org.freedesktop.Secret.Session");
  prompt_iface =
      g_dbus_node_info_lookup_interface (node_info, "org.freedesktop.Secret.Prompt");

  if (service_iface == NULL || collection_iface == NULL || item_iface == NULL ||
      session_iface == NULL || prompt_iface == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
                   "Invalid interface definition");
      goto fail;
    }

  ensure_collections (daemon);

  if (register_object (daemon, OBJ_SERVICE, NULL, SERVICE_PATH, service_iface) ==
      NULL)
    goto fail;

  register_all_objects (daemon);

  {
    guint flags = 0;
    if (replace)
      flags = G_BUS_NAME_OWNER_FLAGS_ALLOW_REPLACEMENT |
              G_BUS_NAME_OWNER_FLAGS_REPLACE;

    daemon->name_id =
        g_bus_own_name_on_connection (daemon->connection, SERVICE_NAME, flags,
                                      on_name_acquired, on_name_lost, daemon,
                                      NULL);
    if (daemon->name_id == 0)
      {
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_EXISTS,
                     "Cannot acquire org.freedesktop.secrets");
        goto fail;
      }
  }

  return daemon;

fail:
  if (daemon->connection != NULL)
    {
      g_dbus_connection_close_sync (daemon->connection, NULL, NULL);
      g_object_unref (daemon->connection);
    }
  g_hash_table_unref (daemon->objects);
  g_hash_table_unref (daemon->sessions);
  g_hash_table_unref (daemon->prompts);
  g_free (daemon);
  return NULL;
}

static void
daemon_destroy (Daemon *daemon)
{
  GList *paths = g_hash_table_get_keys (daemon->objects);
  GList *l;

  for (l = paths; l != NULL; l = l->next)
    {
      DaemonObject *object =
          g_hash_table_lookup (daemon->objects, l->data);
      if (object != NULL)
        unregister_object (daemon, object);
    }
  g_list_free (paths);

  paths = g_hash_table_get_keys (daemon->sessions);
  for (l = paths; l != NULL; l = l->next)
    {
      SecretSession *session =
          g_hash_table_lookup (daemon->sessions, l->data);
      g_hash_table_remove (daemon->sessions, l->data);
      g_free (session->path);
      g_free (session->sender);
      g_free (session->dh_key);
      g_free (session);
    }
  g_list_free (paths);

  paths = g_hash_table_get_keys (daemon->prompts);
  for (l = paths; l != NULL; l = l->next)
    {
      SecretPrompt *prompt = g_hash_table_lookup (daemon->prompts, l->data);
      g_hash_table_remove (daemon->prompts, l->data);
      if (prompt->timeout_source != 0)
        g_source_remove (prompt->timeout_source);
      g_free (prompt->path);
      g_free (prompt);
    }
  g_list_free (paths);

  if (daemon->name_id != 0)
    g_bus_unown_name (daemon->name_id);

  g_dbus_connection_close_sync (daemon->connection, NULL, NULL);
  g_object_unref (daemon->connection);

  g_hash_table_unref (daemon->objects);
  g_hash_table_unref (daemon->sessions);
  g_hash_table_unref (daemon->prompts);
  g_free (daemon);
}

static gboolean
quit_main_loop (gpointer data)
{
  g_main_loop_quit (data);
  return G_SOURCE_REMOVE;
}

static gboolean option_replace;
static gchar *option_store_path;
static gchar *option_key_path;

static GOptionEntry entries[] = {
  { "replace", 'r', 0, G_OPTION_ARG_NONE, &option_replace,
    "Take over the org.freedesktop.secrets D-Bus name", NULL },
  { "store", 0, 0, G_OPTION_ARG_FILENAME, (gpointer *) &option_store_path,
    "Keyring storage file", "FILE" },
  { "key", 0, 0, G_OPTION_ARG_FILENAME, (gpointer *) &option_key_path,
    "Keyring key file", "FILE" },
  { NULL }
};

int
main (int argc, char **argv)
{
  GOptionContext *context;
  GError *error = NULL;
  gboolean replace = FALSE;
  const gchar *store_path = NULL;
  const gchar *key_path = NULL;
  KeyringStore *store;
  Daemon *daemon;

  context = g_option_context_new ("Nexaris GNOME-compatible keyring");
  g_option_context_add_main_entries (context, entries, NULL);

  if (!g_option_context_parse (context, &argc, &argv, &error))
    {
      g_printerr ("%s\n", error->message);
      g_option_context_free (context);
      return 1;
    }
  g_option_context_free (context);

  replace = option_replace;
  store_path = option_store_path;
  key_path = option_key_path;

  store = keyring_store_new (store_path, key_path, &error);
  if (store == NULL)
    {
      g_printerr ("nexaris-keyring: %s\n",
                  error != NULL ? error->message : "Cannot initialize keyring");
      g_clear_error (&error);
      return 1;
    }

  daemon = daemon_new (store, replace, &error);
  if (daemon == NULL)
    {
      g_printerr ("nexaris-keyring: %s\n",
                  error != NULL ? error->message : "Cannot start");
      g_clear_error (&error);
      keyring_store_free (store);
      return 1;
    }

  daemon->loop = g_main_loop_new (NULL, FALSE);
  g_unix_signal_add (SIGINT, quit_main_loop, daemon->loop);
  g_unix_signal_add (SIGTERM, quit_main_loop, daemon->loop);

  g_main_loop_run (daemon->loop);

  keyring_store_save (daemon->store, NULL);
  daemon_destroy (daemon);
  keyring_store_free (store);

  return 0;
}