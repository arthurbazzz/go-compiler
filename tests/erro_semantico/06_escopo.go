// Erro semântico: variáveis usadas fora do escopo em que foram declaradas.
// ESPERADO: 'interna' não declarado
// ESPERADO: 'i' não declarado
// ESPERADO: 'cond' não declarado
package main

func main() {
	if true {
		interna := 5
		println(interna)
	}
	for i := 0; i < 3; i++ {
		println(i)
	}
	if cond := 1; cond > 0 {
		println(cond)
	}
	println(interna, i, cond)
}
