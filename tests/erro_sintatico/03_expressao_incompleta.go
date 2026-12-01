// Erro sintático: operador binário sem o operando da direita.
// ESPERADO: esperada expressão, encontrado ')'
package main

func main() {
	x := (1 + )
	println(x)
}
