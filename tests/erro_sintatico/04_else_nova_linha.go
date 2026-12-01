// Erro sintático: em Go o else precisa ficar na mesma linha do '}'
// (o lexer insere ';' depois do '}' no fim da linha).
// ESPERADO: palavra reservada 'else' inesperada no início de um comando
package main

func main() {
	x := 1
	if x > 0 {
		println(x)
	}
	else {
		println(0)
	}
}
