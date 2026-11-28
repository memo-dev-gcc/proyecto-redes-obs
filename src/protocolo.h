/*
 * protocolo.h
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Definicion de la trama de nuestro protocolo OBS.
 *
 * Formato (cabecera de 14 bytes):
 *
 *   | 'O' 'B' | ver | tipo | secuencia | longitud | crc32 | datos... |
 *   |  2 B    | 1 B | 1 B  |   4 B     |   2 B    |  4 B  | 0-1024 B |
 *
 * Los numeros van en big-endian (orden de red).
 * El crc32 se calcula con el campo crc en 0.
 */
#ifndef PROTOCOLO_H
#define PROTOCOLO_H

#include <stddef.h>
#include <stdint.h>

#define OBS_VERSION         1
#define TAM_CABECERA        14
#define MAX_DATOS           1024
#define TAM_MAX_TRAMA       (TAM_CABECERA + MAX_DATOS)
#define PUERTO_POR_DEFECTO  5050

/* tipos de paquete */
typedef enum {
    TIPO_SYN           = 1,  /* quiero conectarme                  */
    TIPO_SYN_ACK       = 2,  /* acepto la conexion                 */
    TIPO_ACK           = 3,  /* recibi bien el paquete N           */
    TIPO_MENSAJE       = 4,  /* texto                              */
    TIPO_ARCHIVO_INFO  = 5,  /* datos del archivo: nombre|tamano|crc */
    TIPO_ARCHIVO_DATOS = 6,  /* un pedazo del archivo              */
    TIPO_FIN           = 7   /* termine, cierro la conexion        */
} TipoPaquete;

/* paquete ya decodificado */
typedef struct {
    uint8_t  tipo;
    uint32_t secuencia;
    uint16_t longitud;
    uint8_t  datos[MAX_DATOS];
} Paquete;

/* resultado al decodificar una trama que llego */
typedef enum {
    TRAMA_OK = 0,
    TRAMA_CORTA,       /* menos de 14 bytes o mas del maximo */
    TRAMA_AJENA,       /* no empieza con "OB"                */
    TRAMA_VERSION,     /* version distinta                   */
    TRAMA_LONGITUD,    /* el campo longitud no coincide      */
    TRAMA_CRC          /* crc incorrecto, llego danada       */
} ResultadoTrama;

/* CRC-32 (mismo polinomio que Ethernet, ZIP y PNG) */
uint32_t crc32_actualizar(uint32_t crc, const uint8_t *datos, size_t n);
uint32_t crc32_calcular(const uint8_t *datos, size_t n);

void paquete_armar(Paquete *p, uint8_t tipo, uint32_t secuencia,
                   const void *datos, uint16_t longitud);

/* paquete -> bytes, retorna el tamano de la trama */
size_t paquete_a_bytes(const Paquete *p, uint8_t *trama);

/* bytes -> paquete, retorna TRAMA_OK o el error */
ResultadoTrama paquete_desde_bytes(const uint8_t *trama, size_t n, Paquete *p);

const char *nombre_tipo(uint8_t tipo);
const char *descripcion_error(ResultadoTrama r);

/* imprime la trama en hexadecimal (cabecera y primeros datos) */
void mostrar_trama(const uint8_t *trama, size_t n);

#endif
