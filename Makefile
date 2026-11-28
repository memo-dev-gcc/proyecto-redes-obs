# Makefile - proyecto OBS
# make          compila todo
# make probar   corre las pruebas
# make limpiar  borra los ejecutables

CC     = gcc
CFLAGS = -std=c99 -Wall -Wextra -O2 -Isrc

ifeq ($(OS),Windows_NT)
    EXE  = .exe
    LIBS = -lws2_32
else
    EXE    =
    LIBS   = -lpthread
    CFLAGS += -D_DEFAULT_SOURCE -D_DARWIN_C_SOURCE
endif

NUCLEO = src/plataforma.c src/protocolo.c src/conexion.c src/aplicacion.c

all: obs$(EXE) chat_tcp$(EXE) test_obs$(EXE) experimento$(EXE)

obs$(EXE): src/obs.c $(NUCLEO) src/*.h
	$(CC) $(CFLAGS) -o $@ src/obs.c $(NUCLEO) $(LIBS)

chat_tcp$(EXE): fase2_sockets/chat_tcp.c src/plataforma.c src/plataforma.h
	$(CC) $(CFLAGS) -o $@ fase2_sockets/chat_tcp.c src/plataforma.c $(LIBS)

test_obs$(EXE): pruebas/pruebas.c $(NUCLEO) src/*.h
	$(CC) $(CFLAGS) -o $@ pruebas/pruebas.c $(NUCLEO) $(LIBS)

experimento$(EXE): pruebas/experimento.c $(NUCLEO) src/*.h
	$(CC) $(CFLAGS) -o $@ pruebas/experimento.c $(NUCLEO) $(LIBS)

probar: test_obs$(EXE)
	./test_obs$(EXE)

limpiar:
	rm -f obs$(EXE) chat_tcp$(EXE) test_obs$(EXE) experimento$(EXE)

.PHONY: all probar limpiar
