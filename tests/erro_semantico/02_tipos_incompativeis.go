// Erro semântico: tipos incompatíveis em declaração, expressão e atribuição.
// ESPERADO: não é possível usar string como int na declaração de 'a'
// ESPERADO: tipos incompatíveis na operação '+': int e string
// ESPERADO: não é possível atribuir bool a 'c' (tipo float64)
// ESPERADO: operador '&&' exige operandos bool
// ESPERADO: operador '-' não definido para o tipo string
package main

func main() {
	var a int = "texto"
	b := 10
	s := "x"
	var c float64 = 1.5
	c = b > 2
	println(a, b+s, c, b && true, s-s)
}
