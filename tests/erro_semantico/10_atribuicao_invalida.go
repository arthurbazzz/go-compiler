// Erro semântico: alvos de atribuição inválidos e expressões sem efeito.
// ESPERADO: não é possível atribuir à constante 'limite'
// ESPERADO: operador '++' exige variável numérica (recebeu string)
// ESPERADO: 'x' não é uma função
// ESPERADO: expressão avaliada mas não usada
// ESPERADO: divisão por zero
package main

const limite = 10

func main() {
	limite = 20
	s := "a"
	s++
	x := 1
	x()
	x + 1
	println(s, x/0)
}
