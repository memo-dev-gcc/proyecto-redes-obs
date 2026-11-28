/*
 * aplicacion.h
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Lo que hace el programa: recibir, mandar mensaje, chat y archivo.
 */
#ifndef APLICACION_H
#define APLICACION_H

#include "conexion.h"

#define CARPETA_RECIBIDOS "recibidos"

/* en 1 no se imprime nada (lo usan las pruebas) */
extern int modo_silencioso;

/* crc y tamano de un archivo, retorna -1 si no se pudo abrir */
int crc32_archivo(const char *ruta, uint32_t *crc, long *tamano);

/* receptor */
void ejecutar_receptor(uint16_t puerto, double perdida, double corrupcion, int detallado);
int  atender_sesion(ConexionObs *c, const char *carpeta);   /* 1 = termino con FIN */

/* emisor, retornan 0 si todo bien */
int enviar_mensaje(const char *ip, uint16_t puerto, const char *texto,
                   double perdida, double corrupcion, int detallado);
int chatear(const char *ip, uint16_t puerto, double perdida, double corrupcion, int detallado);
int enviar_archivo(const char *ip, uint16_t puerto, const char *ruta,
                   double perdida, double corrupcion, int detallado);

/* manda el archivo por una conexion ya abierta, retorna los bytes o -1 */
long mandar_archivo(ConexionObs *c, const char *ruta);

#endif
