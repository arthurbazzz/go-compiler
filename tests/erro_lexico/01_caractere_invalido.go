// Erro léxico: caracteres que não pertencem ao alfabeto de Go.
// ESPERADO: caractere inválido '@'
// ESPERADO: caractere inválido '$'
package main

func main() {
	x := 10 @ 2
	y$ := 3
	println(x, y)
}
