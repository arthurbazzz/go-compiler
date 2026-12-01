// Erro léxico: literais numéricos malformados.
// ESPERADO: literal hexadecimal sem dígitos
// ESPERADO: expoente sem dígitos
// ESPERADO: dígito inválido em literal binário
// ESPERADO: dígito inválido em literal octal
// ESPERADO: literal numérico malformado '12abc'
package main

func main() {
	a := 0x
	b := 1e
	c := 0b102
	d := 09
	e := 12abc
	println(a, b, c, d, e)
}
