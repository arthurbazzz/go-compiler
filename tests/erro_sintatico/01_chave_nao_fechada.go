// Erro sintático: bloco da função sem '}'.
// ESPERADO: esperado '}' para fechar o bloco, encontrado fim do arquivo
package main

func main() {
	x := 1
	if x > 0 {
		println(x)
	}
