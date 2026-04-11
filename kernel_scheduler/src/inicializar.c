#include "inicializar.h"

t_log* kernel_log;

t_config* kernel_config;

char* PUERTO_ESCUCHA;
char* LOG_LEVEL;
char* PLANIFICATION_ALGORITHM;
char* QUEUES_ALGORITHMS;
int RR_QUANTUM;
bool QUEUE_PREEMPTION;
double SUSPENSION_TIMEOUT;

void inicializar_logs(){
    kernel_log = log_create("kernel.log", "KERNEL_LOG", 1, LOG_LEVEL_INFO);


    if (kernel_log == NULL){
        log_error(kernel_log,"ERROR CON EL LOG DE KERNEL");
        exit(EXIT_FAILURE);
    }
}

void inicializar_configs(char* confg_path){
    kernel_config = config_create(confg_path);

    if (kernel_config == NULL){
        log_error(kernel_log,"ERROR con el kernel.config");
        exit(EXIT_FAILURE);
    }

    PUERTO_ESCUCHA = config_get_string_value(kernel_config,"PUERTO_ESCUCHA");
    LOG_LEVEL = config_get_string_value(kernel_config, "LOG_LEVEL");
    PLANIFICATION_ALGORITHM = config_get_string_value(kernel_config, "PLANIFICATION_ALGORITHM");
    QUEUES_ALGORITHMS = config_get_string_value(kernel_config, "QUEUES_ALGORITHMS");
    RR_QUANTUM = config_get_int_value(kernel_config, "RR_QUANTUM");
    QUEUE_PREEMPTION = config_get_int_value(kernel_config, "QUEUE_PREEMPTION");
    SUSPENSION_TIMEOUT = config_get_double_value(kernel_config, "SUSPENSION_TIMEOUT");
}

void inicializar_kernel(char* confg_path){
    inicializar_logs();
    inicializar_configs(confg_path);
    
    log_info(kernel_log,"KERNEL INICIALIZADA CORRECTAMENTE");
}
