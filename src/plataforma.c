/*
 * plataforma.c
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Implementacion de plataforma.h (Windows / Linux).
 */
#include <stdio.h>
#include <string.h>
#include "plataforma.h"

#ifdef _WIN32
    #include <direct.h>      /* _mkdir */
#else
    #include <sys/stat.h>    /* mkdir */
    #include <time.h>        /* clock_gettime */
#endif

int red_iniciar(void)
{
#ifdef _WIN32
    WSADATA datos;
    return WSAStartup(MAKEWORD(2, 2), &datos);   /* Winsock 2.2 */
#else
    return 0;
#endif
}

void red_terminar(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

void consola_preparar(void)
{
#ifdef _WIN32
    /* solo la salida: si tambien se cambia la entrada, en algunos
       Windows fgets falla al escribir la enie */
    SetConsoleOutputCP(65001);    /* 65001 = UTF-8 */
#endif
}

void socket_cerrar(socket_t s)
{
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
}

int socket_esperar_datos(socket_t s, long ms)
{
    fd_set conjunto;
    struct timeval espera;
    int r;

    FD_ZERO(&conjunto);
    FD_SET(s, &conjunto);

    if (ms < 0) {
        r = select((int)s + 1, &conjunto, NULL, NULL, NULL);
    } else {
        espera.tv_sec = ms / 1000;
        espera.tv_usec = (ms % 1000) * 1000;
        r = select((int)s + 1, &conjunto, NULL, NULL, &espera);
    }
    if (r > 0)
        return 1;
    if (r == 0)
        return 0;
    return -1;
}

int texto_a_ip(const char *texto, struct in_addr *ip)
{
    int a, b, c, d;
    char basura;

    /* revisamos que tenga la forma a.b.c.d con numeros de 0 a 255 */
    if (sscanf(texto, "%d.%d.%d.%d%c", &a, &b, &c, &d, &basura) != 4)
        return -1;
    if (a < 0 || a > 255 || b < 0 || b > 255 || c < 0 || c > 255 || d < 0 || d > 255)
        return -1;

    ip->s_addr = inet_addr(texto);
    return 0;
}

void ip_a_texto(struct in_addr ip, char *texto)
{
    /* inet_ntoa existe tanto en Windows como en Linux */
    strncpy(texto, inet_ntoa(ip), 15);
    texto[15] = '\0';
}

unsigned long long tiempo_ms(void)
{
#ifdef _WIN32
    return GetTickCount();     /* ms desde que se prendio la PC */
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long long)t.tv_sec * 1000ULL + (unsigned long long)(t.tv_nsec / 1000000);
#endif
}

void crear_carpeta(const char *ruta)
{
    /* si ya existe da error, pero no importa */
#ifdef _WIN32
    _mkdir(ruta);
#else
    mkdir(ruta, 0755);
#endif
}

int hilo_crear(hilo_t *hilo, funcion_hilo_t funcion, void *argumento)
{
#ifdef _WIN32
    *hilo = CreateThread(NULL, 0, funcion, argumento, 0, NULL);
    return *hilo == NULL ? -1 : 0;
#else
    return pthread_create(hilo, NULL, funcion, argumento);
#endif
}

void hilo_esperar(hilo_t hilo)
{
#ifdef _WIN32
    WaitForSingleObject(hilo, INFINITE);
    CloseHandle(hilo);
#else
    pthread_join(hilo, NULL);
#endif
}
