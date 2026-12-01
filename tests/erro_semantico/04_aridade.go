// Erro semântico: número e tipos de argumentos em chamadas.
// ESPERADO: número errado de argumentos na chamada de 'soma': esperado 2, recebido 3
// ESPERADO: número errado de argumentos na chamada de 'dobro': esperado 1, recebido 0
// ESPERADO: argumento 2 de 'soma': não é possível usar string como int
// ESPERADO: len espera 1 argumento, recebido 2
package main

func soma(a int, b int) int { return a + b }
func dobro(n int) int { return n * 2 }

func main() {
	println(soma(1, 2, 3))
	println(dobro())
	println(soma(1, "dois"))
	println(len("a", "b"))
}
