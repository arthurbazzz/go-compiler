// Válido: constantes sem tipo, float64 misturado com literais inteiros,
// conversões, concatenação de strings, len e expressões booleanas.
package main

import "fmt"

const pi = 3.14159
const maximo int = 100

func area(raio float64) float64 {
	return pi * raio * raio
}

func main() {
	var r float64 = 2
	inteiro := int(area(r))
	real := float64(inteiro) / 3
	nome := "go"
	tamanho := len(nome + "lang")
	maior := tamanho > 3
	var letra rune = 'g'
	fmt.Println(inteiro, real, tamanho, maior, letra, maximo-inteiro, string(letra))
}
