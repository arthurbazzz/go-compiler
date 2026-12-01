// Erro semântico: break e continue fora de um laço.
// ESPERADO: 'break' fora de um laço for
// ESPERADO: 'continue' fora de um laço for
package main

func main() {
	x := 1
	if x > 0 {
		break
	}
	continue
}
