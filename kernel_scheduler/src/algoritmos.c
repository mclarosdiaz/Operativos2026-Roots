#include "../headers/algoritmos.h"

void FIFO(t_cpu* cpu){
    if(strcmp(PLANIFICATION_ALGORITHM, "CMN")==0){
        for(int w=0; w<list_size(lista_colasMulti); w++){
            colas_multiNivel* colasM = list_get(lista_colasMulti, w);
            if(strcmp(colasM->algoritmo, "FIFO")==0){
                while(!queue_is_empty(colasM->cola)){
                    t_proceso* procesoAEjecutar = queue_pop(colasM->cola);

                }
            }
        }
    }
    log_warning(kernel_log,"estoy esperando sem de ready en algoritmo.c, EN FIFO");
    sem_wait(&sem_ready);
    log_warning(kernel_log,"pase semaforo ALGORITM.C");
    if(!queue_is_empty(cola_ready) && !cpu->esta_ocupada){
        log_warning(kernel_log,"ENTRE en el IF");
        pthread_mutex_lock(&mutex_cola_ready);
        t_proceso* proceso = queue_pop(cola_ready);
        log_warning(kernel_log, "pid de proceso = %d", proceso->pid);
        pthread_mutex_unlock(&mutex_cola_ready);
        log_warning(kernel_log,"PASE EL MUTEX ");
        if(strcmp(PLANIFICATION_ALGORITHM, "CMN")==0){
            for(int w=0; w<list_size(lista_colasMulti); w++){
                //mutex lista
                colas_multiNivel* colasM = list_get(lista_colasMulti, w);
                if(strcmp(colasM->algoritmo, "FIFO")==0 && colasM->prioridad == proceso->prioridad){
                    pthread_mutex_lock(&colasM->mutex);
                    sacar_proceso_por_pid(proceso->pid, colasM->cola);
                    pthread_mutex_unlock(&colasM->mutex);

                }
            }
        }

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

void CMN(t_cpu* cpu){
    //tomo de la lista del config de CMN el tamanio y el tipo de algortimo de cada cola
    //le creo un struct a cada cola, cola_CMN: prioridad, algoritmo, cola de procesos, sem_colaNivel
    //sem_wait(&sem_colaNiveñ);
    //FALTA:
    //recibir el desalojo de un proceso y encolarlo en la cola de ready y en la cola correspondiente a la prioridad segun CMN
    //adminitrar algoritmo EN ESTA PARTE, tiene que desalojar los procesos si hay otra cola mas prioritaria con procesos
    //Tiene que estar chequeando todas las colas y ver si hay procesos, dependiendo de la prioridad de la cola manda a ejecutar el que cprresponda
    //crear Mutex delista de ColasMultinivel
    //creo que hasta ahi, goog luck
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