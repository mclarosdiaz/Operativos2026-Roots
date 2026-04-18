#include "../headers/main.h"
#include "../headers/inicializar.h"
#include "../headers/atender.h"
#include "../headers/planificadores.h"
#include "../headers/algoritmos.h"

int fd_server;
int fd_memoria;

int main(int argc, char* argv[]) {
    
    if (argc <3){ 
        printf("PASAR ARGUMENTOS"); 
        exit(EXIT_FAILURE); 
    } 

    char* archivo_config = argv[1]; 
    char* archivo_procesoInicial = argv[2];
    char* config = armar_path_completo("/home/utnso/tp-2026-1c-Roots/kernel_scheduler/config", archivo_config); 

    inicializar_kernel(config);

    t_proceso* proceso_inicial = crear_proceso(archivo_procesoInicial); // tengo q agrgear el tamaño como parametro
    queue_push(cola_new, proceso_inicial);

    fd_memoria = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    if (fd_memoria == -1) {
        log_error(kernel_log, "No se pudo conectar con Kernel Memory");
        exit(EXIT_FAILURE);
    }

    log_info(kernel_log, "## Conectado a Kernel Memory");

    fd_server = iniciar_servidor(PUERTO_ESCUCHA, kernel_log, "ESCUCHA INICIALIZADO");
    log_info(kernel_log, "Termine de inicializar"); 

    int* fd_server_ptr = malloc(sizeof(int));
    *fd_server_ptr = fd_server;

    pthread_t hilo_aceptador;
    if(pthread_create(&hilo_aceptador, NULL, aceptar_conexiones, fd_server_ptr) != 0){
        log_error(kernel_log, "No se pudo crear el hilo aceptador");
        free(fd_server_ptr);
        exit(EXIT_FAILURE);
    }
    pthread_join(hilo_aceptador, NULL);

    pthread_t hilo_memoria;
    if(pthread_create(&hilo_memoria, NULL,(void *)atender_memory, NULL)){
        log_error(kernel_log, "No se pudo crear el hilo aceptador");
        free(fd_server_ptr);
        exit(EXIT_FAILURE);
    }
    pthread_detach(hilo_memoria);

    return 0;
}
