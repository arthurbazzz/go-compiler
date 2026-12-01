// Válido: atribuição múltipla, ':=' redeclarando parte das variáveis,
// variável global usada dentro de função e grupos var/const.
package main

import "fmt"

var global = 1

var (
	nome  string = "grupo"
	ativo bool
)

const (
	um   = 1
	dois = 2
)

func main() {
	a, b := um, dois
	a, b = b, a
	c, a := 3, 4 // ':=' com pelo menos uma variável nova
	global = global + a + b + c
	ativo = !ativo
	fmt.Println(global, nome, ativo)
}
