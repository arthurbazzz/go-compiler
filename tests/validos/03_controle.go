// Válido: if/else if/else, as três formas de for, break, continue e
// escopos aninhados com sombreamento.
package main

import "fmt"

func classifica(n int) string {
	if n < 0 {
		return "negativo"
	} else if n == 0 {
		return "zero"
	} else {
		return "positivo"
	}
}

func main() {
	total := 0
	for i := 0; i < 10; i++ {
		if i%2 == 0 {
			continue
		}
		total += i
	}

	n := 3
	for n > 0 {
		n--
	}

	for {
		total = total - 1
		if total < 20 {
			break
		}
	}

	x := 1
	{
		x := "sombra" // novo escopo: esconde o x de fora
		fmt.Println(x)
	}
	if y := x * 2; y > 1 && !(y == 3) {
		fmt.Println(y)
	}
	fmt.Println(total, n, x, classifica(-5), classifica(0), classifica(7))
}
