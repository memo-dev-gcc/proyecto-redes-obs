/*
 * pruebas.c
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Pruebas del protocolo. La de transferencia se hace en la misma
 * PC (127.0.0.1) con el receptor en otro hilo.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aplicacion.h"

int total = 0, fallas = 0;

void verificar(int ok, const char *que)
{
    total++;
    if (ok)
        printf("  [OK]    %s\n", que);
    else {
        printf("  [FALLA] %s\n", que);
        fallas++;
    }
}

void prueba_trama(void)
{
    Paquete p, q;
    uint8_t trama[TAM_MAX_TRAMA];
    const char *texto = "Hola Arequipa";
    int n, i, detectados = 0;

    // valor de prueba que sale en todas las tablas de CRC-32
    verificar(crc32_calcular((uint8_t *)"123456789", 9) == 0xCBF43926,
              "CRC-32 de \"123456789\" = CBF43926");

    paquete_armar(&p, TIPO_MENSAJE, 42, texto, strlen(texto));
    n = paquete_a_bytes(&p, trama);
    verificar(n == 14 + (int)strlen(texto), "la trama mide 14 + datos");
    verificar(paquete_desde_bytes(trama, n, &q) == TRAMA_OK &&
              q.tipo == TIPO_MENSAJE && q.secuencia == 42 &&
              memcmp(q.datos, texto, q.longitud) == 0,
              "se arma y se vuelve a leer igual");

    // cambiamos un bit en cada posicion, el CRC tiene que darse cuenta
    for (i = 0; i < n; i++) {
        trama[i] ^= 1;
        if (paquete_desde_bytes(trama, n, &q) != TRAMA_OK)
            detectados++;
        trama[i] ^= 1;
    }
    verificar(detectados == n, "se detecta un error en cualquier byte");

    verificar(paquete_desde_bytes((uint8_t *)"GET / HTTP/1.1\r\n\r\n", 18, &q) == TRAMA_AJENA,
              "se rechaza algo que no es OBS");
}

/* receptor en otro hilo */
ConexionObs rx;

FUNCION_HILO(hilo_receptor, arg)
{
    (void)arg;
    conexion_aceptar(&rx);
    if (atender_sesion(&rx, "prueba_recibidos"))
        conexion_esperar_cierre(&rx);
    conexion_liberar(&rx);
    FIN_HILO;
}

void prueba_transferencia(double perdida, double corrupcion)
{
    ConexionObs tx;
    hilo_t hilo;
    FILE *f;
    uint32_t crc1 = 0, crc2 = 0;
    long tam1 = 0, tam2 = 0;
    int i, ok;

    f = fopen("prueba.bin", "wb");
    if (f == NULL) {
        verificar(0, "crear archivo de prueba");
        return;
    }
    for (i = 0; i < 20000; i++)
        fputc(rand() % 256, f);
    fclose(f);

    conexion_abrir(&rx, 0, perdida, corrupcion, 0);
    hilo_crear(&hilo, hilo_receptor, NULL);

    conexion_abrir(&tx, 0, perdida, corrupcion, 0);
    ok = conexion_conectar(&tx, "127.0.0.1", conexion_puerto_local(&rx)) == 0 &&
         mandar_archivo(&tx, "prueba.bin") == 20000 &&
         conexion_cerrar(&tx) == 0;
    hilo_esperar(hilo);

    crc32_archivo("prueba.bin", &crc1, &tam1);
    crc32_archivo("prueba_recibidos/prueba.bin", &crc2, &tam2);
    verificar(ok && crc1 == crc2 && tam1 == tam2, "el archivo llego identico");
    printf("          retransmisiones: %lu\n", tx.est.retransmisiones);

    remove("prueba.bin");
    remove("prueba_recibidos/prueba.bin");
}

int main(void)
{
    consola_preparar();
    red_iniciar();
    modo_silencioso = 1;

    printf("Trama y CRC:\n");
    prueba_trama();

    printf("Transferencia sin perdidas:\n");
    prueba_transferencia(0, 0);

    printf("Transferencia con 15%% de perdida y 5%% de corrupcion:\n");
    prueba_transferencia(0.15, 0.05);

    printf("\n%d de %d pruebas bien\n", total - fallas, total);
    red_terminar();
    return fallas > 0;
}
