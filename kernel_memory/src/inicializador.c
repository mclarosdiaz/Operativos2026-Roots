#include "inicializador.h"

t_list* lista_procesos_memoria;
t_list* lista_huecos;
t_list* lista_bloques;
t_list* lista_procesos_suspendidos;
pthread_mutex_t mutex_lista_procesos_suspendidos;
pthread_mutex_t mutex_lista_bloques;
pthread_mutex_t mutex_requests;
bool compactacion_por_suspencion;
void inicializar_logs(){
    mem_logger = log_create("mem.log", "Memory_LOG", 1, log_level_from_string(LOG_LEVEL));
    logex = log_create("logex.log", "LOGEX", 1, LOG_LEVEL_INFO);


    if (mem_logger == NULL || logex == NULL){
        printf("ERROR CON EL LOG DE memory");
        abort();
    }
}

void inicializar_configs(char* confg_path){
    mem_config = config_create(confg_path);

    if (mem_config == NULL){
        printf("ERROR con el memory.config");
        abort();
    }

    PUERTO_ESCUCHA = config_get_string_value(mem_config,"PUERTO_ESCUCHA");
    SEGMENT_MAX_SIZE = config_get_int_value(mem_config,"SEGMENT_MAX_SIZE");
    COMPACTION_DELAY =  config_get_int_value(mem_config,"COMPACTION_DELAY");
    INSTRUCTION_DELAY =  config_get_int_value(mem_config,"INSTRUCTION_DELAY");
    ALLOCATION_STRATEGY = config_get_string_value(mem_config,"ALLOCATION_STRATEGY");
    SCRIPTS_BASEPATH =config_get_string_value(mem_config,"SCRIPTS_BASEPATH");
    LOG_LEVEL = config_get_string_value(mem_config, "LOG_LEVEL");

}

void inicializar_kernel_memory(char* confg_path){
    inicializar_configs(confg_path);
    inicializar_logs();
    
    lista_memory_stick= list_create();
    lista_cpus = list_create();
    lista_procesos_memoria = list_create();
    lista_huecos = list_create();
    requests_en_curso = list_create();
    lista_bloques = list_create();
    lista_procesos_suspendidos  = list_create();
    
    compactacion_por_suspencion=false;
    pidCompactacion=-1;
    
    MEMORIA_TOTAL = 0;
    pthread_mutex_init(&mutex_requests, NULL);

    pthread_mutex_init(&mutex_memoria_total, NULL);

    pthread_mutex_init(&mutex_compactacion, NULL);
    pthread_mutex_init(&mutex_lista_ms, NULL);
    pthread_mutex_init(&mutex_lista_cpus, NULL);
    pthread_mutex_init(&mutex_lista_huecos, NULL);
    pthread_mutex_init(&mutex_lista_procesos_memoria, NULL);
    pthread_mutex_init(&mutex_lista_procesos_suspendidos, NULL);
    pthread_mutex_init(&mutex_lista_bloques, NULL);

    sem_init(&sem_desuspender, 0, 0);
    sem_init(&sem_desuspender_compactacion, 0, 0);
    sem_init(&sem_kill, 0, 0);


    log_info(mem_logger,"KERNEL MEMORY ON");
}