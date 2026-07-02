/*
 * khash.h — Minimal klib-style hash table for lite-hash-db
 *
 * Based on klib (https://github.com/attractivechaos/klib) by Attractive Chaos.
 * Simplified to provide exactly the API used by the db_def.h framework.
 *
 * This is a SET-only hash (not a map).  Key type = void* (entry pointer),
 * value type = uint32_t (unused placeholder).
 *
 * Licence: MIT
 */
#ifndef _LITE_KHASH_H_
#define _LITE_KHASH_H_

#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/*  Configurable constants                                             */
/* ------------------------------------------------------------------ */
#define KHASH_MIN_BUCKETS    32
#define KHASH_UPPER_LOAD     0.77   /* resize when load > this */

/* ------------------------------------------------------------------ */
/*  Core types                                                        */
/* ------------------------------------------------------------------ */

/* A hash function: takes a key, returns a 32-bit hash */
typedef uint32_t (*kh_hash_func_t)(const void *key);

/* An equality function: returns 0 when keys are equal */
typedef int (*kh_equal_func_t)(const void *a, const void *b);

/* Hash table structure */
typedef struct {
    uint32_t   n_buckets;      /* number of buckets (slots) */
    uint32_t   size;           /* number of occupied slots  */
    uint32_t   n_occupied;     /* size + deleted (tombstones) */
    uint32_t   upper_bound;    /* resize threshold            */
    uint32_t  *flags;          /* bucket state flags          */
    void     **keys;           /* key array                  */
    uint32_t  *vals;           /* value array (unused in set) */
    kh_hash_func_t   hash_func;
    kh_equal_func_t  equal_func;
} khash_t;

/* Iterator type */
typedef uint32_t khint_t;

/* ------------------------------------------------------------------ */
/*  Flag constants (stored in flags[])                                 */
/* ------------------------------------------------------------------ */
#define KHASH_FLAG_EMPTY    0x00   /* slot is empty          */
#define KHASH_FLAG_DELETED  0x01   /* slot was deleted        */
#define KHASH_FLAG_OCCUPIED 0x02   /* slot is in use          */

#define kh_exist(h, i)      ((h)->flags[i] == KHASH_FLAG_OCCUPIED)
#define kh_key(h, i)        ((h)->keys[i])
#define kh_val(h, i)        ((h)->vals[i])
#define kh_size(h)          ((h)->size)
#define kh_end(h)           ((h)->n_buckets)

/* ------------------------------------------------------------------ */
/*  Core operations                                                    */
/* ------------------------------------------------------------------ */

/* Initialise a new hash table */
static inline khash_t *kh_init_ex(kh_hash_func_t hf, kh_equal_func_t eq)
{
    khash_t *h;
    uint32_t i;

    h = (khash_t *)calloc(1, sizeof(*h));
    if (!h) return NULL;

    h->n_buckets   = KHASH_MIN_BUCKETS;
    h->upper_bound = (uint32_t)(h->n_buckets * KHASH_UPPER_LOAD);
    h->hash_func   = hf;
    h->equal_func  = eq;

    h->flags = (uint32_t *)malloc(h->n_buckets * sizeof(uint32_t));
    h->keys  = (void **)malloc(h->n_buckets * sizeof(void *));
    h->vals  = (uint32_t *)malloc(h->n_buckets * sizeof(uint32_t));
    if (!h->flags || !h->keys || !h->vals) {
        free(h->flags); free(h->keys); free(h->vals); free(h);
        return NULL;
    }
    for (i = 0; i < h->n_buckets; i++) h->flags[i] = KHASH_FLAG_EMPTY;

    return h;
}

/* Destroy a hash table */
static inline void kh_destroy(khash_t *h)
{
    if (!h) return;
    free(h->flags);
    free(h->keys);
    free(h->vals);
    free(h);
}

/* ---- Resize (internal) ---- */
static inline int kh_resize(khash_t *h, uint32_t new_nb)
{
    uint32_t *new_flags, i, j, inc, k, step;
    void    **new_keys;
    uint32_t *new_vals, old_nb = h->n_buckets;
    uint32_t *old_flags    = h->flags;
    void    **old_keys     = h->keys;
    uint32_t *old_vals     = h->vals;

    new_flags = (uint32_t *)calloc(new_nb, sizeof(uint32_t));
    new_keys  = (void **)malloc(new_nb * sizeof(void *));
    new_vals  = (uint32_t *)malloc(new_nb * sizeof(uint32_t));
    if (!new_flags || !new_keys || !new_vals) {
        free(new_flags); free(new_keys); free(new_vals);
        return -1;
    }

    h->n_buckets   = new_nb;
    h->upper_bound = (uint32_t)(new_nb * KHASH_UPPER_LOAD);
    h->flags       = new_flags;
    h->keys        = new_keys;
    h->vals        = new_vals;
    h->n_occupied  = h->size;

    for (j = 0; j < old_nb; j++) {
        if (old_flags[j] != KHASH_FLAG_OCCUPIED) continue;

        /* re-insert key */
        k = h->hash_func(old_keys[j]);
        i = k % new_nb;
        inc = 1 + (k % (new_nb - 1));
        step = 0;
        while (new_flags[i] != KHASH_FLAG_EMPTY) {
            i = (i + inc) % new_nb;
            if (++step > new_nb) { /* should never happen */ goto fail; }
        }
        new_flags[i] = KHASH_FLAG_OCCUPIED;
        new_keys[i]  = old_keys[j];
        new_vals[i]  = old_vals[j];
    }

    free(old_flags); free(old_keys); free(old_vals);
    return 0;

fail:
    free(new_flags); free(new_keys); free(new_vals);
    h->flags = old_flags; h->keys = old_keys; h->vals = old_vals;
    h->n_buckets = old_nb;
    return -1;
}

/* ---- Lookup: returns iterator (kh_end on miss) ---- */
static inline khint_t kh_get(khash_t *h, const void *key)
{
    if (!h || h->n_buckets == 0) return 0;

    uint32_t k, i, inc, step;
    k = h->hash_func(key);
    i = k % h->n_buckets;
    inc = 1 + (k % (h->n_buckets - 1));
    step = 0;

    while (1) {
        if (h->flags[i] == KHASH_FLAG_EMPTY)          return h->n_buckets;
        if (h->flags[i] == KHASH_FLAG_OCCUPIED) {
            if (h->equal_func(h->keys[i], key) == 0)  return i;
        }
        i = (i + inc) % h->n_buckets;
        if (++step > h->n_buckets) return h->n_buckets;
    }
}

/* ---- Put: insert key, return iterator. *ret = 0 if already exists ---- */
static inline khint_t kh_put(khash_t *h, void *key, int *ret)
{
    uint32_t k, i, inc, step, site = h->n_buckets;
    khint_t x;

    if (h->n_occupied >= h->upper_bound) {
        /* grow */
        uint32_t new_nb = (h->n_buckets > (h->size << 1))
                            ? h->n_buckets : (h->n_buckets << 1);
        if (kh_resize(h, new_nb) < 0) { *ret = -1; return h->n_buckets; }
    }

    k = h->hash_func(key);
    i = k % h->n_buckets;
    inc = 1 + (k % (h->n_buckets - 1));
    step = 0;

    while (1) {
        if (h->flags[i] == KHASH_FLAG_EMPTY) {
            x = (site < h->n_buckets) ? site : i;
            h->flags[x]      = KHASH_FLAG_OCCUPIED;
            h->keys[x]       = key;
            h->size++;
            h->n_occupied++;
            *ret = 1;  /* newly inserted */
            return x;
        }
        if (h->flags[i] == KHASH_FLAG_DELETED) {
            if (site == h->n_buckets) site = i;
        }
        if (h->flags[i] == KHASH_FLAG_OCCUPIED) {
            if (h->equal_func(h->keys[i], key) == 0) {
                *ret = 0;  /* already exists */
                return i;
            }
        }
        i = (i + inc) % h->n_buckets;
        if (++step > h->n_buckets) { *ret = -1; return h->n_buckets; }
    }
}

/* ---- Delete ---- */
static inline void kh_del(khash_t *h, khint_t iter)
{
    if (iter == h->n_buckets) return;
    if (h->flags[iter] != KHASH_FLAG_OCCUPIED) return;

    h->flags[iter] = KHASH_FLAG_DELETED;
    h->size--;
}

/* ---- Iterate all occupied entries ---- */
#define KH_FOR_EACH(_h, _iter) \
    for ((_iter) = 0; (_iter) < (_h)->n_buckets; (_iter)++) \
        if (kh_exist((_h), (_iter)))

#endif /* _LITE_KHASH_H_ */
