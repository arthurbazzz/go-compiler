// Erro semântico: problemas de retorno.
// ESPERADO: função 'positivo' termina sem 'return'
// ESPERADO: não é possível retornar string como int na função 'numero'
// ESPERADO: função 'nada' não retorna valor, mas o return tem 1 valor(es)
// ESPERADO: chamada de 'nada' não retorna valor e foi usada como valor
// ESPERADO: return sem valor na função 'texto'
package main

func positivo(n int) bool {
	if n > 0 {
		return true
	}
}

func numero() int {
	return "um"
}

func nada() {
	return 1
}

func texto() string {
	return
}

func main() {
	x := nada()
	println(positivo(1), numero(), x, texto())
}
