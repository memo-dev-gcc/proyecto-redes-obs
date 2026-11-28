/*
 * experimento.c
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Manda un archivo de 100 KB con distintas perdidas simuladas y mide
 * tiempo y retransmisiones. Los datos se guardan en resultados.csv
 * para hacer las tablas y graficos del informe.
 *
 *   experimento          (todo en la misma PC)
 *   experimento <ip>     (en la otra PC: obs recibir)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "aplicacion.h"

#define TAMANO (100 * 1024)
#define VECES 3

double tasas[] = {0.0, 0.05, 0.10, 0.15, 0.20, 0.30};
int num_tasas = 6;

ConexionObs rx;

FUNCION_HILO(hilo_receptor, arg)
{
    (void)arg;
    conexion_aceptar(&rx);
    if (atender_sesion(&rx, "experimento_recibidos"))
        conexion_esperar_cierre(&rx);
    conexion_liberar(&rx);
    FIN_HILO;
}

int main(int argc, char *argv[])
{
    FILE *f, *csv;
    int i, t, vez;
    const char *ip = "127.0.0.1";
    int local = 1;

    if (argc > 1) {
        ip = argv[1];
        local = 0;
    }
    consola_preparar();
    red_iniciar();
    srand((unsigned)time(NULL));
    modo_silencioso = 1;

    f = fopen("muestra.bin", "wb");
    csv = fopen("resultados.csv", "w");
    if (f == NULL || csv == NULL) {
        printf("ERROR: no se pudieron crear los archivos\n");
        return 1;
    }
    for (i = 0; i < TAMANO; i++)
        fputc(rand() % 256, f);
    fclose(f);

    fprintf(csv, "perdida,vez,segundos,KBps,paquetes,retransmisiones,eficiencia\n");
    printf("perdida  vez  segundos     KB/s  retrans  eficiencia\n");

    for (t = 0; t < num_tasas; t++) {
        for (vez = 1; vez <= VECES; vez++) {
            ConexionObs tx;
            hilo_t hilo;
            uint16_t puerto = PUERTO_POR_DEFECTO;
            unsigned long long inicio;
            double seg, velocidad, eficiencia;

            if (local) {
                conexion_abrir(&rx, 0, tasas[t], 0, 0);
                puerto = conexion_puerto_local(&rx);
                hilo_crear(&hilo, hilo_receptor, NULL);
            }
            conexion_abrir(&tx, 0, tasas[t], 0, 0);

            inicio = tiempo_ms();
            if (conexion_conectar(&tx, ip, puerto) != 0 || mandar_archivo(&tx, "muestra.bin") < 0) {
                printf("ERROR en la transferencia\n");
                return 1;
            }
            conexion_cerrar(&tx);
            seg = (tiempo_ms() - inicio) / 1000.0;
            if (local)
                hilo_esperar(hilo);

            velocidad = TAMANO / 1024.0 / seg;
            // eficiencia = datos utiles / todo lo que salio a la red
            eficiencia = 100.0 * TAMANO / tx.est.bytes_enviados;

            printf("%5.0f%%  %3d  %8.3f  %7.1f  %7lu  %9.1f%%\n", tasas[t] * 100, vez,
                   seg, velocidad, tx.est.retransmisiones, eficiencia);
            fprintf(csv, "%.0f,%d,%.3f,%.1f,%lu,%lu,%.1f\n", tasas[t] * 100, vez, seg,
                    velocidad, tx.est.enviados - tx.est.retransmisiones,
                    tx.est.retransmisiones, eficiencia);
        }
    }
    fclose(csv);
    remove("muestra.bin");
    printf("\nGuardado en resultados.csv\n");
    red_terminar();
    return 0;
}
