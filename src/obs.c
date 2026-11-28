/*
 * obs.c
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Programa principal de OBS.
 *   obs recibir
 *   obs mensaje <ip> "texto"
 *   obs chat <ip>
 *   obs archivo <ip> <ruta>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "aplicacion.h"

void ayuda(void)
{
    printf("OBS v1 - protocolo propio sobre UDP\n\n");
    printf("Uso:\n");
    printf("  obs recibir\n");
    printf("  obs mensaje <ip> \"texto\"\n");
    printf("  obs chat <ip>\n");
    printf("  obs archivo <ip> <ruta>\n\n");
    printf("Opciones (van antes del comando):\n");
    printf("  -p N    puerto UDP (por defecto %d)\n", PUERTO_POR_DEFECTO);
    printf("  -l P    perdida simulada, ej: -l 0.1 = 10%%\n");
    printf("  -c P    corrupcion simulada\n");
    printf("  -v      mostrar cada paquete\n");
}

int main(int argc, char *argv[])
{
    int puerto = PUERTO_POR_DEFECTO;
    double perdida = 0, corrupcion = 0;
    int detallado = 0;
    int i = 1, r = 0;
    char *comando;

    consola_preparar();
    srand((unsigned)time(NULL));

    // primero leemos las opciones
    while (i < argc && argv[i][0] == '-') {
        if (strcmp(argv[i], "-v") == 0) {
            detallado = 1;
            i++;
        } else if (i + 1 < argc && strcmp(argv[i], "-p") == 0) {
            puerto = atoi(argv[i + 1]);
            i += 2;
        } else if (i + 1 < argc && strcmp(argv[i], "-l") == 0) {
            perdida = atof(argv[i + 1]);
            i += 2;
        } else if (i + 1 < argc && strcmp(argv[i], "-c") == 0) {
            corrupcion = atof(argv[i + 1]);
            i += 2;
        } else {
            printf("Opcion no valida: %s\n\n", argv[i]);
            ayuda();
            return 1;
        }
    }

    if (puerto < 1 || puerto > 65535) {
        printf("El puerto tiene que estar entre 1 y 65535\n");
        return 1;
    }
    if (perdida < 0 || perdida > 1 || corrupcion < 0 || corrupcion > 1) {
        printf("La perdida y la corrupcion van de 0 a 1\n");
        return 1;
    }
    if (i >= argc) {
        ayuda();
        return 1;
    }

    if (red_iniciar() != 0) {
        printf("ERROR: no se pudo iniciar Winsock\n");
        return 1;
    }

    // lo que queda es el comando y sus datos
    comando = argv[i];
    argc -= i;
    argv += i;

    if (strcmp(comando, "recibir") == 0 && argc == 1)
        ejecutar_receptor(puerto, perdida, corrupcion, detallado);
    else if (strcmp(comando, "mensaje") == 0 && argc == 3)
        r = enviar_mensaje(argv[1], puerto, argv[2], perdida, corrupcion, detallado);
    else if (strcmp(comando, "chat") == 0 && argc == 2)
        r = chatear(argv[1], puerto, perdida, corrupcion, detallado);
    else if (strcmp(comando, "archivo") == 0 && argc == 3)
        r = enviar_archivo(argv[1], puerto, argv[2], perdida, corrupcion, detallado);
    else if (strcmp(comando, "mensaje") == 0 && argc > 3) {
        printf("Si el mensaje tiene espacios ponlo entre comillas\n");
        r = 1;
    } else {
        ayuda();
        r = 1;
    }

    red_terminar();
    return r == 0 ? 0 : 1;
}
