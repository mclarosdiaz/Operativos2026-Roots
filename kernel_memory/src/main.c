#include "main.h"
#include "atender.h"
#include "inicializador.h"

int fd_server;
char *PUERTO_ESCUCHA;
char *LOG_LEVEL;
int SEGMENT_MAX_SIZE;
int COMPACTION_DELAY;
int INSTRUCTION_DELAY;
char *ALLOCATION_STRATEGY;
char *SCRIPTS_BASEPATH;
bool EN_FUNCIONAMIENTO = true;
t_log *mem_logger;
t_log *logex;
t_config *mem_config;
sem_t sem_respuesta_kernel;

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("PASAR ARGUMENTOS");
        exit(EXIT_FAILURE);
    }
    

    char *archivo_config = argv[1];
    char *config = armar_path_completo("/home/utnso/so-deploy/so-deploy/tp-2026-1c-Roots/kernel_memory/config", archivo_config);
    //printf("HOLA");
    sem_init(&sem_respuesta_kernel,0,0);
    inicializar_kernel_memory(config);

    log_info(mem_logger, "PUERTO_ESCUCHA = %s", PUERTO_ESCUCHA);

    log_info(mem_logger, "Inicio Socket server");
    fd_server = iniciar_servidor(PUERTO_ESCUCHA, mem_logger, "ESCUCHA INICIALIZADO");

    int *fd_server_ptr = malloc(sizeof(int));
    *fd_server_ptr = fd_server;
    pthread_t desuspender_p;
    pthread_create(&desuspender_p, NULL, (void*)desuspender_proceso, NULL);
    pthread_detach(desuspender_p);
    pthread_t hilo_aceptador;
    pthread_create(&hilo_aceptador, NULL, (void*)aceptar_conexiones, fd_server_ptr);
    pthread_join(hilo_aceptador, NULL);
    free(fd_server_ptr);
    sem_wait(&sem_kill);
    log_info(mem_logger, "KERNEL MEMORY OFF");
    list_destroy_and_destroy_elements(lista_bloques,free);
    list_destroy_and_destroy_elements(lista_memory_stick,free);
    list_destroy_and_destroy_elements(lista_cpus,free);
    list_destroy_and_destroy_elements(lista_procesos_memoria,eliminar_proceso) ;
    list_destroy_and_destroy_elements(lista_huecos,destroy_hueco) ;
    list_destroy_and_destroy_elements(requests_en_curso,free) ;
    list_destroy_and_destroy_elements(lista_procesos_suspendidos,eliminar_proceso);
    config_destroy(mem_config);
    //log_destroy(mem_logger);
    log_destroy(logex);
    free(config);
    //free(archivo_config);

    return 0;
}