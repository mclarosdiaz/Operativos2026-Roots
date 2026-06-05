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

    t_proceso* proceso_inicial = crear_proceso(archivo_procesoInicial);
    
    if(strcmp(PLANIFICATION_ALGORITHM, "CMP")== 0){
        for(int j=0; j<list_size(lista_colasMulti); j++){
            colas_multiNivel* cola = list_get(lista_colasMulti, j);
            if(cola->prioridad == proceso_inicial->prioridad){
                pthread_mutex_lock(&cola->mutex);
                queue_push(cola->cola, proceso_inicial);
                pthread_mutex_unlock(&cola->mutex);
            }
        }
    }else{
        pthread_mutex_lock(&mutex_cola_new);
        queue_push(cola_new, proceso_inicial);
        pthread_mutex_unlock(&mutex_cola_new);
     }
    
    pthread_mutex_lock(&mutex_lista_proceso);
    list_add(lista_procesos,proceso_inicial);
    pthread_mutex_unlock(&mutex_lista_proceso);
    
    sem_post(&sem_new);
    
    fd_memoria = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    if (fd_memoria == -1) {
        log_error(kernel_log, "No se pudo conectar con Kernel Memory");
        exit(EXIT_FAILURE);
    }
    
    t_paquete *paquete = crear_paquete(KERNEL_SCHEDULER);
    int hola = 1;
    agregar_a_paquete(paquete, &hola, sizeof(int));
    enviar_paquete(paquete, fd_memoria);
    eliminar_paquete(paquete);
    log_info(kernel_log, "PASE CREAR CONEXION KERNEL MEMORY");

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
    pthread_detach(hilo_aceptador);

    pthread_t hilo_memoria;
    if(pthread_create(&hilo_memoria, NULL,(void *)atender_memory, NULL)){
        log_error(kernel_log, "No se pudo crear el hilo aceptador");
        free(fd_server_ptr);
        exit(EXIT_FAILURE);
    }
    pthread_detach(hilo_memoria);

    pthread_t hilo_planiL;
    pthread_create(&hilo_planiL, NULL, (void*) planificar_largo, NULL);
    pthread_detach(hilo_planiL);
    
    pthread_t hilo_planiM;
    pthread_create(&hilo_planiM, NULL, (void*) planificar_medio, NULL);
    pthread_detach(hilo_planiM);

    pthread_t hilo_planiC;
    pthread_create(&hilo_planiC, NULL, (void*) planificar_corto, NULL);
    pthread_join(hilo_planiC,NULL);
    
    return 0;
}
