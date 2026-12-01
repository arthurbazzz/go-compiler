// Válido: declarações de variáveis, constantes, atribuições e expressões aritméticas.
package main

import "fmt"

var contador int

const limite = 10

func main() {
	var a int = 5
	var b, c int
	b = a * 2
	c = b - a + limite
	x := a + b*c
	y := (a + b) * c
	contador += 1
	contador++
	fmt.Println(a, b, c, x, y, contador)
}
