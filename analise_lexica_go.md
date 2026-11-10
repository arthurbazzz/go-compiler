# Análise léxica da linguagem Go

Classes de tokens, palavras reservadas, expressões regulares (ER) e autômatos finitos determinísticos (AFD).

## Notação

| Símbolo | Significado |
|---|---|
| `L` | letra ou sublinhado: `[a-zA-Z_]` |
| `D` | dígito decimal: `[0-9]` |
| `H` | dígito hexadecimal: `[0-9a-fA-F]` |
| `q0` | estado inicial (nos diagramas, a seta sem origem) |
| **(( qN ))** | estado final (círculo duplo no PDF) |

Ficam fora do escopo, para simplificar: o separador `_` dentro de números (`1_000`) e letras Unicode em identificadores.

### Como ler um AFD

Um AFD é uma 5-tupla **M = (Q, Σ, δ, q0, F)**:

- **Q**: conjunto de estados;
- **Σ**: alfabeto de entrada (aqui, os caracteres do código-fonte);
- **δ: Q × Σ → Q**: função de transição. Cada par (estado, caractere) leva a **no máximo um** estado. Por isso o autômato é *determinístico*;
- **q0**: estado inicial;
- **F ⊆ Q**: estados finais (de aceitação).

O lexer lê caractere por caractere seguindo δ. Se não houver transição para o caractere atual, o autômato para. Se o último estado final visitado existir, o lexema lido até ele vira um token. Se não, é erro léxico. Transições omitidas nos diagramas vão para um **estado de erro implícito**.

---

## 1. Classes de tokens

| Classe | O que entra |
|---|---|
| `PALAVRA_RESERVADA` | as 25 palavras reservadas de Go |
| `IDENTIFICADOR` | nomes de variáveis, funções, tipos e pacotes (inclui os predeclarados: `int`, `string`, `true`, `nil`, `len`…) |
| `LIT_INT` | `42`, `0x2A`, `0b101`, `0o52`, `052` |
| `LIT_FLOAT` | `3.14`, `.5`, `1e10`, `2.` |
| `LIT_IMAGINARIO` | `3i`, `2.5i` |
| `LIT_RUNA` | `'a'`, `'\n'`, `'é'` |
| `LIT_STRING` | `"texto"` e `` `texto cru` `` |
| `OPERADOR` | `+ - * / % & \| ^ << >> &^ && \|\| <- ++ -- == != < <= > >= = := ! ~` e atribuições compostas (`+= -= *= /= %= &= \|= ^= <<= >>= &^=`) |
| `DELIMITADOR` | `( ) [ ] { } , ; . : ...` |
| `COMENTARIO` | `// ...` e `/* ... */` (descartado) |
| `ESPACO` | espaço, tab e `\r` (descartado) |
| `QUEBRA_LINHA` | `\n` (descartada ou convertida em `;`, ver seção 4) |
| `EOF` | fim do arquivo |

## 2. Palavras reservadas (25)

| | | | | |
|---|---|---|---|---|
| `break` | `default` | `func` | `interface` | `select` |
| `case` | `defer` | `go` | `map` | `struct` |
| `chan` | `else` | `goto` | `package` | `switch` |
| `const` | `fallthrough` | `if` | `range` | `type` |
| `continue` | `for` | `import` | `return` | `var` |

Todas geram o token `PALAVRA_RESERVADA`, e o lexema indica qual é. Identificadores predeclarados (`int`, `string`, `true`, `false`, `nil`, `len`, `append`…) **não** são reservados e entram como `IDENTIFICADOR`.

---

## 3. Expressão regular e autômato de cada token

### 3.1 PALAVRA_RESERVADA

**ER:**

```
break|case|chan|const|continue|default|defer|else|fallthrough|for|func|go|goto|if|import|interface|map|package|range|return|select|struct|switch|type|var
```

**AFD: árvore de prefixos (trie).** Todas as palavras partem do mesmo `q0`. Palavras com o mesmo início compartilham estados, e o caminho só se divide onde as palavras ficam diferentes. Cada estado final é identificado pela palavra que reconhece. No PDF a trie aparece em 4 figuras só por falta de espaço na página.

Trecho da trie (prefixos `c`, `d` e `g`):

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> c : c
    c --> ca : a
    ca --> cas : s
    cas --> case : e
    c --> ch : h
    ch --> cha : a
    cha --> chan : n
    c --> co : o
    co --> con : n
    con --> cons : s
    cons --> const : t
    con --> cont : t
    cont --> conti : i
    conti --> contin : n
    contin --> continu : u
    continu --> continue : e
    q0 --> g : g
    g --> go : o
    go --> got : t
    got --> goto : o
    case --> [*]
    chan --> [*]
    const --> [*]
    continue --> [*]
    go --> [*]
    goto --> [*]
```

O que observar:

- `const` e `continue` compartilham `c → o → n` e só se separam no 4º caractere (`s` ou `t`).
- `go` é final **e** tem saída (`t`) para `goto`. Ao ler `go`, o lexer só aceita `go` se o próximo caractere não continuar outra palavra (maior casamento, seção 3.9).
- Mesma situação: `for`/`func`, `default`/`defer`, `select`/`struct`/`switch`.

> Na prática, esta trie nem precisa ser implementada à parte. Veja a seção 4: o identificador é reconhecido primeiro e depois consultado numa tabela de palavras reservadas.

### 3.2 IDENTIFICADOR

**ER:** `L(L|D)*`

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : L
    q1 --> q1 : L, D
    q1 --> [*]
```

| Estado | L | D | Final? |
|---|---|---|---|
| q0 | q1 | – | não |
| q1 | q1 | q1 | **sim** |

O primeiro caractere precisa ser letra ou `_` (por isso `D` não sai de `q0`). Depois disso, letras e dígitos repetem em `q1`. Exemplos: `x`, `_tmp`, `soma2` são aceitos. `2x` não é: o `2` não tem transição a partir de `q0`.

### 3.3 LIT_INT

**ER:** `0 | [1-9]D* | 0[xX]H+ | 0[bB][01]+ | 0[oO]?[0-7]+`

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : 0
    q0 --> q2 : [1-9]
    q2 --> q2 : D
    q1 --> q3 : x, X
    q3 --> q4 : H
    q4 --> q4 : H
    q1 --> q5 : b, B
    q5 --> q6 : [01]
    q6 --> q6 : [01]
    q1 --> q7 : o, O
    q7 --> q8 : [0-7]
    q1 --> q8 : [0-7]
    q8 --> q8 : [0-7]
    q1 --> [*]
    q2 --> [*]
    q4 --> [*]
    q6 --> [*]
    q8 --> [*]
```

| Estado | Significado | Final? |
|---|---|---|
| q0 | início | não |
| q1 | leu `0` sozinho (o inteiro zero) | **sim** |
| q2 | decimal `[1-9]D*` | **sim** |
| q3 | leu `0x`, falta pelo menos um dígito hex | não |
| q4 | hexadecimal `0x2A` | **sim** |
| q5 | leu `0b`, falta pelo menos um bit | não |
| q6 | binário `0b101` | **sim** |
| q7 | leu `0o`, falta pelo menos um dígito octal | não |
| q8 | octal `0o52` ou `052` | **sim** |

Detalhes:

- `q3`, `q5` e `q7` **não** são finais porque `0x`, `0b` e `0o` sozinhos não são números válidos. O `+` da ER exige pelo menos um dígito.
- O octal tem duas entradas em `q8`: com prefixo (`q1 →o→ q7 →[0-7]→ q8`) e sem prefixo (`q1 →[0-7]→ q8`, o estilo antigo `052`). Isso corresponde ao `?` em `0[oO]?`.
- Decimais começam com `[1-9]` para que `0` seguido de dígitos seja sempre lido como octal.

### 3.4 LIT_FLOAT

**ER:** `D+\.D*([eE][+-]?D+)? | \.D+([eE][+-]?D+)? | D+[eE][+-]?D+`

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : D
    q1 --> q1 : D
    q1 --> q2 : .
    q0 --> q6 : .
    q6 --> q2 : D
    q2 --> q2 : D
    q1 --> q3 : e, E
    q2 --> q3 : e, E
    q3 --> q4 : +, -
    q3 --> q5 : D
    q4 --> q5 : D
    q5 --> q5 : D
    q2 --> [*]
    q5 --> [*]
```

| Estado | Significado | Final? |
|---|---|---|
| q0 | início | não |
| q1 | parte inteira `D+` (ainda um inteiro, não um float) | não |
| q2 | parte inteira + ponto + fração opcional: `3.14`, `2.`, `.5` | **sim** |
| q3 | leu o `e`/`E` do expoente | não |
| q4 | leu o sinal do expoente | não |
| q5 | expoente completo: `1e10`, `3.0E-2` | **sim** |
| q6 | leu `.` no início, precisa de um dígito | não |

As três alternativas da ER correspondem a três caminhos:

1. `D+\.D*(exp)?` → `q0 → q1 → q2 (→ q3 → q4? → q5)`
2. `\.D+(exp)?` → `q0 → q6 → q2 (→ …)`
3. `D+ exp` → `q0 → q1 → q3 → q4? → q5`

`q1` não é final. Neste AFD isolado, `42` não é float. Ele é reconhecido pelo AFD de `LIT_INT`. No lexer real os dois autômatos são combinados, e o resultado depende de onde a leitura termina.

### 3.5 LIT_IMAGINARIO

**ER:** `(D+ | FLOAT)i`, onde `FLOAT` é a ER da seção 3.4.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : D
    q1 --> q1 : D
    q1 --> q2 : .
    q0 --> q6 : .
    q6 --> q2 : D
    q2 --> q2 : D
    q1 --> q3 : e, E
    q2 --> q3 : e, E
    q3 --> q4 : +, -
    q3 --> q5 : D
    q4 --> q5 : D
    q5 --> q5 : D
    q1 --> q7 : i
    q2 --> q7 : i
    q5 --> q7 : i
    q7 --> [*]
```

É o AFD do float com um estado novo, `q7`, que é o **único final**. O sufixo `i` pode vir depois de:

- `q1`, parte inteira pura: `3i`;
- `q2`, float com ponto: `2.5i`, `.5i`;
- `q5`, float com expoente: `1e3i`.

Os estados que eram finais no float (`q2`, `q5`) deixam de ser finais aqui, porque sem o `i` o literal não é imaginário.

### 3.6 LIT_RUNA

**ER:**

```
'([^'\\\n] | \\([abfnrtv\\']|xH{2}|[0-7]{3}|uH{4}|UH{8}))'
```

Estrutura do AFD (o diagrama completo do PDF tem 21 estados):

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : '
    q1 --> q2 : [^'\\ \n]
    q1 --> q3 : \\
    q3 --> q2 : a b f n r t v \\ '
    q3 --> q5 : x
    q5 --> q6 : H
    q6 --> q2 : H
    q3 --> q19 : [0-7]
    q19 --> q20 : [0-7]
    q20 --> q2 : [0-7]
    q3 --> q7 : u
    q7 --> q8 : H
    q8 --> q9 : H
    q9 --> q10 : H
    q10 --> q2 : H
    q3 --> q11 : U
    q11 --> q12 : H
    q12 --> q13 : H
    q13 --> q14 : H
    q14 --> q15 : H
    q15 --> q16 : H
    q16 --> q17 : H
    q17 --> q18 : H
    q18 --> q2 : H
    q2 --> q4 : '
    q4 --> [*]
```

| Estado(s) | Papel |
|---|---|
| q0 → q1 | aspa simples de abertura |
| q1 → q2 | caractere comum (qualquer um, exceto `'`, `\` e `\n`) |
| q1 → q3 | início de sequência de escape `\` |
| q3 → q2 | escape simples: `\n`, `\t`, `\\`, `\'`… |
| q5, q6 | `\x` + exatamente 2 dígitos hex (`\x41`) |
| q19, q20 | 3 dígitos octais (`\101`): o `[0-7]` que sai de q3 leva a mais dois `[0-7]` |
| q7–q10 | `\u` + exatamente 4 hex (`é`) |
| q11–q18 | `\U` + exatamente 8 hex (`\U0001F600`) |
| q2 | "já li exatamente um caractere": só aceita a aspa de fechamento |
| q4 | aspa de fechamento, **único estado final** |

Os quantificadores fixos (`H{2}`, `H{4}`, `H{8}`, `[0-7]{3}`) viram **cadeias de estados**, um estado por dígito, porque um AFD não tem contador. Como todo escape termina em `q2`, a runa contém exatamente um caractere: `'ab'` é rejeitada.

### 3.7 LIT_STRING (interpretada)

**ER:**

```
"([^"\\\n] | \\([abfnrtv\\"]|xH{2}|[0-7]{3}|uH{4}|UH{8}))*"
```

É o mesmo AFD da runa, com duas diferenças:

1. O delimitador é `"`, e o escape simples aceita `\"` em vez de `\'`.
2. O conteúdo usa `*`, então pode ter **zero ou mais** caracteres. Ao terminar um caractere ou escape, o autômato **volta para q1** (o "corpo da string") em vez de ir para um estado que só aceita o fechamento.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : "
    q1 --> q1 : [^"\\ \n]
    q1 --> q3 : \\
    q3 --> q1 : a b f n r t v \\ "
    q3 --> qx : x / u / U / [0-7]
    qx --> q1 : (2, 4, 8 hex ou 3 octais, como na runa)
    q1 --> q2 : "
    q2 --> [*]
```

`""` (string vazia) é aceita: `q0 → q1 → q2`. Um `\n` dentro do corpo não tem transição, então gera erro léxico (string não fechada na mesma linha).

### 3.8 LIT_STRING (crua)

**ER:** `` `[^`]*` ``

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : `
    q1 --> q1 : [^`]
    q1 --> q2 : `
    q2 --> [*]
```

Na string crua não há escapes: `\n` são dois caracteres comuns, e quebras de linha reais são permitidas. Só a crase termina a string.

### 3.9 OPERADOR

**ER:**

```
\+\+ | -- | <- | && | \|\| | &\^=? | <<=? | >>=? | == | != | <= | >= | := | [-+*/%&|^]=? | [<>=!~]
```

**AFD: trie com a regra do maior casamento (*maximal munch*).** O token mais longo possível vence. Os estados finais são identificados pelo lexema.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> s_plus : +
    s_plus --> s_inc : +
    s_plus --> s_pluseq : =
    q0 --> s_minus : -
    s_minus --> s_dec : -
    s_minus --> s_minuseq : =
    q0 --> s_amp : &
    s_amp --> s_and : &
    s_amp --> s_ampeq : =
    s_amp --> s_andnot : ^
    s_andnot --> s_andnoteq : =
    q0 --> s_lt : <
    s_lt --> s_le : =
    s_lt --> s_arrow : -
    s_lt --> s_shl : <
    s_shl --> s_shleq : =
    q0 --> s_colon : "colon"
    s_colon --> s_define : =
```

(Para simplificar o diagrama, `*`, `/`, `%`, `|`, `^`, `>`, `=` e `!` foram omitidos. Eles seguem o mesmo padrão: um estado para o símbolo e uma transição `=` para a versão composta, mais `||` e `>>`/`>>=`.)

| Estado | Lexema | Final? |
|---|---|---|
| `s_plus` | `+` | sim |
| `s_inc` | `++` | sim |
| `s_pluseq` | `+=` | sim |
| `s_amp` | `&` | sim |
| `s_and` | `&&` | sim |
| `s_andnot` | `&^` | sim |
| `s_andnoteq` | `&^=` | sim |
| `s_lt` | `<` | sim |
| `s_shl` / `s_shleq` | `<<` / `<<=` | sim |
| `s_arrow` | `<-` | sim |
| `s_colon` | `:` | **não**: sozinho é DELIMITADOR (3.10) |
| `s_define` | `:=` | sim |

**Maximal munch na prática.** Em `a<<=b`, o lexer passa por `<` (final), `<<` (final) e `<<=` (final). Como não há transição para `b`, ele emite o último final visitado: `<<=`. Ele **não** para no primeiro `<`, mesmo que `<` já fosse um token válido.

### 3.10 DELIMITADOR

**ER:** `` [(){}\[\],;:] | \.\.\. | \. ``

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : ( ) [ ] { } , ; colon
    q0 --> q2 : .
    q2 --> q3 : .
    q3 --> q4 : .
    q1 --> [*]
    q2 --> [*]
    q4 --> [*]
```

`q3` (`..`) **não** é final: `..` não é token em Go. Se o lexer ler `..x`, ele volta até o último final (`.`) e emite só um ponto.

Com maximal munch, este AFD compete com outros:

- `.` seguido de dígito (`.5`) vira `LIT_FLOAT`, porque o caminho do float é mais longo.
- `:` seguido de `=` vira o operador `:=`.

### 3.11 COMENTARIO (linha)

**ER:** `//[^\n]*`

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : /
    q1 --> q2 : /
    q2 --> q2 : [^\n]
    q2 --> [*]
```

O `\n` não faz parte do comentário. Ele é lido depois como `QUEBRA_LINHA`, o que importa para a inserção de `;` (seção 4).

### 3.12 COMENTARIO (bloco)

**ER:** `/\*([^*] | \*+[^*/])*\*+/`

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : /
    q1 --> q2 : *
    q2 --> q2 : [^*]
    q2 --> q3 : *
    q3 --> q3 : *
    q3 --> q2 : [^*/]
    q3 --> q4 : /
    q4 --> [*]
```

| Estado | Significado |
|---|---|
| q2 | dentro do comentário |
| q3 | acabou de ler um ou mais `*` (talvez seja o fim) |
| q4 | leu `*/`, **final** |

O estado `q3` resolve casos como `/* a ** b */` e `/***/`: vários `*` seguidos mantêm o autômato em `q3`, e qualquer caractere diferente de `*` e `/` volta para `q2`. Go **não** permite comentários de bloco aninhados, então este AFD basta. Comentários aninhados exigiriam contar níveis, o que um AFD não faz.

### 3.13 ESPACO

**ER:** `[ \t\r]+`

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : espaço, \t, \r
    q1 --> q1 : espaço, \t, \r
    q1 --> [*]
```

### 3.14 QUEBRA_LINHA

**ER:** `\n`

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : \n
    q1 --> [*]
```

`\n` fica separado de `ESPACO` porque pode virar `;` (seção 4).

### 3.15 EOF

**ER:** não existe. Veja a seção 4.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> q0
    q0 --> q1 : (fim da entrada)
    q1 --> [*]
```

Este autômato existe só no papel. A "transição" não consome nenhum caractere.

---

## 4. Casos que não são resolvidos apenas com ER e AFD

**EOF.** O fim do arquivo não é uma sequência de caracteres, então nenhuma ER o descreve. O autômato acima é só formal: `q0` passa para um estado final quando a entrada acaba. Quem detecta isso é o código do lexer, não um padrão de texto.

**Inserção automática de ponto e vírgula.** Em Go, o lexer insere um `;` no fim da linha quando o último token foi um identificador, um literal, `break`, `continue`, `fallthrough`, `return`, `++`, `--`, `)`, `]` ou `}`. Isso depende do **último token emitido**, e uma ER/AFD só enxerga o lexema atual. Não dá para expressar isso com ER. A solução é o lexer guardar uma variável (ex.: `ultimoToken`) e decidir, ao ler `\n`, se ele vira `;` ou é descartado.

```go
x := 1      // termina em literal → ";" inserido
return      // palavra reservada da lista → ";" inserido
if x > 0 {  // termina em "{" → nada é inserido
```

**Palavra reservada × identificador.** A ER de identificador `L(L|D)*` também casa com `for`, `if` etc. Os dois autômatos existem, mas competem pelo mesmo lexema. Há duas soluções:

1. Dar **prioridade** à palavra reservada quando os dois aceitam o mesmo lexema de mesmo tamanho.
2. Usar só o AFD de identificador e, depois de casar, **consultar uma tabela** de palavras reservadas. Se o lexema estiver nela, o token vira `PALAVRA_RESERVADA`.

Pelo maximal munch, `format` é sempre um identificador inteiro, nunca `for` + `mat`.
