/*
 * conexion.h
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Envio confiable sobre UDP.
 * - saludo de 3 pasos: SYN, SYN_ACK, ACK
 * - parada y espera: se manda un paquete y se espera su ACK,
 *   si no llega en 300 ms se vuelve a mandar
 * - si el CRC sale mal el paquete se descarta
 *
 * Tambien se puede simular perdida y corrupcion para las pruebas.
 */
#ifndef CONEXION_H
#define CONEXION_H

#include "plataforma.h"
#include "protocolo.h"

#define TIEMPO_ESPERA_MS 300   /* tiempo que se espera un ACK antes de reenviar */
#define MAX_REINTENTOS   15    /* despues de esto nos rendimos */

/* despues del FIN el receptor sigue respondiendo un rato por si se
   perdio el ultimo ACK (como el TIME_WAIT de TCP) */
#define ESPERA_CIERRE_MS (TIEMPO_ESPERA_MS * MAX_REINTENTOS)

/* si la PC conectada no manda nada en este tiempo y otra PC quiere
   conectarse, suponemos que la primera se desconecto */
#define SILENCIO_MAXIMO_MS 2000

typedef struct {
    unsigned long enviados;
    unsigned long retransmisiones;
    unsigned long perdidos;        /* perdidos a proposito (simulados) */
    unsigned long danados;         /* danados a proposito (simulados) */
    unsigned long descartados;     /* llegaron con CRC malo */
    unsigned long duplicados;
    unsigned long bytes_enviados;
} Estadisticas;

typedef struct {
    socket_t sock;
    struct sockaddr_in par;    /* IP y puerto de la otra PC */
    int hay_par;
    double perdida;            /* probabilidad de perder un envio (0 a 1) */
    double corrupcion;         /* probabilidad de danar un envio (0 a 1) */
    int detallado;             /* 1 = mostrar cada paquete */
    uint32_t sec_envio;        /* siguiente secuencia que mandamos */
    uint32_t sec_esperada;     /* siguiente secuencia que esperamos */
    unsigned long long ultimo_contacto;
    int hay_nuevo;             /* llego un SYN de otra PC mientras atendiamos */
    struct sockaddr_in nuevo;
    Estadisticas est;
} ConexionObs;

/* puerto 0 = el sistema elige uno libre. Retorna 0 si todo bien */
int conexion_abrir(ConexionObs *c, uint16_t puerto, double perdida,
                   double corrupcion, int detallado);
uint16_t conexion_puerto_local(ConexionObs *c);
void conexion_liberar(ConexionObs *c);   /* cierra sin mandar FIN */

/* emisor: retornan 0 si todo bien, -1 si fallo */
int conexion_conectar(ConexionObs *c, const char *ip, uint16_t puerto);
int conexion_enviar(ConexionObs *c, uint8_t tipo, const void *datos, uint16_t longitud);
int conexion_cerrar(ConexionObs *c);     /* manda FIN y cierra */

/* receptor */
void conexion_aceptar(ConexionObs *c);
int  conexion_recibir(ConexionObs *c, Paquete *p);   /* 0 = la otra PC se fue */
void conexion_esperar_cierre(ConexionObs *c);

void estadisticas_imprimir(Estadisticas *e);

#endif
