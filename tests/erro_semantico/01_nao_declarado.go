// Erro semântico: uso de variável e função não declaradas.
// ESPERADO: 'y' não declarado
// ESPERADO: função 'calcula' não declarada
// ESPERADO: 'z' não declarado
package main

func main() {
	x := 1
	y = x + 1
	calcula(x)
	println(z)
}
