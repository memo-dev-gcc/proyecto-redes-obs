/*
 * protocolo.c
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Armar y leer tramas OBS, y calculo del CRC-32.
 */
#include <stdio.h>
#include <string.h>
#include "protocolo.h"

/* CRC-32 bit a bit con el polinomio 0xEDB88320 (el de Ethernet)
   para probar: crc32("123456789") = 0xCBF43926 */
uint32_t crc32_actualizar(uint32_t crc, const uint8_t *datos, size_t n)
{
    size_t i;
    int bit;

    crc = ~crc;                              /* empieza en 0xFFFFFFFF */
    for (i = 0; i < n; i++) {
        crc ^= datos[i];
        for (bit = 0; bit < 8; bit++) {
            if (crc & 1)
                crc = (crc >> 1) ^ 0xEDB88320u;
            else
                crc = crc >> 1;
        }
    }
    return ~crc;
}

uint32_t crc32_calcular(const uint8_t *datos, size_t n)
{
    return crc32_actualizar(0, datos, n);
}

/* escribir y leer numeros en big-endian, byte por byte para que
   funcione igual en cualquier computadora */
static void escribir_u16(uint8_t *b, uint16_t v)
{
    b[0] = (uint8_t)(v >> 8);
    b[1] = (uint8_t)v;
}

static void escribir_u32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)(v >> 24);
    b[1] = (uint8_t)(v >> 16);
    b[2] = (uint8_t)(v >> 8);
    b[3] = (uint8_t)v;
}

static uint16_t leer_u16(const uint8_t *b)
{
    return (uint16_t)((b[0] << 8) | b[1]);
}

static uint32_t leer_u32(const uint8_t *b)
{
    return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) |
           ((uint32_t)b[2] << 8)  |  (uint32_t)b[3];
}

void paquete_armar(Paquete *p, uint8_t tipo, uint32_t secuencia,
                   const void *datos, uint16_t longitud)
{
    if (longitud > MAX_DATOS)
        longitud = MAX_DATOS;
    p->tipo = tipo;
    p->secuencia = secuencia;
    p->longitud = longitud;
    if (longitud > 0)
        memcpy(p->datos, datos, longitud);
}

static void escribir_cabecera(uint8_t *t, uint8_t tipo, uint32_t secuencia,
                              uint16_t longitud, uint32_t crc)
{
    t[0] = 'O';
    t[1] = 'B';
    t[2] = OBS_VERSION;
    t[3] = tipo;
    escribir_u32(&t[4], secuencia);
    escribir_u16(&t[8], longitud);
    escribir_u32(&t[10], crc);
}

size_t paquete_a_bytes(const Paquete *p, uint8_t *trama)
{
    size_t total = TAM_CABECERA + p->longitud;
    uint32_t crc;

    /* primero la cabecera con crc = 0 y los datos */
    escribir_cabecera(trama, p->tipo, p->secuencia, p->longitud, 0);
    memcpy(trama + TAM_CABECERA, p->datos, p->longitud);

    /* despues se calcula el crc de todo y se pone en su lugar */
    crc = crc32_calcular(trama, total);
    escribir_u32(&trama[10], crc);
    return total;
}

ResultadoTrama paquete_desde_bytes(const uint8_t *trama, size_t n, Paquete *p)
{
    uint8_t copia[TAM_MAX_TRAMA];
    uint16_t longitud;
    uint32_t crc_recibido, crc_calculado;

    if (n < TAM_CABECERA || n > TAM_MAX_TRAMA)
        return TRAMA_CORTA;
    if (trama[0] != 'O' || trama[1] != 'B')
        return TRAMA_AJENA;
    if (trama[2] != OBS_VERSION)
        return TRAMA_VERSION;

    longitud = leer_u16(&trama[8]);
    if ((size_t)longitud != n - TAM_CABECERA)
        return TRAMA_LONGITUD;

    /* se vuelve a calcular el crc con el campo en 0, igual que el emisor */
    crc_recibido = leer_u32(&trama[10]);
    memcpy(copia, trama, n);
    escribir_u32(&copia[10], 0);
    crc_calculado = crc32_calcular(copia, n);
    if (crc_calculado != crc_recibido)
        return TRAMA_CRC;

    p->tipo = trama[3];
    p->secuencia = leer_u32(&trama[4]);
    p->longitud = longitud;
    memcpy(p->datos, trama + TAM_CABECERA, longitud);
    return TRAMA_OK;
}

const char *nombre_tipo(uint8_t tipo)
{
    switch (tipo) {
    case TIPO_SYN:           return "SYN";
    case TIPO_SYN_ACK:       return "SYN_ACK";
    case TIPO_ACK:           return "ACK";
    case TIPO_MENSAJE:       return "MENSAJE";
    case TIPO_ARCHIVO_INFO:  return "ARCHIVO_INFO";
    case TIPO_ARCHIVO_DATOS: return "ARCHIVO_DATOS";
    case TIPO_FIN:           return "FIN";
    default:                 return "DESCONOCIDO";
    }
}

const char *descripcion_error(ResultadoTrama r)
{
    switch (r) {
    case TRAMA_OK:       return "correcta";
    case TRAMA_CORTA:    return "tamano invalido";
    case TRAMA_AJENA:    return "no es una trama OBS";
    case TRAMA_VERSION:  return "version no soportada";
    case TRAMA_LONGITUD: return "la longitud no coincide";
    case TRAMA_CRC:      return "CRC incorrecto, la trama llego danada";
    default:             return "error desconocido";
    }
}

void mostrar_trama(const uint8_t *trama, size_t n)
{
    size_t i;

    printf("CABECERA: ");
    for (i = 0; i < TAM_CABECERA && i < n; i++)
        printf("%02X ", trama[i]);
    printf("\nDATOS:    ");
    for (i = TAM_CABECERA; i < n && i < TAM_CABECERA + 16; i++)
        printf("%02X ", trama[i]);
    if (n > TAM_CABECERA + 16)
        printf("...");
    printf("\n");
}
