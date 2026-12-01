// Erro léxico: literais de runa inválidos.
// ESPERADO: literal de runa vazio
// ESPERADO: literal de runa com mais de um caractere
// ESPERADO: sequência de escape inválida '\q'
// ESPERADO: sequência de escape incompleta
package main

func main() {
	a := ''
	b := 'ab'
	c := '\q'
	d := '\x4'
	println(a, b, c, d)
}
