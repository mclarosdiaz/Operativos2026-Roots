#include "../headers/planificadores.h"
#include "../headers/atender.h"

void plani_largo(){
    if(!queue_is_empty(cola_new)){
    pthread_mutex_lock(&mutex_cola_new);
    t_proceso* proceso = queue_pop(cola_new);
    pthread_mutex_unlock(&mutex_cola_new);
    pthread_mutex_lock(&mutex_cola_ready);
    queue_push(proceso, cola_ready);
    pthread_mutex_unlock(&mutex_cola_ready);
    proceso->estado = READY;
    }
}

void plani_corto(){
    for(int i = 0 ; i < list_size(cpus_conectadas); i++){
        t_cpu* cpu = list_get(cpus_conectadas, i);
        if(strcmp(PLANIFICATION_ALGORITHM, "FIFO")) FIFO(cpu);
        if(strcmp(PLANIFICATION_ALGORITHM, "RR")) RR(cpu);
        //if(strcmp(PLANIFICATION_ALGORITHM, "CMP")) CMP(cpu);
    }
}

void plani_medio(){

}

