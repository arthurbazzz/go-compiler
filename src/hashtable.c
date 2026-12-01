/*
 * hashtable.c - tabela hash com encadeamento separado e hash djb2.
 */
#include "hashtable.h"

#include <stdlib.h>
#include <string.h>

#include "util.h"

/* djb2 (Dan Bernstein): h = h * 33 + c, começando em 5381. */
static unsigned long djb2(const char *s) {
    unsigned long h = 5381;
    int c;
    while ((c = (unsigned char)*s++) != 0)
        h = ((h << 5) + h) + (unsigned long)c;
    return h;
}

HashTable *ht_create(size_t capacity) {
    if (capacity < 8) capacity = 8;
    HashTable *t = xmalloc(sizeof *t);
    t->buckets = xcalloc(capacity, sizeof *t->buckets);
    t->capacity = capacity;
    t->count = 0;
    t->first = t->last = NULL;
    return t;
}

void *ht_get(const HashTable *t, const char *key) {
    for (HashEntry *e = t->buckets[djb2(key) % t->capacity]; e; e = e->next)
        if (strcmp(e->key, key) == 0) return e->value;
    return NULL;
}

/* Dobra o número de baldes e redistribui as entradas. */
static void rehash(HashTable *t) {
    size_t newcap = t->capacity * 2;
    HashEntry **nb = xcalloc(newcap, sizeof *nb);
    for (HashEntry *e = t->first; e; e = e->order_next) {
        size_t i = djb2(e->key) % newcap;
        e->next = nb[i];
        nb[i] = e;
    }
    free(t->buckets);
    t->buckets = nb;
    t->capacity = newcap;
}

int ht_put(HashTable *t, const char *key, void *value) {
    if (ht_get(t, key)) return 0;
    if ((t->count + 1) * 4 > t->capacity * 3) rehash(t); /* fator de carga > 0,75 */

    size_t i = djb2(key) % t->capacity;
    HashEntry *e = xmalloc(sizeof *e);
    e->key = xstrdup(key);
    e->value = value;
    e->next = t->buckets[i];
    e->order_next = NULL;
    t->buckets[i] = e;

    if (t->last) t->last->order_next = e;
    else t->first = e;
    t->last = e;
    t->count++;
    return 1;
}

const HashEntry *ht_first(const HashTable *t) {
    return t->first;
}

void ht_free(HashTable *t, void (*free_value)(void *)) {
    if (!t) return;
    HashEntry *e = t->first;
    while (e) {
        HashEntry *next = e->order_next;
        if (free_value) free_value(e->value);
        free(e->key);
        free(e);
        e = next;
    }
    free(t->buckets);
    free(t);
}
