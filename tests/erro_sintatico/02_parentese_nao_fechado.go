// Erro sintático: parêntese aberto e nunca fechado.
// ESPERADO: esperado ')' para fechar a expressão entre parênteses, encontrado nova linha
package main

func main() {
	x := (1 + 2*3
	println(x)
}
