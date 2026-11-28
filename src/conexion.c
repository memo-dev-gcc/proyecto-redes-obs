/*
 * conexion.c
 * Proyecto final - Redes de Computadoras
 * Integrantes: ________________________
 *
 * Implementacion del envio confiable (ver conexion.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "conexion.h"

/* numero al azar entre 0 y 1 para simular el canal malo */
static double azar(void)
{
    return rand() / (RAND_MAX + 1.0);
}

/* cuantos ms faltan para llegar a limite (0 si ya paso) */
static long ms_restantes(unsigned long long limite)
{
    unsigned long long ahora = tiempo_ms();
    if (ahora >= limite)
        return 0;
    return (long)(limite - ahora);
}

static int misma_pc(struct sockaddr_in *a, struct sockaddr_in *b)
{
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

static void enviar_trama(ConexionObs *c, Paquete *p)
{
    uint8_t trama[TAM_MAX_TRAMA];
    size_t n = paquete_a_bytes(p, trama);
    const char *nota = "";

    c->est.enviados++;
    c->est.bytes_enviados += n;

    if (azar() < c->perdida) {
        /* hacemos como que se perdio: no se manda nada */
        c->est.perdidos++;
        if (c->detallado)
            printf("   -> %s sec=%lu (PERDIDO a proposito)\n", nombre_tipo(p->tipo),
                   (unsigned long)p->secuencia);
        return;
    }
    if (azar() < c->corrupcion) {
        trama[rand() % n] ^= 0xFF;     /* cambiamos un byte cualquiera */
        c->est.danados++;
        nota = " (DANADO a proposito)";
    }
    if (c->detallado)
        printf("   -> %s sec=%lu %uB%s\n", nombre_tipo(p->tipo),
               (unsigned long)p->secuencia, (unsigned)p->longitud, nota);

    sendto(c->sock, (const char *)trama, (int)n, 0,
           (struct sockaddr *)&c->par, sizeof(c->par));
}

static void enviar_control(ConexionObs *c, uint8_t tipo, uint32_t sec)
{
    Paquete p;
    paquete_armar(&p, tipo, sec, NULL, 0);
    enviar_trama(c, &p);
}

/* espera una trama valida hasta ms milisegundos (-1 = sin limite)
   retorna 1 si llego, 0 si se acabo el tiempo */
static int recibir_trama(ConexionObs *c, Paquete *p, struct sockaddr_in *origen, long ms)
{
    uint8_t trama[TAM_MAX_TRAMA + 1];
    unsigned long long fin = tiempo_ms() + (ms > 0 ? ms : 0);
    long falta = ms;
    tam_dir_t tam;
    int n, r;

    while (1) {
        if (ms >= 0) {
            falta = ms_restantes(fin);
            if (falta == 0)
                return 0;
        }
        if (socket_esperar_datos(c->sock, falta) <= 0)
            continue;

        tam = sizeof(*origen);
        n = (int)recvfrom(c->sock, (char *)trama, sizeof(trama), 0,
                          (struct sockaddr *)origen, &tam);
        if (n < 0)
            continue;   /* en Windows pasa si la otra PC aun no escucha */

        r = paquete_desde_bytes(trama, n, p);
        if (r != TRAMA_OK) {
            c->est.descartados++;
            if (c->detallado)
                printf("   <- trama descartada: %s\n", descripcion_error(r));
            continue;
        }
        if (c->detallado)
            printf("   <- %s sec=%lu %uB\n", nombre_tipo(p->tipo),
                   (unsigned long)p->secuencia, (unsigned)p->longitud);
        return 1;
    }
}

int conexion_abrir(ConexionObs *c, uint16_t puerto, double perdida,
                   double corrupcion, int detallado)
{
    struct sockaddr_in local;

    memset(c, 0, sizeof(*c));
    c->perdida = perdida;
    c->corrupcion = corrupcion;
    c->detallado = detallado;

    c->sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (c->sock == SOCKET_INVALIDO) {
        printf("ERROR: no se pudo crear el socket\n");
        return -1;
    }
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = htons(puerto);
    if (bind(c->sock, (struct sockaddr *)&local, sizeof(local)) != 0) {
        printf("ERROR: el puerto UDP %u esta ocupado\n", (unsigned)puerto);
        socket_cerrar(c->sock);
        return -1;
    }
    return 0;
}

uint16_t conexion_puerto_local(ConexionObs *c)
{
    struct sockaddr_in local;
    tam_dir_t tam = sizeof(local);
    getsockname(c->sock, (struct sockaddr *)&local, &tam);
    return ntohs(local.sin_port);
}

void conexion_liberar(ConexionObs *c)
{
    socket_cerrar(c->sock);
}

/* ------------------------- EMISOR ------------------------- */

int conexion_conectar(ConexionObs *c, const char *ip, uint16_t puerto)
{
    Paquete resp;
    struct sockaddr_in origen;
    int intento;

    memset(&c->par, 0, sizeof(c->par));
    c->par.sin_family = AF_INET;
    c->par.sin_port = htons(puerto);
    if (texto_a_ip(ip, &c->par.sin_addr) != 0) {
        printf("ERROR: la IP '%s' no es valida\n", ip);
        return -1;
    }
    c->hay_par = 1;

    for (intento = 0; intento < MAX_REINTENTOS; intento++) {
        if (intento > 0)
            c->est.retransmisiones++;
        enviar_control(c, TIPO_SYN, 0);                         /* 1. SYN */

        while (recibir_trama(c, &resp, &origen, TIEMPO_ESPERA_MS)) {
            if (resp.tipo == TIPO_SYN_ACK && misma_pc(&origen, &c->par)) {  /* 2. SYN_ACK */
                enviar_control(c, TIPO_ACK, 0);                 /* 3. ACK */
                return 0;
            }
        }
    }
    c->hay_par = 0;
    return -1;
}

int conexion_enviar(ConexionObs *c, uint8_t tipo, const void *datos, uint16_t longitud)
{
    Paquete p, resp;
    struct sockaddr_in origen;
    int intento;
    long falta;

    paquete_armar(&p, tipo, c->sec_envio, datos, longitud);

    for (intento = 0; intento < MAX_REINTENTOS; intento++) {
        unsigned long long limite = tiempo_ms() + TIEMPO_ESPERA_MS;
        if (intento > 0)
            c->est.retransmisiones++;
        enviar_trama(c, &p);

        /* esperamos el ACK de este paquete. Si llega otra cosa la
           ignoramos y seguimos esperando lo que queda del tiempo */
        while ((falta = ms_restantes(limite)) > 0) {
            if (!recibir_trama(c, &resp, &origen, falta))
                break;
            if (!misma_pc(&origen, &c->par))
                continue;
            if (resp.tipo == TIPO_ACK && resp.secuencia == c->sec_envio) {
                c->sec_envio++;
                return 0;
            }
            if (resp.tipo == TIPO_SYN_ACK)   /* no le llego nuestro ACK del saludo */
                enviar_control(c, TIPO_ACK, 0);
        }
    }
    printf("ERROR: no llego el ACK del paquete %lu, se agotaron los reintentos\n",
           (unsigned long)c->sec_envio);
    return -1;
}

int conexion_cerrar(ConexionObs *c)
{
    int r = 0;
    if (c->hay_par)
        r = conexion_enviar(c, TIPO_FIN, NULL, 0);
    socket_cerrar(c->sock);
    return r;
}

/* ------------------------- RECEPTOR ------------------------- */

static void empezar_sesion(ConexionObs *c, struct sockaddr_in *origen)
{
    c->par = *origen;
    c->hay_par = 1;
    c->sec_esperada = 0;
    c->ultimo_contacto = tiempo_ms();
    enviar_control(c, TIPO_SYN_ACK, 0);
}

void conexion_aceptar(ConexionObs *c)
{
    Paquete p;
    struct sockaddr_in origen;

    if (c->hay_nuevo) {      /* ya habia llegado un SYN antes */
        c->hay_nuevo = 0;
        empezar_sesion(c, &c->nuevo);
        return;
    }
    while (1) {
        recibir_trama(c, &p, &origen, -1);
        if (p.tipo == TIPO_SYN) {
            empezar_sesion(c, &origen);
            return;
        }
    }
}

int conexion_recibir(ConexionObs *c, Paquete *p)
{
    struct sockaddr_in origen;

    while (1) {
        recibir_trama(c, p, &origen, -1);

        if (!misma_pc(&origen, &c->par)) {
            /* es otra PC. Si quiere conectarse y la nuestra ya no
               manda nada hace rato, la damos por desconectada */
            if (p->tipo == TIPO_SYN && tiempo_ms() - c->ultimo_contacto > SILENCIO_MAXIMO_MS) {
                c->hay_nuevo = 1;
                c->nuevo = origen;
                return 0;
            }
            continue;
        }
        c->ultimo_contacto = tiempo_ms();

        if (p->tipo == TIPO_SYN) {        /* se perdio nuestro SYN_ACK */
            enviar_control(c, TIPO_SYN_ACK, 0);
            continue;
        }
        if (p->tipo == TIPO_ACK || p->tipo == TIPO_SYN_ACK)
            continue;

        /* confirmamos siempre, aunque sea repetido (quiza se perdio el ACK) */
        enviar_control(c, TIPO_ACK, p->secuencia);

        if (p->secuencia == c->sec_esperada) {
            c->sec_esperada++;
            return 1;
        }
        c->est.duplicados++;
    }
}

/* despues del FIN seguimos contestando un rato por si el emisor no
   recibio nuestro ultimo ACK y vuelve a mandar el FIN */
void conexion_esperar_cierre(ConexionObs *c)
{
    unsigned long long limite = tiempo_ms() + ESPERA_CIERRE_MS;
    Paquete p;
    struct sockaddr_in origen;

    long falta;

    while ((falta = ms_restantes(limite)) > 0) {
        if (!recibir_trama(c, &p, &origen, falta))
            break;
        if (misma_pc(&origen, &c->par)) {
            if (p.tipo != TIPO_ACK && p.tipo != TIPO_SYN && p.tipo != TIPO_SYN_ACK)
                enviar_control(c, TIPO_ACK, p.secuencia);
        } else if (p.tipo == TIPO_SYN) {
            c->hay_nuevo = 1;          /* otra PC, la atendemos despues */
            c->nuevo = origen;
            return;
        }
    }
}

void estadisticas_imprimir(Estadisticas *e)
{
    printf("enviados=%lu retransmisiones=%lu perdidos=%lu danados=%lu "
           "descartados=%lu duplicados=%lu\n", e->enviados, e->retransmisiones,
           e->perdidos, e->danados, e->descartados, e->duplicados);
}
