#include "../headers/algoritmos.h"

void FIFO(t_cpu* cpu){
    log_warning(kernel_log,"estoy esperando sem de ready en algoritmo.c");
    sem_wait(&sem_ready);
    log_warning(kernel_log,"pase semaforo ALGORITM.C");
    if(!queue_is_empty(cola_ready) && !cpu->esta_ocupada){
        log_warning(kernel_log,"ENTRE en el IF");
        pthread_mutex_lock(&mutex_cola_ready);
        t_proceso* proceso = queue_pop(cola_ready);
        log_warning(kernel_log, "pid de proceso = %d", proceso->pid);
        pthread_mutex_unlock(&mutex_cola_ready);
        log_warning(kernel_log,"PASE EL MUTEX ");

        mandar_proceso_a_cpu(proceso, cpu);

        pthread_mutex_lock(&mutex_cola_exec);
        queue_push(cola_exec, proceso);
        pthread_mutex_unlock(&mutex_cola_exec);
    } else 
    {
        sem_post(&sem_ready);
    }
    return;
}

void RR(t_cpu* cpu){
    sem_wait(&sem_ready);
    if(cpu->esta_ocupada != false){
        double tiempo = difftime(time(NULL), cpu->tiempo_ejecutando);
        if(tiempo >= RR_QUANTUM){
            enviar_desalojo_fin_quantum(cpu);
        }
    }else if(!queue_is_empty(cola_ready)){
        pthread_mutex_lock(&mutex_cola_ready);
        t_proceso* proceso = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_cola_ready);

        mandar_proceso_a_cpu(proceso, cpu);
        
        pthread_mutex_lock(&mutex_cola_exec);
        queue_push(cola_exec, proceso);
        pthread_mutex_unlock(&mutex_cola_exec);
    }
}


void mandar_proceso_a_cpu(t_proceso* proceso, t_cpu* cpu){
    t_paquete* paquete = crear_paquete(PROCESO);
    
    int pid = proceso->pid;
    agregar_a_paquete(paquete, &pid, sizeof(int));

    cpu->tiempo_ejecutando = time(NULL);
    cpu->esta_ocupada = true;
    proceso->estado = EXEC;
    cpu->procesoEjecutando = proceso->pid;
    enviar_paquete(paquete,cpu->fd_cpu);
    eliminar_paquete(paquete);
    log_info(kernel_log,"envie paquete con pid %d",pid);
}

void enviar_desalojo_fin_quantum(t_cpu* cpu){
    t_paquete* paquete = crear_paquete(FIN_QUANTUM);
    int valor =1;
    agregar_a_paquete(paquete, &valor, sizeof(int));
    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
}