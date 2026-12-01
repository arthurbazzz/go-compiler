// Erro semântico: condições de if e for precisam ser bool.
// ESPERADO: condição do if deve ser bool, mas é int
// ESPERADO: condição do for deve ser bool, mas é string
package main

func main() {
	n := 10
	if n {
		println(n)
	}
	for "sempre" {
		println(n)
	}
}
