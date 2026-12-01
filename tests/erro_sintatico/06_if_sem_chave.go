// Erro sintático: if sem bloco entre chaves.
// ESPERADO: esperado '{' para abrir o bloco do if, encontrado 'println'
package main

func main() {
	x := 1
	if x > 0 println(x)
}
