/* Válido: exercita os literais e operadores do lexer.
   Comentário de bloco com ** asteriscos ** no meio. */
package main

import "fmt"

func main() {
	hex := 0x2A
	bin := 0b101
	oct := 0o52
	antigo := 052
	f1 := 3.14
	f2 := .5
	f3 := 1e10
	f4 := 2.
	r1 := 'a'
	r2 := '\n'
	r3 := 'é'
	r4 := '\x41'
	r5 := '\u00e9'
	s1 := "texto com \"aspas\" e \t tab"
	s2 := `string crua \n sem escapes`
	m := hex << 2
	m >>= 1
	m &^= 3
	m |= bin ^ oct
	m %= 7
	ok := m != 0 || antigo >= 0 && hex <= 100
	fmt.Println(m, ok, f1+f2+f3+f4, r1, r2, r3, r4, r5, s1, s2) // fim
}
