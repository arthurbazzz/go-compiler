// Erro sintático: declarações malformadas, com recuperação entre elas.
// ESPERADO: esperado identificador na declaração var, encontrado '='
// ESPERADO: esperado ';' ou nova linha depois do comando, encontrado 'y'
// ESPERADO: esperada declaração (func, var, const ou import) no nível do pacote
package main

func main() {
	var = 5
	x := 1 y := 2
	println(x)
}

x := 3
