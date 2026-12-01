// Demonstração 2: erros léxicos e sintáticos.
// ESPERADO: caractere inválido '@'
// ESPERADO: string não terminada
// ESPERADO: esperado ')' para fechar a chamada de função, encontrado nova linha
package main

func main() {
	total := 10 @ 5
	nome := "sem fechar
	if total > 5 {
		println(total
	}
}
