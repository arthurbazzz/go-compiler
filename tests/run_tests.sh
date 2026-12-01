#!/bin/sh
# Roda o compilador sobre todos os casos de teste.
#
#   tests/validos/*.go         devem ser aceitos (código de saída 0)
#   tests/erro_<fase>/*.go     devem ser rejeitados (código 1) com pelo
#                              menos um erro da fase correspondente
#   tests/demo/*.go            o 1_ deve ser aceito, os demais rejeitados
#
# Cada linha "// ESPERADO: texto" de um arquivo precisa aparecer na saída.
#
# Uso: sh tests/run_tests.sh [caminho/do/compilador]

BIN=${1:-./bin/go-compiler}
cd "$(dirname "$0")/.." || exit 2

pass=0
fail=0

check() {
    file=$1
    expect_ok=$2   # 1 = deve aceitar, 0 = deve rejeitar
    phase=$3       # lexico | sintatico | semantico | (vazio)

    out=$("$BIN" -q "$file" 2>&1)
    code=$?
    problems=""

    if [ "$expect_ok" = 1 ] && [ "$code" -ne 0 ]; then
        problems="esperava aceitar, saiu com código $code"
    elif [ "$expect_ok" = 0 ] && [ "$code" -ne 1 ]; then
        problems="esperava rejeitar (código 1), saiu com código $code"
    fi
    if [ -n "$phase" ] && ! printf '%s\n' "$out" | grep -q " $phase "; then
        problems="$problems; nenhum erro da fase '$phase'"
    fi
    # cada "// ESPERADO: ..." precisa estar na saída
    expected=$(sed -n 's|^// ESPERADO: ||p' "$file")
    if [ -n "$expected" ]; then
        while IFS= read -r line; do
            if ! printf '%s\n' "$out" | grep -qF -- "$line"; then
                problems="$problems; faltou: $line"
            fi
        done <<FIM
$expected
FIM
    fi

    if [ -z "$problems" ]; then
        pass=$((pass + 1))
        echo "ok     $file"
    else
        fail=$((fail + 1))
        echo "FALHA  $file: $problems"
        printf '%s\n' "$out" | sed 's/^/         | /'
    fi
}

for f in tests/validos/*.go;        do check "$f" 1 ""; done
for f in tests/erro_lexico/*.go;    do check "$f" 0 lexico; done
for f in tests/erro_sintatico/*.go; do check "$f" 0 sintatico; done
for f in tests/erro_semantico/*.go; do check "$f" 0 semantico; done
check tests/demo/1_valido.go 1 ""
check tests/demo/2_erro_lexico_sintatico.go 0 lexico
check tests/demo/3_erro_semantico.go 0 semantico

echo
echo "$pass passaram, $fail falharam"
[ "$fail" -eq 0 ]
