// Erro léxico: string interpretada sem a aspa de fechamento na mesma linha.
// ESPERADO: string não terminada
package main

func main() {
	s := "sem fechamento
	println(s)
}
