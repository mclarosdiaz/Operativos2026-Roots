#include <utils/hello.h>
#include <inicializador.h>
#include <utiles.h>

#ifndef UTILS
#define UTILS

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

char *armar_path_completo(const char *path_scripts, const char *filename)
{

    size_t len = strlen(path_scripts) + 1 + strlen(filename) + 1;
    char *path_completo = malloc(len);

    strcpy(path_completo, path_scripts);
    strcat(path_completo, "/");
    strcat(path_completo, filename);

    return path_completo;
}
typedef struct
{
    int fd_cliente;
    op_code tipo;
} t_cliente_args;

void *atender_clientes(void *arg)
{
    t_cliente_args *c_args = (t_cliente_args *)arg;
    int fd_cliente = c_args->fd_cliente;
    op_code tipo_cliente = c_args->tipo;
    free(arg);
    switch (tipo_cliente)
    {
        case CPU:
        {
            //TODO
            //manejar_CPU(fd_cliente)
            break;
        }
        case MEMORY_STICK:
        {
            //TODO
            //manejar_memory_stick(fd_cliente)
            break;
        }
        case KERNEL_SCHEDULER:
        {
            //TODO
            //manejar_KERNEL_SCHEDULER(fd_cliente)
            break;
        }
        case SWAP:
        {
            //TODO
            //manejar_SWAP(fd_cliente)
            break;
        }
        default:
        {
            log_error(mem_logger, "tipo de cliente desconocido");
            close(fd_cliente);
            return NULL;
        }
    }
    return NULL;
}
void *aceptar_conexiones(void *arg)
{

    int fd_servidor = *(int *)arg;
    free(arg);
    log_info(mem_logger, "Iniciando hilo aceptador con fd: %d", fd_servidor);
    while (1)
    {
        int fd_cliente = accept(fd_servidor, NULL, NULL);
        if (fd_cliente == -1)
        {
            log_error(mem_logger, "Error en accept()");
            continue;
        }
        t_paquete *paquete = recibir_paquete(fd_cliente);
        if (!paquete)
        {
            log_error(mem_logger, "Error recibiendo tipo de cliente");
            close(fd_cliente);
            continue;
        }
        t_cliente_args *c_args_aux = malloc(sizeof(t_cliente_args));
        c_args_aux->fd_cliente = fd_cliente;
        c_args_aux->tipo = paquete->cod_op;
        eliminar_paquete(paquete);

        pthread_t hilo_atendedor;
        pthread_create(&hilo_atendedor, NULL, atender_clientes, c_args_aux);
        pthread_detach(hilo_atendedor);
    }
}
#endif

extern int fd_server;

extern char *PUERTO_ESCUCHA;
extern char *LOG_LEVEL;
extern int SEGMENT_MAX_SIZE;
extern int *COMPACTION_DELAY;
extern int *INSTRUCTION_DELAY;
extern char *ALLOCATION_STRATEGY;
extern char *SCRIPTS_BASEPATH;
extern t_log *mem_logger;
extern t_log *logex;
extern t_config *mem_config;
