# Makefile do go-compiler
#
#   make            compila
#   make run        roda o compilador no arquivo FILE (padrão: demo válido)
#   make test       roda todos os casos de teste de tests/
#   make gocheck    confere com o Go oficial que os testes válidos são Go de verdade
#   make sanitize   compila com sanitizers e roda os testes
#                   (no macOS recente o ASan trava: use make sanitize SAN=undefined)
#   make leaks      procura vazamentos de memória com a ferramenta leaks do macOS
#   make clean      remove os artefatos de build

CC      = gcc
CFLAGS  = -std=c99 -Wall -Wextra -pedantic -g
# -MMD -MP geram arquivos .d com as dependências de cada .c nos .h:
# se um .h mudar, todos os .c que o incluem são recompilados.
DEPFLAGS = -MMD -MP

SRC     = $(wildcard src/*.c)
OBJ     = $(SRC:src/%.c=build/%.o)
DEP     = $(OBJ:.o=.d)
TARGET  = bin/go-compiler
FILE   ?= tests/demo/1_valido.go
SAN    ?= address,undefined

.PHONY: all run test gocheck sanitize leaks clean

all: $(TARGET)

$(TARGET): $(OBJ) | bin
	$(CC) $(CFLAGS) -o $@ $^

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

build bin:
	mkdir -p $@

run: $(TARGET)
	./$(TARGET) $(FILE)

test: $(TARGET)
	sh tests/run_tests.sh ./$(TARGET)

gocheck:
	@for f in tests/validos/*.go tests/demo/1_valido.go; do \
		if go vet "$$f" >/dev/null 2>&1; then echo "ok    $$f"; \
		else echo "FALHA $$f"; go vet "$$f"; exit 1; fi; \
	done

sanitize: clean
	$(MAKE) CFLAGS="$(CFLAGS) -fsanitize=$(SAN) -fno-omit-frame-pointer"
	sh tests/run_tests.sh ./$(TARGET)

leaks: $(TARGET)
	@for f in tests/*/*.go; do \
		leaks -quiet --atExit -- ./$(TARGET) -t "$$f" 2>&1 | grep -q ' 0 leaks' \
			&& echo "ok    $$f" || { echo "VAZA  $$f"; exit 1; }; \
	done

clean:
	rm -rf build bin

-include $(DEP)
