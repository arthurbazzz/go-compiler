// Erro semântico: Go rejeita variável local e import não usados.
// ESPERADO: variável 'temp' declarada e não usada
// ESPERADO: pacote 'fmt' importado e não usado
package main

import "fmt"

func main() {
	temp := 42
	x := 1
	println(x)
}
