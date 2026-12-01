// Erro semântico: redeclaração no mesmo escopo (variável, função e parâmetro).
// ESPERADO: 'x' redeclarado neste escopo (declaração anterior na linha 11)
// ESPERADO: 'soma' redeclarado neste escopo
// ESPERADO: nenhuma variável nova à esquerda de ':='
package main

func soma(a int) int { return a }
func soma(b int) int { return b }

func main() {
	var x int = 1
	var x string = "a"
	x := 2
	println(x, soma(1))
}
