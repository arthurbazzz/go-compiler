// Válido: funções com parâmetros e retorno, recursão e chamada de uma
// função declarada depois de quem a usa.
package main

import "fmt"

func main() {
	fmt.Println(fatorial(5))
	fmt.Println(soma(2, 3), media(4.0, 5.0))
	saudacao("Go")
}

func fatorial(n int) int {
	if n <= 1 {
		return 1
	}
	return n * fatorial(n-1)
}

func soma(a, b int) int {
	return a + b
}

func media(x float64, y float64) float64 {
	return (x + y) / 2
}

func saudacao(nome string) {
	println("olá, " + nome)
}
