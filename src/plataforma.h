/*
 * plataforma.h
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Funciones para que el mismo codigo funcione en Windows y Linux.
 * En Windows hay que usar Winsock (WSAStartup, closesocket) y en
 * Linux los sockets normales, asi que separamos eso aqui.
 */
#ifndef PLATAFORMA_H
#define PLATAFORMA_H

#ifdef _WIN32
    #include <winsock2.h>
    #include <windows.h>
    typedef SOCKET socket_t;
    typedef int tam_dir_t;            /* en Windows el largo de la direccion es int */
    #define SOCKET_INVALIDO INVALID_SOCKET

    typedef HANDLE hilo_t;
    typedef DWORD (WINAPI *funcion_hilo_t)(void *);
    #define FUNCION_HILO(nombre, arg) DWORD WINAPI nombre(void *arg)
    #define FIN_HILO return 0
#else
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <sys/select.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <pthread.h>
    typedef int socket_t;
    typedef socklen_t tam_dir_t;
    #define SOCKET_INVALIDO (-1)

    typedef pthread_t hilo_t;
    typedef void *(*funcion_hilo_t)(void *);
    #define FUNCION_HILO(nombre, arg) void *nombre(void *arg)
    #define FIN_HILO return NULL
#endif

/* iniciar / terminar la red (en Linux no hacen nada), 0 = todo bien */
int  red_iniciar(void);
void red_terminar(void);

/* en Windows pone la consola en UTF-8 para ver bien la enie y las tildes */
void consola_preparar(void);

void socket_cerrar(socket_t s);

/* espera datos en el socket hasta ms milisegundos (ms < 0 = sin limite)
   retorna 1 si hay datos, 0 si se acabo el tiempo, -1 si hay error */
int socket_esperar_datos(socket_t s, long ms);

/* convierte "192.168.10.2" a direccion, retorna 0 si la IP es valida */
int texto_a_ip(const char *texto, struct in_addr *ip);

/* convierte una direccion a texto (el arreglo debe tener 16 chars) */
void ip_a_texto(struct in_addr ip, char *texto);

/* milisegundos desde un punto fijo, sirve para medir tiempos */
unsigned long long tiempo_ms(void);

void crear_carpeta(const char *ruta);

int  hilo_crear(hilo_t *hilo, funcion_hilo_t funcion, void *argumento);
void hilo_esperar(hilo_t hilo);

#endif
