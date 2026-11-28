/*
 * aplicacion.c
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "aplicacion.h"

int modo_silencioso = 0;

static void mostrar(const char *formato, ...)
{
    va_list args;
    if (modo_silencioso)
        return;
    va_start(args, formato);
    vprintf(formato, args);
    va_end(args);
    fflush(stdout);
}

int crc32_archivo(const char *ruta, uint32_t *crc, long *tamano)
{
    uint8_t buf[4096];
    size_t n;
    FILE *f = fopen(ruta, "rb");

    if (f == NULL)
        return -1;
    *crc = 0;
    *tamano = 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        *crc = crc32_actualizar(*crc, buf, n);
        *tamano += n;
    }
    fclose(f);
    return 0;
}

static void barra_progreso(long actual, long total)
{
    int i, porcentaje = 100;

    if (modo_silencioso)
        return;
    if (total > 0)
        porcentaje = (int)(actual * 100.0 / total);
    printf("\r  [");
    for (i = 0; i < 25; i++)
        putchar(i < porcentaje / 4 ? '#' : '.');
    printf("] %3d%%", porcentaje);
    fflush(stdout);
}

/* "C:\Users\ana\foto.jpg" -> "foto.jpg"
   tambien sirve para que no nos manden "../../algo" */
static const char *solo_nombre(const char *ruta)
{
    const char *nombre = ruta;
    int i;
    for (i = 0; ruta[i] != '\0'; i++)
        if (ruta[i] == '/' || ruta[i] == '\\')
            nombre = &ruta[i + 1];
    return nombre;
}

/* ========================= RECEPTOR ========================= */

int atender_sesion(ConexionObs *c, const char *carpeta)
{
    Paquete p;
    FILE *archivo = NULL;
    char ruta[MAX_DATOS + 100];
    char ip[16];
    long tamano = 0, llevamos = 0;
    uint32_t crc_esperado = 0;
    int cada = 0;

    ip_a_texto(c->par.sin_addr, ip);

    while (1) {
        if (!conexion_recibir(c, &p)) {
            mostrar("\n  La otra PC dejo de responder\n");
            if (archivo != NULL) {
                fclose(archivo);
                mostrar("  %s quedo incompleto\n", ruta);
            }
            return 0;
        }

        if (p.tipo == TIPO_MENSAJE) {
            mostrar("[%s] %.*s\n", ip, (int)p.longitud, (char *)p.datos);
        }
        else if (p.tipo == TIPO_ARCHIVO_INFO) {
            /* llega asi: nombre|tamano|crc */
            char texto[MAX_DATOS + 1];
            char *barra1, *barra2;

            memcpy(texto, p.datos, p.longitud);
            texto[p.longitud] = '\0';
            barra2 = strrchr(texto, '|');
            if (barra2 == NULL)
                continue;
            *barra2 = '\0';
            barra1 = strrchr(texto, '|');
            if (barra1 == NULL)
                continue;
            *barra1 = '\0';
            tamano = atol(barra1 + 1);
            crc_esperado = (uint32_t)strtoul(barra2 + 1, NULL, 16);

            if (archivo != NULL) {      /* el anterior no se termino */
                fclose(archivo);
                mostrar("\n  %s quedo incompleto\n", ruta);
            }
            crear_carpeta(carpeta);
            snprintf(ruta, sizeof(ruta), "%s/%s", carpeta, solo_nombre(texto));
            archivo = fopen(ruta, "wb");
            if (archivo == NULL) {
                mostrar("ERROR: no se pudo crear %s\n", ruta);
                continue;
            }
            llevamos = 0;
            cada = 0;
            mostrar("Recibiendo %s (%ld bytes)\n", solo_nombre(texto), tamano);
            if (tamano == 0) {
                fclose(archivo);
                archivo = NULL;
                mostrar("  Guardado en %s\n", ruta);
            }
        }
        else if (p.tipo == TIPO_ARCHIVO_DATOS && archivo != NULL) {
            fwrite(p.datos, 1, p.longitud, archivo);
            llevamos += p.longitud;
            if (++cada % 20 == 0 || llevamos >= tamano)
                barra_progreso(llevamos, tamano);

            if (llevamos >= tamano) {
                uint32_t crc;
                long tam;
                fclose(archivo);
                archivo = NULL;
                crc32_archivo(ruta, &crc, &tam);
                if (crc == crc_esperado)
                    mostrar("\n  Guardado en %s, CRC correcto\n", ruta);
                else
                    mostrar("\n  Guardado en %s pero el CRC NO coincide\n", ruta);
            }
        }
        else if (p.tipo == TIPO_FIN) {
            if (archivo != NULL) {
                fclose(archivo);
                mostrar("\n  Llego FIN pero %s quedo incompleto\n", ruta);
            }
            return 1;
        }
    }
}

void ejecutar_receptor(uint16_t puerto, double perdida, double corrupcion, int detallado)
{
    ConexionObs c;
    char ip[16];

    if (conexion_abrir(&c, puerto, perdida, corrupcion, detallado) != 0)
        return;
    printf("Esperando conexiones en el puerto UDP %u (Ctrl+C para salir)\n", (unsigned)puerto);

    while (1) {
        conexion_aceptar(&c);
        ip_a_texto(c.par.sin_addr, ip);
        printf("\n>> Se conecto %s\n", ip);
        fflush(stdout);

        if (atender_sesion(&c, CARPETA_RECIBIDOS))
            conexion_esperar_cierre(&c);

        printf(">> Fin de la sesion. ");
        estadisticas_imprimir(&c.est);
        fflush(stdout);
        memset(&c.est, 0, sizeof(c.est));
    }
}

/* ========================= EMISOR ========================= */

static int conectar(ConexionObs *c, const char *ip, uint16_t puerto,
                    double perdida, double corrupcion, int detallado)
{
    if (conexion_abrir(c, 0, perdida, corrupcion, detallado) != 0)
        return -1;
    mostrar("Conectando con %s ...\n", ip);
    if (conexion_conectar(c, ip, puerto) != 0) {
        printf("ERROR: %s no responde. Revisar el cable, la IP, el firewall\n"
               "y que en la otra PC este corriendo 'obs recibir'\n", ip);
        conexion_liberar(c);
        return -1;
    }
    mostrar("Conectado\n");
    return 0;
}

int enviar_mensaje(const char *ip, uint16_t puerto, const char *texto,
                   double perdida, double corrupcion, int detallado)
{
    ConexionObs c;
    int n = strlen(texto);

    if (n > MAX_DATOS) {
        printf("El mensaje es muy largo, solo se mandan %d caracteres\n", MAX_DATOS);
        n = MAX_DATOS;
    }
    if (conectar(&c, ip, puerto, perdida, corrupcion, detallado) != 0)
        return -1;

    if (detallado) {
        /* para ver como queda la trama en bytes */
        Paquete p;
        uint8_t trama[TAM_MAX_TRAMA];
        paquete_armar(&p, TIPO_MENSAJE, c.sec_envio, texto, n);
        mostrar_trama(trama, paquete_a_bytes(&p, trama));
    }
    if (conexion_enviar(&c, TIPO_MENSAJE, texto, n) != 0) {
        conexion_liberar(&c);
        return -1;
    }
    mostrar("Mensaje entregado\n");
    return conexion_cerrar(&c);
}

int chatear(const char *ip, uint16_t puerto, double perdida, double corrupcion, int detallado)
{
    ConexionObs c;
    char linea[MAX_DATOS + 2];
    int n;

    if (conectar(&c, ip, puerto, perdida, corrupcion, detallado) != 0)
        return -1;
    printf("Escribe tus mensajes (/salir para terminar)\n");

    while (1) {
        printf("> ");
        fflush(stdout);
        if (fgets(linea, sizeof(linea), stdin) == NULL)
            break;
        linea[strcspn(linea, "\r\n")] = '\0';     /* quitar el enter */
        if (strcmp(linea, "/salir") == 0)
            break;
        n = strlen(linea);
        if (n > 0 && conexion_enviar(&c, TIPO_MENSAJE, linea, n) != 0) {
            conexion_liberar(&c);
            return -1;
        }
    }
    conexion_cerrar(&c);
    printf("Chat terminado. ");
    estadisticas_imprimir(&c.est);
    return 0;
}

long mandar_archivo(ConexionObs *c, const char *ruta)
{
    uint8_t pedazo[MAX_DATOS];
    char info[MAX_DATOS];
    uint32_t crc;
    long tamano, enviados = 0;
    int n, cada = 0;
    FILE *f;

    if (crc32_archivo(ruta, &crc, &tamano) != 0) {
        printf("ERROR: no se puede abrir %s\n", ruta);
        return -1;
    }

    /* primero mandamos nombre|tamano|crc */
    snprintf(info, sizeof(info), "%s|%ld|%08lx", solo_nombre(ruta), tamano, (unsigned long)crc);
    if (conexion_enviar(c, TIPO_ARCHIVO_INFO, info, strlen(info)) != 0)
        return -1;

    /* y despues el archivo en pedazos de 1024 bytes */
    f = fopen(ruta, "rb");
    if (f == NULL)
        return -1;
    while ((n = fread(pedazo, 1, sizeof(pedazo), f)) > 0) {
        if (conexion_enviar(c, TIPO_ARCHIVO_DATOS, pedazo, n) != 0) {
            fclose(f);
            return -1;
        }
        enviados += n;
        if (!c->detallado && (++cada % 20 == 0 || enviados == tamano))
            barra_progreso(enviados, tamano);
    }
    fclose(f);
    return tamano;
}

int enviar_archivo(const char *ip, uint16_t puerto, const char *ruta,
                   double perdida, double corrupcion, int detallado)
{
    ConexionObs c;
    unsigned long long inicio;
    double segundos;
    long bytes;
    FILE *f = fopen(ruta, "rb");

    if (f == NULL) {               /* revisamos antes de conectarnos */
        printf("ERROR: no existe el archivo %s\n", ruta);
        return -1;
    }
    fclose(f);

    if (conectar(&c, ip, puerto, perdida, corrupcion, detallado) != 0)
        return -1;

    inicio = tiempo_ms();
    bytes = mandar_archivo(&c, ruta);
    if (bytes < 0) {
        conexion_liberar(&c);
        return -1;
    }
    if (conexion_cerrar(&c) != 0)
        return -1;
    segundos = (tiempo_ms() - inicio) / 1000.0;
    if (segundos < 0.001)
        segundos = 0.001;

    printf("\nListo: %ld bytes en %.2f s (%.1f KB/s)\n", bytes, segundos, bytes / 1024.0 / segundos);
    estadisticas_imprimir(&c.est);
    return 0;
}
