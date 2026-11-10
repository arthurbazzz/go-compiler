# Etapa 0: Estrutura do projeto e Makefile

## O que o enunciado exige

- C99 ou superior, compilando com GCC/Clang.
- Módulos `lexer.c/.h`, `parser.c/.h`, `semantic.c/.h`, `ast.c/.h` e `main.c`.
- Makefile funcional.
- Entrada: arquivo-fonte passado por argumento de linha de comando.
- Nenhuma biblioteca externa de parsing.

## Como chegar lá

1. Crie a estrutura de pastas:
   ```
   src/      código C
   tests/    arquivos .go de teste
   docs/     documentação
   ```
2. Comece com um `main.c` que só abre o arquivo passado em `argv[1]` e trata os erros (nenhum argumento, arquivo inexistente).
   ```c
   if (argc < 2) {
       fprintf(stderr, "uso: %s <arquivo.go>\n", argv[0]);
       return 1;
   }
   ```
3. Crie um `.h` para cada módulo, com **include guards**, e declare só a interface pública (o que os outros módulos precisam chamar).
   ```c
   #ifndef LEXER_H
   #define LEXER_H
   /* tipos e protótipos públicos */
   #endif
   ```
4. Escreva o Makefile em partes:
   - variáveis (`CC`, `CFLAGS = -std=c99 -Wall -Wextra -g`, `SRC`);
   - `OBJ` derivada de `SRC` (pesquise `$(SRC:.c=.o)`);
   - regra do executável (`$@`, `$^`);
   - regra genérica `%.o: %.c` (`$<`);
   - alvos `clean` e `run` em `.PHONY`.

## Como validar

- `make` compila sem warnings.
- Rodar `make` de novo não recompila nada.
- `make clean && make` funciona do zero.
- Executar sem argumento mostra a mensagem de uso, sem travar.

## Perguntas para a arguição

- Por que separar `.h` de `.c`?
- O que acontece se um `.h` mudar? O Makefile recompila quem depende dele?
