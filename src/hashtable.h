/*
 * hashtable.h - tabela hash própria (string -> ponteiro), com
 * encadeamento separado e função de hash djb2.
 *
 * Além dos baldes, as entradas formam uma lista na ordem de inserção,
 * usada para imprimir as tabelas de símbolos numa ordem previsível.
 */
#ifndef HASHTABLE_H
#define HASHTABLE_H

#include <stddef.h>

typedef struct HashEntry {
    char *key;
    void *value;
    struct HashEntry *next;       /* próximo no mesmo balde */
    struct HashEntry *order_next; /* próximo na ordem de inserção */
} HashEntry;

typedef struct {
    HashEntry **buckets;
    size_t capacity;
    size_t count;
    HashEntry *first, *last;
} HashTable;

HashTable *ht_create(size_t capacity);
/* Devolve o valor associado a key, ou NULL. */
void *ht_get(const HashTable *table, const char *key);
/* Insere key -> value. Devolve 1 se inseriu, 0 se a chave já existia. */
int ht_put(HashTable *table, const char *key, void *value);
/* Primeira entrada na ordem de inserção (siga com entry->order_next). */
const HashEntry *ht_first(const HashTable *table);
/* Libera a tabela. Se free_value != NULL, é chamado para cada valor. */
void ht_free(HashTable *table, void (*free_value)(void *));

#endif
