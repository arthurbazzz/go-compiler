# Etapa 6: Relatório e apresentação

## Relatório (PDF, 5 a 10 páginas)

Seções obrigatórias:

1. Descrição da linguagem (Go e o subconjunto adotado).
2. Gramática em BNF/EBNF.
3. Decisões de projeto (LL ou LR e por quê, estruturas de dados, formato da AST).
4. Dificuldades encontradas.
5. Limitações da implementação (o que de Go ficou de fora).
6. **Declaração de uso de IA:** quais ferramentas, para quê e como o código foi validado. Use o registro em [`../prompts.md`](../prompts.md).

Os nomes dos três integrantes precisam estar no arquivo principal.

## Apresentação: 01/12/2026

- 10 minutos de apresentação mais 5 de arguição. **Todos** falam.
- Sugestão de divisão: cada integrante apresenta uma fase (léxica, sintática, semântica).
- Demonstração **ao vivo** com os 3 arquivos da etapa 5.
- Slides: arquitetura (fluxo lexer → parser → semântica), um AFD, um trecho da gramática, um exemplo de AST e a demo.

## Checklist final

- [ ] Repositório com commits de **todos** os integrantes
- [ ] `make` funciona do zero numa máquina limpa
- [ ] README com instruções de compilação e execução
- [ ] Relatório em PDF
- [ ] Casos de teste
- [ ] Slides
- [ ] Ensaio cronometrado (≤ 10 min)
