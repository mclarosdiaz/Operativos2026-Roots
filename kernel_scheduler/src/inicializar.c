#include "../headers/inicializar.h"

t_log *kernel_log;

t_config *kernel_config;

char *PUERTO_ESCUCHA;
char *IP_MEMORIA;
char *PUERTO_MEMORIA;
char *LOG_LEVEL;
char *PLANIFICATION_ALGORITHM;
char **QUEUES_ALGORITHMS;
int RR_QUANTUM;
bool QUEUE_PREEMPTION;
double SUSPENSION_TIMEOUT;

void inicializar_logs()
{
    kernel_log = log_create("kernel.log", "KERNEL_LOG", 1, LOG_LEVEL_INFO);

    if (kernel_log == NULL)
    {
        log_error(kernel_log, "ERROR CON EL LOG DE KERNEL");
        exit(EXIT_FAILURE);
    }
    return;
}

void inicializar_configs(char *confg_path)
{
    kernel_config = config_create(confg_path);

    if (kernel_config == NULL)
    {
        log_error(kernel_log, "ERROR con el kernel.config");
        exit(EXIT_FAILURE);
    }

    PUERTO_ESCUCHA = config_get_string_value(kernel_config, "PUERTO_ESCUCHA");
    IP_MEMORIA = config_get_string_value(kernel_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(kernel_config, "PUERTO_MEMORIA");
    LOG_LEVEL = config_get_string_value(kernel_config, "LOG_LEVEL");
    PLANIFICATION_ALGORITHM = config_get_string_value(kernel_config, "PLANIFICATION_ALGORITHM");
    QUEUES_ALGORITHMS = config_get_array_value(kernel_config, "QUEUES_ALGORITHMS");
    RR_QUANTUM = config_get_int_value(kernel_config, "RR_QUANTUM");
    char* premt = config_get_string_value(kernel_config, "QUEUE_PREEMPTION");
    if(strcmp(premt,"TRUE")){
        QUEUE_PREEMPTION=true;
    }
    else{
        QUEUE_PREEMPTION=false;
    }
    SUSPENSION_TIMEOUT = config_get_double_value(kernel_config, "SUSPENSION_TIMEOUT");

    return;
}

void inicializar_kernel(char *confg_path)
{
    inicializar_logs();
    inicializar_configs(confg_path);
    log_info(kernel_log, "inincialoce configs en logs");


    pthread_mutex_init(&mutex_lista_cpu, NULL);
    pthread_mutex_init(&mutex_lista_io, NULL);
    pthread_mutex_init(&mutex_lista_proceso, NULL);
    pthread_mutex_init(&mutex_id_io, NULL);
    pthread_mutex_init(&mutex_pid, NULL);
    pthread_mutex_init(&mutex_lista_mutex, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_block, NULL);
    pthread_mutex_init(&mutex_cola_new, NULL);
    pthread_mutex_init(&mutex_cola_exec, NULL);
    pthread_mutex_init(&mutex_pedidos, NULL);
    pthread_mutex_init(&mutex_cola_suspReady, NULL);
    pthread_mutex_init(&mutex_cola_suspBlock, NULL);
    pthread_mutex_init(&mutex_lista_colasMulti,NULL);
    pthread_mutex_init(&mutex_procesos_exec,NULL);
    pthread_mutex_init(&mutex_flag_cpus,NULL);


    cpus_conectadas = list_create();
    ios_conectadas = list_create();
    lista_procesos = list_create();
    mutex_creados = list_create();
    procesos_exec = list_create();

    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
    {
        log_info(kernel_log, "entre a if de comparacion");


        lista_colasMulti = list_create();

        int prioridad = 0;
        log_info(kernel_log, "voy a entrar a while");

        while (QUEUES_ALGORITHMS[prioridad] != NULL)
        {
            colas_multiNivel *colaNueva = malloc(sizeof(colas_multiNivel));

            pthread_mutex_init(&colaNueva->mutex, NULL);
            colaNueva->cola = queue_create();
            colaNueva->prioridad = prioridad;
            colaNueva->algoritmo = strdup(QUEUES_ALGORITHMS[prioridad]);

            list_add(lista_colasMulti, colaNueva);

            prioridad++;
        }
    }
    cola_new = queue_create();
    cola_exec = queue_create();
    cola_ready = queue_create();
    cola_block = queue_create();
    cola_suspReady = queue_create();
    cola_suspBlock = queue_create();

    sem_init(&sem_new, 0, 0);
    sem_init(&sem_ready, 0, 0);
    //sem_init(&sem_desuspension, 0, 0);
    sem_init(&sem_cola_block,0,0);
    sem_init(&sem_cpu_libre,0,0);
    sem_init(&sem_confirmacionMem,0,0);


    log_info(kernel_log, "KERNEL INICIALIZADA CORRECTAMENTE");
    return;
}
