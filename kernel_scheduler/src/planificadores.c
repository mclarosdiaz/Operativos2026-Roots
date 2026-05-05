#include "../headers/planificadores.h"
#include "../headers/atender.h"

void plani_largo(){
    sem_wait(&sem_new);
    log_warning(kernel_log,"pase el sem new");
    if(!queue_is_empty(cola_new)){
        
        pthread_mutex_lock(&mutex_cola_new);
        log_warning(kernel_log,"voy a hacer pop");
        t_proceso* proceso = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_cola_new);
        pthread_mutex_lock(&mutex_cola_ready);
        queue_push(cola_ready,proceso);
        pthread_mutex_unlock(&mutex_cola_ready);
        proceso->estado = READY;
        sem_post(&sem_ready);
        log_warning(kernel_log,"NUEVO PROCESO EN READY");
    }
}

void plani_corto(){
    for(int i = 0 ; i < list_size(cpus_conectadas); i++){
        t_cpu* cpu = list_get(cpus_conectadas, i);
        if(strcmp(PLANIFICATION_ALGORITHM, "FIFO")==0) FIFO(cpu);
        if(strcmp(PLANIFICATION_ALGORITHM, "RR")==0) RR(cpu);
        //if(strcmp(PLANIFICATION_ALGORITHM, "CMP")==0) CMP(cpu);
    }
}

void plani_medio(){

}

void planificar(){
    plani_largo(); 
    while (1)
    {
        /*tODO CUANDO EL COLA DE NEW ESTE VACIO VA A TRABAR 
        LA EJECUCION DEL PLANIFICADOR REVISAR !!!*/
        plani_corto();
        //plani_medio();
    }
}

