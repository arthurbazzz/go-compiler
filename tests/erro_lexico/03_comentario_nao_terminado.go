// Erro léxico: comentário de bloco que nunca fecha.
// ESPERADO: comentário de bloco não terminado
package main

func main() {
	println(1)
}

/* este comentário não fecha
