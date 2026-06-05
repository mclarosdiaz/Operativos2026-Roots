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
                pthread_mutex_lock(&mutex_lista_colasMulti);
                colas_multiNivel* colasM = list_get(lista_colasMulti, w);
                pthread_mutex_unlock(&mutex_lista_colasMulti);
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
            sem_wait(&espera_FQ);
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
    sem_wait(&sem_ready);

        if(!list_is_empty(procesos_exec)){
            for(int k = 0; k< list_size(procesos_exec); k++){
                t_proceso* procesoExec = list_get(procesos_exec, k);
                for(int i = 0; i< list_size(lista_colasMulti); i++){
                    pthread_mutex_lock(&mutex_lista_colasMulti);
                    colas_multiNivel* colaExplorada = list_get(lista_colasMulti,i);
                    pthread_mutex_unlock(&mutex_lista_colasMulti);
                    if(procesoExec->prioridad > colaExplorada->prioridad && colaExplorada->cola != NULL){
                            enviar_desalojo_por_prioridad(cpu);
                            sem_wait(&esperando_respuesta);
                            pthread_mutex_lock(&colaExplorada->mutex);
                            t_proceso* procesoNuevo = queue_pop(colaExplorada->cola);
                            pthread_mutex_unlock(&colaExplorada->mutex);
                            mandar_proceso_a_cpu(procesoNuevo, cpu->fd_cpu);
                            cpu->procesoEjecutando = procesoNuevo->pid;
                            procesoNuevo->estado = EXEC;
                            
                    }
                }
            }
        } else if(!cpu->esta_ocupada){
            for(int i = 0; i< list_size(lista_colasMulti); i++){
                pthread_mutex_lock(&mutex_lista_colasMulti);
                colas_multiNivel* otraCola = list_get(lista_colasMulti,i);
                pthread_mutex_unlock(&mutex_lista_colasMulti);
                if(otraCola->cola != NULL){
                    pthread_mutex_lock(&otraCola->mutex);
                    t_proceso* procesoACPU = queue_pop(otraCola->cola);
                    pthread_mutex_unlock(&otraCola->mutex);
                    mandar_proceso_a_cpu(procesoACPU, cpu->fd_cpu);
                    cpu->procesoEjecutando = procesoACPU->pid;
                    procesoACPU->estado = EXEC;

                    pthread_mutex_lock(&mutex_procesos_exec);
                    list_add(procesos_exec, procesoACPU);
                    pthread_mutex_unlock(&mutex_procesos_exec);
                    break;
                }else continue;
            
            }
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

void enviar_desalojo_por_prioridad(t_cpu* cpu){
    t_paquete* paquete =  crear_paquete(DESALOJO);
    int valor = 1;
    agregar_a_paquete(paquete, &valor, sizeof(int));
    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
}