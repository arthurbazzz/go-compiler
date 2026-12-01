// Erro sintático: for com cláusulas incompletas e recurso não suportado.
// ESPERADO: esperado ';' depois da condição do for
// ESPERADO: comando 'switch' não é suportado neste subconjunto de Go
package main

func main() {
	for i := 0; i < 3 {
		println(i)
	}
	switch {
	}
}
