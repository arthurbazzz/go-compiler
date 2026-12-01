/*
 * util.h - funções auxiliares de memória, arquivos e impressão.
 */
#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>
#include <stdio.h>

/* Versões de malloc/realloc que encerram o programa se faltar memória. */
void *xmalloc(size_t size);
void *xcalloc(size_t count, size_t size);
void *xrealloc(void *ptr, size_t size);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);

/* Lê o arquivo inteiro para a memória (terminado em '\0'). NULL se falhar. */
char *read_file(const char *path, size_t *len_out);

/* Imprime s trocando quebras de linha e tabs por \n e \t. */
void print_escaped(FILE *out, const char *s);

/* Imprime s e completa com espaços até 'width' colunas (conta UTF-8). */
void print_padded(FILE *out, const char *s, int width);

#endif
