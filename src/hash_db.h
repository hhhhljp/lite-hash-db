/*
 * hash_db.h — Clean-room generic hash database for C99
 *
 * Built on:  khash.h  (generic open-addressing hash table)
 *            jhash.h  (Jenkins hash for arbitrary struct keys)
 *
 * License: MIT — use freely in any project.
 *
 * -----------------------------------------------------------------------
 * Quick start (see student/student_db.h / order/order_db.h for full examples):
 * -----------------------------------------------------------------------
 *
 *   // 1. Define your data types
 *   typedef struct { uint32_t id; }                person_key_t;
 *   typedef struct { person_key_t key; char name[32]; int age; } person_t;
 *
 *   // 2. Implement the 3 required operations
 *   static uint32_t person_hash(const void *e) {
 *       return jhash(&((const person_t *)e)->key, sizeof(person_key_t), 0);
 *   }
 *   static int person_cmp(const void *a, const void *b) {
 *       return memcmp(&((const person_t *)a)->key,
 *                     &((const person_t *)b)->key, sizeof(person_key_t));
 *   }
 *   static void person_init(void *e, const void *k) {
 *       memset(e, 0, sizeof(person_t));
 *       ((person_t *)e)->key = *(const person_key_t *)k;
 *   }
 *
 *   // 3. Generate typed API
 *   HASH_DB_DEFINE(person, person_t, person_key_t,
 *                  person_hash, person_cmp, person_init)
 *
 *   // 4. Use it
 *   hash_db_t  db;
 *   person_init_db(&db);
 *
 *   person_key_t k = {42};
 *   bool is_new;
 *   person_t *p = person_db_put(&db, &k, &is_new);
 *   strcpy(p->name, "Alice");
 *
 *   p = person_db_get(&db, &k);
 *   person_db_del(&db, &k);
 *
 *   HASH_DB_FOREACH(&db, person_t, p) {
 *       printf("id=%u name=%s\n", p->key.id, p->name);
 *   }
 *
 *   person_db_destroy(&db);
 *
 * -----------------------------------------------------------------------
 * Generated API per type (via HASH_DB_DEFINE):
 * -----------------------------------------------------------------------
 *   int       xxx_db_init(hash_db_t *db)
 *   void      xxx_db_destroy(hash_db_t *db)
 *   xxx_t    *xxx_db_put(hash_db_t *db, const xxx_key_t *key, bool *is_new)
 *   xxx_t    *xxx_db_get(hash_db_t *db, const xxx_key_t *key)
 *   bool      xxx_db_del(hash_db_t *db, const xxx_key_t *key)
 *   int       xxx_db_foreach(hash_db_t *db, int(*fn)(xxx_t*,void*), void *arg)
 *   int       xxx_db_count(hash_db_t *db)
 *
 *   HASH_DB_FOREACH(db, xxx_t, var)   — iterator macro
 */

#ifndef _HASH_DB_H_
#define _HASH_DB_H_

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "khash.h"
#include "jhash.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Error codes                                                        */
/* ================================================================== */

typedef enum {
    HDB_OK          =  0,
    HDB_ERR_PARAM   = -1,
    HDB_ERR_MEM     = -2,
    HDB_ERR_EXISTS  = -3,
    HDB_ERR_NOTFOUND= -4,
    HDB_ERR_FULL    = -5,
} hdb_err_t;

static inline const char *hdb_strerror(int err)
{
    switch (err) {
    case HDB_OK:           return "ok";
    case HDB_ERR_PARAM:    return "invalid parameter";
    case HDB_ERR_MEM:      return "out of memory";
    case HDB_ERR_EXISTS:   return "key already exists";
    case HDB_ERR_NOTFOUND: return "key not found";
    case HDB_ERR_FULL:     return "table full";
    default:               return "unknown error";
    }
}

/* ================================================================== */
/*  Type descriptor (vtable) — one per data type                        */
/* ================================================================== */

typedef struct hash_db_type {
    const char *name;                           /* debug label            */
    size_t      entry_size;                     /* sizeof(xxx_t)          */
    size_t      key_size;                       /* sizeof(xxx_key_t)      */

    /* ---- required callbacks ---- */
    uint32_t  (*hash)(const void *entry);       /* hash the whole entry   */
    int       (*cmp)(const void *a, const void *b); /* 0 = keys equal    */
    void      (*init)(void *entry, const void *key); /* init entry from key */

    /* ---- optional callbacks (set to NULL if not needed) ---- */
    void      (*dump)(const void *entry, FILE *fp);  /* print one entry   */
    void      (*dump_header)(FILE *fp);              /* print table header */

    /* ---- optional custom allocator (NULL = use malloc/free) ---- */
    void     *(*alloc)(size_t size);
    void      (*dealloc)(void *ptr);
} hash_db_type_t;

/* ================================================================== */
/*  Database handle                                                     */
/* ================================================================== */

typedef struct hash_db {
    khash_t        *kh;       /* underlying hash table (khash.h)         */
    hash_db_type_t  type;     /* copy of the type descriptor             */
} hash_db_t;

/* ================================================================== */
/*  Core generic API (operates on void*, used internally)               */
/* ================================================================== */

/*
 * Initialise a database with the given type descriptor.
 * Returns HDB_OK on success.
 */
int hash_db_init(hash_db_t *db, const hash_db_type_t *type);

/*
 * Destroy the database, freeing all memory.
 * Safe to call on a zero-initialised db.
 */
void hash_db_destroy(hash_db_t *db);

/*
 * Insert key, or return existing entry if key already present.
 * @key     pointer to a key struct (xxx_key_t)
 * @is_new  if non-NULL, set to true if a new entry was created
 * @return  pointer to the entry (xxx_t*), or NULL on OOM
 *
 * The returned entry is zero-initialised (key fields are set by init()).
 */
void *hash_db_put(hash_db_t *db, const void *key, bool *is_new);

/*
 * Find an entry by key.
 * @return  pointer to the entry, or NULL if not found
 */
void *hash_db_get(hash_db_t *db, const void *key);

/*
 * Delete the entry matching key.
 * @return  true if an entry was deleted, false if key was not found
 */
bool hash_db_del(hash_db_t *db, const void *key);

/*
 * Iterate over all entries in the database.
 * The callback receives (entry_ptr, arg).  Return non-zero to stop early.
 * Returns the callback's return value, or HDB_OK if all were visited.
 */
int hash_db_foreach(hash_db_t *db,
                    int (*callback)(void *entry, void *arg),
                    void *arg);

/*
 * Return the number of entries in the database.
 */
int hash_db_count(hash_db_t *db);

/*
 * Dump all entries to a FILE*.  Uses the type's dump/dump_header callbacks
 * if provided; otherwise prints a simple hex dump of each entry.
 * @max  maximum entries to print (-1 = unlimited)
 */
void hash_db_dump(hash_db_t *db, int max, FILE *fp);

/*
 * Internal: get the raw khash pointer (for advanced use / custom iterators).
 */
static inline khash_t *hash_db_raw(hash_db_t *db) { return db->kh; }

/* ================================================================== */
/*  Iterator macro                                                      */
/* ================================================================== */
/*
 * Usage:
 *   hash_db_t *db = ...;
 *   person_t *p;
 *   HASH_DB_FOREACH(db, person_t, p) {
 *       printf("id=%u\n", p->key.id);
 *   }
 *
 * The iterator variable (p) is set to each entry in turn.
 * Do NOT modify the database (put/del) inside the loop body.
 */
#define HASH_DB_FOREACH(_db, _Type, _var)                                      \
    for (khint_t _hdb_i_ = 0; _hdb_i_ < kh_end((_db)->kh); _hdb_i_++)         \
        if (kh_exist((_db)->kh, _hdb_i_))                                      \
            if ((_var = (_Type *)kh_key((_db)->kh, _hdb_i_)), 1)

/* ================================================================== */
/*  Macro: generate typed inline wrappers for a data type               */
/* ================================================================== */
/*
 * Usage (in a header file):
 *
 *   HASH_DB_DEFINE(person, person_t, person_key_t,
 *                  person_hash, person_cmp, person_init)
 *
 * This generates:
 *   int       person_db_init(hash_db_t *db);
 *   void      person_db_destroy(hash_db_t *db);
 *   person_t *person_db_put(hash_db_t *db, const person_key_t *k, bool *is_new);
 *   person_t *person_db_get(hash_db_t *db, const person_key_t *k);
 *   bool      person_db_del(hash_db_t *db, const person_key_t *k);
 *   int       person_db_foreach(hash_db_t *db, int(*fn)(person_t*,void*), void *arg);
 *   int       person_db_count(hash_db_t *db);
 */

#define HASH_DB_DEFINE(Prefix, EntryType, KeyType,                              \
                       HashFunc, CmpFunc, InitFunc)                            \
                                                                               \
/* ---- init ---- */                                                           \
static inline int Prefix##_db_init(hash_db_t *db)                              \
{                                                                              \
    hash_db_type_t t;                                                          \
    memset(&t, 0, sizeof(t));                                                  \
    t.name        = #Prefix;                                                   \
    t.entry_size  = sizeof(EntryType);                                         \
    t.key_size    = sizeof(KeyType);                                           \
    t.hash        = (HashFunc);                                                \
    t.cmp         = (CmpFunc);                                                 \
    t.init        = (InitFunc);                                                \
    t.dump        = NULL;                                                      \
    t.dump_header = NULL;                                                      \
    return hash_db_init(db, &t);                                               \
}                                                                              \
                                                                               \
/* ---- destroy ---- */                                                        \
static inline void Prefix##_db_destroy(hash_db_t *db)                          \
{                                                                              \
    hash_db_destroy(db);                                                       \
}                                                                              \
                                                                               \
/* ---- put (insert-or-get) ---- */                                            \
static inline EntryType *Prefix##_db_put(hash_db_t *db,                        \
                                         const KeyType *key, bool *is_new)     \
{                                                                              \
    return (EntryType *)hash_db_put(db, (const void *)key, is_new);            \
}                                                                              \
                                                                               \
/* ---- get (find) ---- */                                                     \
static inline EntryType *Prefix##_db_get(hash_db_t *db, const KeyType *key)    \
{                                                                              \
    return (EntryType *)hash_db_get(db, (const void *)key);                    \
}                                                                              \
                                                                               \
/* ---- del (remove) ---- */                                                   \
static inline bool Prefix##_db_del(hash_db_t *db, const KeyType *key)          \
{                                                                              \
    return hash_db_del(db, (const void *)key);                                 \
}                                                                              \
                                                                               \
/* ---- foreach ---- */                                                        \
static inline int Prefix##_db_foreach(hash_db_t *db,                           \
    int (*fn)(EntryType *, void *), void *arg)                                 \
{                                                                              \
    return hash_db_foreach(db, (int (*)(void *, void *))fn, arg);              \
}                                                                              \
                                                                               \
/* ---- count ---- */                                                          \
static inline int Prefix##_db_count(hash_db_t *db)                             \
{                                                                              \
    return hash_db_count(db);                                                  \
}

/* ================================================================== */
/*  Extended macro: also register dump callbacks                        */
/* ================================================================== */

#define HASH_DB_DEFINE_EX(Prefix, EntryType, KeyType,                          \
                          HashFunc, CmpFunc, InitFunc,                        \
                          DumpFunc, DumpHeaderFunc)                           \
                                                                               \
static inline int Prefix##_db_init(hash_db_t *db)                              \
{                                                                              \
    hash_db_type_t t;                                                          \
    memset(&t, 0, sizeof(t));                                                  \
    t.name        = #Prefix;                                                   \
    t.entry_size  = sizeof(EntryType);                                         \
    t.key_size    = sizeof(KeyType);                                           \
    t.hash        = (HashFunc);                                                \
    t.cmp         = (CmpFunc);                                                 \
    t.init        = (InitFunc);                                                \
    t.dump        = (void (*)(const void *, FILE *))(DumpFunc);                \
    t.dump_header = (void (*)(FILE *))(DumpHeaderFunc);                        \
    return hash_db_init(db, &t);                                               \
}                                                                              \
                                                                               \
static inline void Prefix##_db_destroy(hash_db_t *db)                          \
{ hash_db_destroy(db); }                                                       \
                                                                               \
static inline EntryType *Prefix##_db_put(hash_db_t *db,                        \
                                         const KeyType *key, bool *is_new)     \
{ return (EntryType *)hash_db_put(db, (const void *)key, is_new); }            \
                                                                               \
static inline EntryType *Prefix##_db_get(hash_db_t *db, const KeyType *key)    \
{ return (EntryType *)hash_db_get(db, (const void *)key); }                    \
                                                                               \
static inline bool Prefix##_db_del(hash_db_t *db, const KeyType *key)          \
{ return hash_db_del(db, (const void *)key); }                                 \
                                                                               \
static inline int Prefix##_db_foreach(hash_db_t *db,                           \
    int (*fn)(EntryType *, void *), void *arg)                                 \
{ return hash_db_foreach(db, (int (*)(void *, void *))fn, arg); }              \
                                                                               \
static inline int Prefix##_db_count(hash_db_t *db)                             \
{ return hash_db_count(db); }

/*
 * Convenience macro: define dump functions for a type inline.
 * Use with HASH_DB_DEFINE_EX.
 *
 * Usage:
 *   HASH_DB_DUMP_FUNC(person) {
 *       printf("id=%u name=%s\n", e->key.id, e->name);
 *   }
 *   HASH_DB_DUMP_HEADER(person) {
 *       printf("%-6s %-20s\n", "ID", "NAME");
 *   }
 */
#define HASH_DB_DUMP_FUNC(Prefix) \
    static void Prefix##_db_dump_entry(const Prefix##_t *e, FILE *fp)

#define HASH_DB_DUMP_HEADER(Prefix) \
    static void Prefix##_db_dump_header(FILE *fp)

/* ================================================================== */
/*  Macro: auto-generate standard hash / cmp / init callbacks           */
/* ================================================================== */
/*
 * Generates three static inline functions that work for any struct
 * whose first field is a "key" member:
 *
 *   Prefix_hash   — jhash() over entry->key
 *   Prefix_cmp    — memcmp() over entry->key (0 = equal)
 *   Prefix_init   — memset(0) + copy key
 *
 * Usage:
 *   HASH_DB_STD_CALLBACKS(person, person_t, person_key_t)
 *
 * Then pass them to HASH_DB_DEFINE / HASH_DB_DEFINE_EX:
 *   HASH_DB_DEFINE(person, person_t, person_key_t,
 *                  person_hash, person_cmp, person_init)
 *
 * If you need custom hash/cmp/init, just write your own functions
 * instead of using this macro.
 */
#define HASH_DB_STD_CALLBACKS(Prefix, EntryType, KeyType)                       \
                                                                               \
    static inline uint32_t Prefix##_hash(const void *e_)                        \
    {                                                                          \
        const EntryType *e = (const EntryType *)e_;                            \
        return jhash(&e->key, sizeof(e->key), 0);                              \
    }                                                                          \
                                                                               \
    static inline int Prefix##_cmp(const void *a_, const void *b_)              \
    {                                                                          \
        const EntryType *a = (const EntryType *)a_;                            \
        const EntryType *b = (const EntryType *)b_;                            \
        return memcmp(&a->key, &b->key, sizeof(a->key));                       \
    }                                                                          \
                                                                               \
    static inline void Prefix##_init(void *e_, const void *k_)                  \
    {                                                                          \
        EntryType       *e = (EntryType *)e_;                                   \
        const KeyType   *k = (const KeyType *)k_;                               \
        memset(e, 0, sizeof(*e));                                              \
        e->key = *k;                                                           \
    }

#ifdef __cplusplus
}
#endif

#endif /* _HASH_DB_H_ */
