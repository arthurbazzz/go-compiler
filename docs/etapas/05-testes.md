# Etapa 5: Casos de teste

## O que o enunciado exige

- Conjunto de casos de teste entregue junto.
- Demonstração ao vivo com **pelo menos 3 arquivos**: um válido, um com erro léxico/sintático e um com erro semântico.

## Como chegar lá

1. Organize `tests/` por categoria:
   ```
   tests/validos/
   tests/erro_lexico/
   tests/erro_sintatico/
   tests/erro_semantico/
   ```
2. Um arquivo por situação, com um comentário no topo dizendo o que deve acontecer.
3. Deixe preparados os 3 arquivos da demonstração (ex.: `tests/demo_valido.go` etc.).
4. Crie um alvo `make test` que roda o compilador sobre todos os arquivos. Pesquise um laço `for` em shell dentro de uma regra do Makefile.
5. (Opcional) Guarde a saída esperada em `.out` e compare com `diff`.

## Como validar

- Todo `.go` válido também compila com o Go oficial (`go build`). Use isso para ter certeza de que o teste é Go de verdade.
