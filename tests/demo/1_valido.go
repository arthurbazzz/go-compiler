// Demonstração 1: programa válido.
// Conta os primos menores que um limite e calcula Fibonacci.
package main

import "fmt"

const limite = 20

func ehPrimo(n int) bool {
	if n < 2 {
		return false
	}
	for d := 2; d*d <= n; d++ {
		if n%d == 0 {
			return false
		}
	}
	return true
}

func fibonacci(n int) int {
	if n < 2 {
		return n
	}
	return fibonacci(n-1) + fibonacci(n-2)
}

func main() {
	primos := 0
	for i := 0; i < limite; i++ {
		if ehPrimo(i) {
			primos++
		}
	}
	media := float64(primos) / 2.0
	fmt.Println("primos menores que", limite, ":", primos, "metade:", media)
	fmt.Println("fib(10) =", fibonacci(10))
}
