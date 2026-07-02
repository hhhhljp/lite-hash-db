/*
 * hash_db.c — Implementation of the generic hash_db API
 */
#include "hash_db.h"

/* ================================================================== */
/*  Internal helpers                                                    */
/* ================================================================== */

/* Max entry size that fits on the stack (for temporary search keys).
 * Larger entries will use heap allocation.                              */
#define HDB_STACK_BUF  512

/* Allocate temporary space for a search key.
 * Uses stack if entry_size <= HDB_STACK_BUF, heap otherwise.
 * Call hdb_temp_free() to release.                                     */
static inline void *hdb_temp_get(hash_db_t *db, void *stack, void **heap)
{
    *heap = NULL;
    if (db->type.entry_size <= HDB_STACK_BUF)
        return stack;
    *heap = malloc(db->type.entry_size);
    return *heap;
}

static inline void hdb_temp_free(void *heap) { free(heap); }

/* Helper: build a temporary search entry from a key */
static inline void hdb_make_search(hash_db_t *db, void *search, const void *key)
{
    memset(search, 0, db->type.entry_size);
    db->type.init(search, key);
}

/* ================================================================== */
/*  Core generic API                                                    */
/* ================================================================== */

int hash_db_init(hash_db_t *db, const hash_db_type_t *type)
{
    if (!db || !type || !type->hash || !type->cmp || !type->init)
        return HDB_ERR_PARAM;

    memset(db, 0, sizeof(*db));

    db->kh = kh_init_ex(
        (kh_hash_func_t)type->hash,
        (kh_equal_func_t)type->cmp
    );
    if (!db->kh)
        return HDB_ERR_MEM;

    db->type = *type;
    return HDB_OK;
}

void hash_db_destroy(hash_db_t *db)
{
    if (!db || !db->kh) return;

    khint_t k;
    KH_FOR_EACH(db->kh, k) {
        void *entry = kh_key(db->kh, k);
        if (db->type.dealloc)
            db->type.dealloc(entry);
        else
            free(entry);
    }

    kh_destroy(db->kh);
    memset(db, 0, sizeof(*db));
}

void *hash_db_put(hash_db_t *db, const void *key, bool *is_new)
{
    if (!db || !db->kh || !key) {
        if (is_new) *is_new = false;
        return NULL;
    }

    /* Build a temporary search entry (stack or heap) */
    char   stack_buf[HDB_STACK_BUF];
    void  *heap_buf;
    void  *search = hdb_temp_get(db, stack_buf, &heap_buf);
    if (!search) { if (is_new) *is_new = false; return NULL; }
    hdb_make_search(db, search, key);

    khint_t k = kh_get(db->kh, search);
    hdb_temp_free(heap_buf);

    if (k != kh_end(db->kh)) {
        if (is_new) *is_new = false;
        return kh_key(db->kh, k);
    }

    /* Not found → allocate a new entry */
    void *entry;
    if (db->type.alloc)
        entry = db->type.alloc(db->type.entry_size);
    else
        entry = malloc(db->type.entry_size);
    if (!entry) {
        if (is_new) *is_new = false;
        return NULL;
    }

    memset(entry, 0, db->type.entry_size);
    db->type.init(entry, key);

    /* Insert into hash table */
    int ret;
    k = kh_put(db->kh, entry, &ret);
    if (ret < 0) {
        if (db->type.dealloc)
            db->type.dealloc(entry);
        else
            free(entry);
        if (is_new) *is_new = false;
        return NULL;
    }

    if (is_new) *is_new = true;
    return entry;
}

void *hash_db_get(hash_db_t *db, const void *key)
{
    if (!db || !db->kh || !key) return NULL;

    char   stack_buf[HDB_STACK_BUF];
    void  *heap_buf;
    void  *search = hdb_temp_get(db, stack_buf, &heap_buf);
    if (!search) return NULL;
    hdb_make_search(db, search, key);

    khint_t k = kh_get(db->kh, search);
    hdb_temp_free(heap_buf);

    return (k != kh_end(db->kh)) ? kh_key(db->kh, k) : NULL;
}

bool hash_db_del(hash_db_t *db, const void *key)
{
    if (!db || !db->kh || !key) return false;

    char   stack_buf[HDB_STACK_BUF];
    void  *heap_buf;
    void  *search = hdb_temp_get(db, stack_buf, &heap_buf);
    if (!search) return false;
    hdb_make_search(db, search, key);

    khint_t k = kh_get(db->kh, search);
    hdb_temp_free(heap_buf);

    if (k == kh_end(db->kh))
        return false;

    void *entry = kh_key(db->kh, k);
    kh_del(db->kh, k);

    if (db->type.dealloc)
        db->type.dealloc(entry);
    else
        free(entry);

    return true;
}

int hash_db_foreach(hash_db_t *db,
                    int (*callback)(void *entry, void *arg),
                    void *arg)
{
    if (!db || !db->kh || !callback) return HDB_ERR_PARAM;

    khint_t k;
    KH_FOR_EACH(db->kh, k) {
        int rv = callback(kh_key(db->kh, k), arg);
        if (rv != 0) return rv;
    }
    return HDB_OK;
}

int hash_db_count(hash_db_t *db)
{
    return (db && db->kh) ? (int)kh_size(db->kh) : 0;
}

void hash_db_dump(hash_db_t *db, int max, FILE *fp)
{
    if (!db || !db->kh || !fp) return;

    fprintf(fp, "\n─── %s DB: %d entries ───\n",
            db->type.name, hash_db_count(db));

    if (db->type.dump_header)
        db->type.dump_header(fp);

    int count = 0;
    khint_t k;
    KH_FOR_EACH(db->kh, k) {
        if (max >= 0 && count >= max) {
            fprintf(fp, "... (%d more entries not shown)\n",
                    hash_db_count(db) - max);
            break;
        }
        if (db->type.dump)
            db->type.dump(kh_key(db->kh, k), fp);
        else {
            /* Fallback: hex dump the key portion */
            const unsigned char *bytes = (const unsigned char *)kh_key(db->kh, k);
            fprintf(fp, "[%3d] ", count);
            for (size_t i = 0; i < db->type.key_size && i < 32; i++)
                fprintf(fp, "%02x ", bytes[i]);
            fprintf(fp, "\n");
        }
        count++;
    }
    fprintf(fp, "─── end of %s DB ───\n\n", db->type.name);
}
