/*
 * chat_tcp.c
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Fase 2: chat usando sockets TCP.
 *
 *   chat_tcp servidor
 *   chat_tcp cliente <ip>
 *
 * Se usa un hilo para recibir mientras el usuario escribe.
 * TCP es un flujo de bytes (no respeta los "mensajes"), por eso cada
 * mensaje termina en '\n' y el que recibe junta los bytes hasta el '\n'.
 */
#include <stdio.h>
#include <string.h>
#include "plataforma.h"

#ifndef _WIN32
#include <signal.h>
#endif

#define PUERTO_CHAT 6000

static volatile int saliendo = 0;    // 1 cuando nosotros escribimos /salir

// hilo aparte: muestra todo lo que llega, una linea a la vez
static FUNCION_HILO(recibir_mensajes, argumento)
{
    socket_t s = *(socket_t *)argumento;
    char buffer[512];
    char linea[1025];
    int largo = 0, n, i;

    while ((n = (int)recv(s, buffer, sizeof(buffer), 0)) > 0) {
        for (i = 0; i < n; i++) {
            if (buffer[i] == '\n' || largo == (int)sizeof(linea) - 1) {
                linea[largo] = '\0';
                printf("\r[Otro] %s\n> ", linea);
                fflush(stdout);
                largo = 0;
                if (buffer[i] == '\n')
                    continue;
            }
            linea[largo++] = buffer[i];
        }
    }
    // recv devuelve 0 cuando la otra PC cierra la conexion
    if (!saliendo) {
        printf("\n[La otra PC cerro la conexion, escribe /salir]\n");
        fflush(stdout);
    }
    FIN_HILO;
}

static void conversar(socket_t s)
{
    hilo_t hilo;
    char linea[1024];

    if (hilo_crear(&hilo, recibir_mensajes, &s) != 0) {
        printf("ERROR: no se pudo crear el hilo\n");
        socket_cerrar(s);
        return;
    }
    printf("Escribe y presiona Enter. Escribe /salir para terminar.\n> ");
    fflush(stdout);

    while (fgets(linea, sizeof(linea) - 1, stdin) != NULL) {
        size_t n = strlen(linea);
        while (n > 0 && (linea[n - 1] == '\n' || linea[n - 1] == '\r'))
            linea[--n] = '\0';
        if (strcmp(linea, "/salir") == 0)
            break;
        if (n > 0) {
            linea[n++] = '\n';                   // fin del mensaje
            if (send(s, linea, (int)n, 0) < 0) {
                printf("ERROR: no se pudo enviar, la conexion se corto\n");
                break;
            }
        }
        printf("> ");
        fflush(stdout);
    }
    // shutdown(s, 2) corta la conexion en los dos sentidos
    // (SHUT_RDWR en Linux, SD_BOTH en Windows) y el recv del hilo termina
    saliendo = 1;
    shutdown(s, 2);
    hilo_esperar(hilo);
    socket_cerrar(s);
}

static int servidor(void)
{
    struct sockaddr_in direccion, cliente;
    tam_dir_t tam = sizeof(cliente);
    socket_t s, conexion;
    int si = 1;
    char ip[16];

    s = socket(AF_INET, SOCK_STREAM, 0);                       // 1. socket
    if (s == SOCKET_INVALIDO) {
        printf("ERROR: no se pudo crear el socket\n");
        return 1;
    }
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&si, sizeof(si));

    memset(&direccion, 0, sizeof(direccion));
    direccion.sin_family = AF_INET;
    direccion.sin_addr.s_addr = htonl(INADDR_ANY);  // todas las interfaces
    direccion.sin_port = htons(PUERTO_CHAT);
    if (bind(s, (struct sockaddr *)&direccion, sizeof(direccion)) != 0) {  // 2. bind
        printf("ERROR: no se pudo usar el puerto TCP %d\n", PUERTO_CHAT);
        socket_cerrar(s);
        return 1;
    }
    listen(s, 1);                                              // 3. listen
    printf("Servidor esperando en el puerto TCP %d ...\n", PUERTO_CHAT);

    conexion = accept(s, (struct sockaddr *)&cliente, &tam);   // 4. accept
    if (conexion == SOCKET_INVALIDO) {
        printf("ERROR: fallo accept\n");
        socket_cerrar(s);
        return 1;
    }
    ip_a_texto(cliente.sin_addr, ip);
    printf("Conectado con %s\n", ip);
    conversar(conexion);
    socket_cerrar(s);
    return 0;
}

static int cliente(const char *ip)
{
    struct sockaddr_in direccion;
    socket_t s;

    memset(&direccion, 0, sizeof(direccion));
    direccion.sin_family = AF_INET;
    direccion.sin_port = htons(PUERTO_CHAT);
    if (texto_a_ip(ip, &direccion.sin_addr) != 0) {
        printf("ERROR: la IP '%s' no es valida\n", ip);
        return 1;
    }

    s = socket(AF_INET, SOCK_STREAM, 0);                       // 1. socket
    if (s == SOCKET_INVALIDO) {
        printf("ERROR: no se pudo crear el socket\n");
        return 1;
    }
    printf("Conectando a %s:%d ...\n", ip, PUERTO_CHAT);
    if (connect(s, (struct sockaddr *)&direccion, sizeof(direccion)) != 0) {  // 2. connect
        printf("ERROR: no se pudo conectar (servidor encendido? firewall?)\n");
        socket_cerrar(s);
        return 1;
    }
    printf("Conectado.\n");
    conversar(s);
    return 0;
}

int main(int argc, char *argv[])
{
    int r = 1;

#ifndef _WIN32
    // en Linux si escribes en un socket cerrado el programa se cae (SIGPIPE)
    signal(SIGPIPE, SIG_IGN);
#endif
    consola_preparar();
    if (red_iniciar() != 0) {
        printf("ERROR: no se pudo iniciar la red\n");
        return 1;
    }
    if (argc == 2 && strcmp(argv[1], "servidor") == 0)
        r = servidor();
    else if (argc == 3 && strcmp(argv[1], "cliente") == 0)
        r = cliente(argv[2]);
    else
        printf("Uso:\n  chat_tcp servidor\n  chat_tcp cliente <ip_del_servidor>\n");
    red_terminar();
    return r;
}
