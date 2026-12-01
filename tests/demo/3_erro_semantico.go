// Demonstração 3: erros semânticos.
// ESPERADO: não é possível usar string como int na declaração de 'idade'
// ESPERADO: número errado de argumentos na chamada de 'soma': esperado 2, recebido 3
// ESPERADO: 'resultado' não declarado
// ESPERADO: 'idade' redeclarado neste escopo
// ESPERADO: condição do if deve ser bool, mas é int
package main

import "fmt"

func soma(a int, b int) int {
	return a + b
}

func main() {
	var idade int = "vinte"
	total := soma(1, 2, 3)
	resultado = total * 2
	var idade int
	if total {
		fmt.Println(idade)
	}
}
