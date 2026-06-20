#include "../headers/algoritmos.h"
#include <sys/time.h>

void FIFO(t_cpu* cpu){
    
    sem_wait(&sem_ready);
    
    
    if(!queue_is_empty(cola_ready)){
    
        if(!cpu->esta_ocupada){
            log_warning(kernel_log,"entre en el if de FIFO, cpu no esta ocupada");
            pthread_mutex_lock(&mutex_cola_ready);
            t_proceso* proceso = queue_pop(cola_ready);
            log_warning(kernel_log, "pid de proceso = %d", proceso->pid);
            pthread_mutex_unlock(&mutex_cola_ready);

            pthread_mutex_lock(&mutex_cola_exec);
            queue_push(cola_exec, proceso);
            log_error(kernel_log, "tamanio cola_EXEC %d", queue_size(cola_exec));
            pthread_mutex_unlock(&mutex_cola_exec);

            mandar_proceso_a_cpu(proceso, cpu);
        } else 
        {
            log_info(kernel_log, "cpu esta ocupada");
        sem_post(&sem_ready);
        }
    }else {
        sem_post(&sem_ready);
    }
    return;
}

void RR(t_cpu* cpu){
    sem_wait(&sem_ready);
    
    long long tiempo = tiempo_actual_ms() - cpu->tiempo_ejecutando;
    //log_warning(kernel_log, "tiempo transcurrido general: %lld", tiempo_actual_ms());
    //log_warning(kernel_log, "tiempo transcurrido de cpu: %lld del pid %d", cpu->tiempo_ejecutando,cpu->procesoEjecutando);
    //log_warning(kernel_log, "tiempo transcurrido: %lld", tiempo);
    
    if(cpu->esta_ocupada){
        if(tiempo >= RR_QUANTUM){
            
            enviar_desalojo_fin_quantum(cpu);
            sem_wait(&cpu->espera_FQ);
            if(!queue_is_empty(cola_ready)){
                log_error(kernel_log, "tamaño de la cola ready %d", queue_size(cola_ready));
                pthread_mutex_lock(&mutex_cola_ready);
                t_proceso* proceso1 = queue_pop(cola_ready);
                pthread_mutex_unlock(&mutex_cola_ready);

                mandar_proceso_a_cpu(proceso1, cpu);
        
                pthread_mutex_lock(&mutex_cola_exec);
                queue_push(cola_exec, proceso1);
                pthread_mutex_unlock(&mutex_cola_exec);

                cpu->esta_ocupada = true;
                cpu->procesoEjecutando = proceso1->pid;
            }
        }
        else{
            sem_post(&sem_ready);
        }
    }else if(!queue_is_empty(cola_ready)){
        pthread_mutex_lock(&mutex_cola_ready);
        t_proceso* proceso = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_cola_ready);
        log_error(kernel_log,"soy el del else if y el pid %d",proceso->pid);
        
        pthread_mutex_lock(&mutex_cola_exec);
        queue_push(cola_exec, proceso);
        pthread_mutex_unlock(&mutex_cola_exec);
        
        mandar_proceso_a_cpu(proceso, cpu);
        

        cpu->esta_ocupada = true;
        cpu->procesoEjecutando = proceso->pid;
    }
}

void CMN(t_cpu* cpu){
    sem_wait(&sem_ready);

    if(!cpu->esta_ocupada){
        for(int i = 0; i< list_size(lista_colasMulti); i++){
            pthread_mutex_lock(&mutex_lista_colasMulti);
            colas_multiNivel* colaExplorada = list_get(lista_colasMulti,i);
            pthread_mutex_unlock(&mutex_lista_colasMulti);
            if(!queue_is_empty(colaExplorada->cola)){
                if(strcmp(colaExplorada->algoritmo, "FIFO")==0){
                    FIFO_CMN(cpu, colaExplorada);
                    break;
                } else if(strcmp(colaExplorada->algoritmo, "RR")==0){
                    RR_CMN(cpu, colaExplorada);
                    break;
                } else log_error(kernel_log, "El argoritmo de la CMN, es no reconocido");
            }
        }
    }else{
         for(int k = 0; k< list_size(procesos_exec); k++){
            pthread_mutex_lock(&mutex_procesos_exec);
            t_proceso* procesoExec = list_get(procesos_exec, k);
            pthread_mutex_unlock(&mutex_procesos_exec);
            if(procesoExec->pid == cpu->procesoEjecutando){
                colas_multiNivel* colaExec = list_get(lista_colasMulti, procesoExec->prioridad);
                if(strcmp(colaExec->algoritmo, "RR") == 0){
                    RR_CMN(cpu, colaExec); 
                }
                for(int i = 0; i< list_size(lista_colasMulti); i++){
                    pthread_mutex_lock(&mutex_lista_colasMulti);
                    colas_multiNivel* colaExplorada = list_get(lista_colasMulti,i);
                    pthread_mutex_unlock(&mutex_lista_colasMulti);
                    if(colaExec->prioridad > colaExplorada->prioridad){
                        if(!queue_is_empty(colaExplorada->cola)){
                            enviar_desalojo_por_prioridad(cpu);
                            sem_wait(&esperando_respuesta);
                            cpu->esta_ocupada = false;
                            cpu->procesoEjecutando = -1;
                            pthread_mutex_lock(&mutex_procesos_exec);
                            list_remove_element(procesos_exec, procesoExec);
                            pthread_mutex_unlock(&mutex_procesos_exec);
                            
                            pthread_mutex_lock(&colaExec->mutex);
                            queue_push(colaExec->cola, procesoExec);
                            pthread_mutex_unlock(&colaExec->mutex);
                            
                            if(strcmp(colaExplorada->algoritmo, "FIFO")==0){
                                FIFO_CMN(cpu, colaExplorada);
                                break;
                            } else if(strcmp(colaExplorada->algoritmo, "RR")==0){
                                RR_CMN(cpu, colaExplorada);
                                break;
                            } else log_error(kernel_log, "El argoritmo de la CMN, es no reconocido");
               
                        }
                    }
                }
            }
        }
    }
}



void mandar_proceso_a_cpu(t_proceso* proceso, t_cpu* cpu){
    t_paquete* paquete = crear_paquete(PROCESO);
    
    cpu->tiempo_ejecutando = tiempo_actual_ms();
    cpu->esta_ocupada = true;
    proceso->estado = EXEC;
    cpu->procesoEjecutando = proceso->pid;

    
    agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
    enviar_paquete(paquete,cpu->fd_cpu);
    eliminar_paquete(paquete);

    log_warning(kernel_log, "proceso con PID: %d se manda a ejecutar", proceso->pid);

    
    log_info(kernel_log,"envie paquete con pid %d %d",cpu->procesoEjecutando,proceso->pid);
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

void FIFO_CMN(t_cpu* cpu, colas_multiNivel* cola){
    
    if(!cpu->esta_ocupada){
        pthread_mutex_lock(&cola->mutex);
        t_proceso* procesoCMN = queue_pop(cola->cola);
        pthread_mutex_unlock(&cola->mutex);

        mandar_proceso_a_cpu(procesoCMN, cpu);

        pthread_mutex_lock(&mutex_procesos_exec);
        list_add(procesos_exec, procesoCMN);
    }
}

void RR_CMN(t_cpu* cpu, colas_multiNivel* cola){
    if(!cpu->esta_ocupada){

        pthread_mutex_lock(&cola->mutex);
        t_proceso* procesoCMN = queue_pop(cola->cola);
        pthread_mutex_unlock(&cola->mutex);

        mandar_proceso_a_cpu(procesoCMN, cpu);
        cpu->esta_ocupada = true;
        cpu->procesoEjecutando = procesoCMN->pid;

        pthread_mutex_lock(&mutex_procesos_exec);
        list_add(procesos_exec, procesoCMN);
        pthread_mutex_unlock(&mutex_procesos_exec);
        
    }else {
        double tiempo = difftime(time(NULL), cpu->tiempo_ejecutando);
        if(tiempo >= RR_QUANTUM){
            enviar_desalojo_fin_quantum(cpu);
            sem_wait(&cpu->espera_FQ);

            pthread_mutex_lock(&cola->mutex);
            bool hay_proceso = !queue_is_empty(cola->cola);
            pthread_mutex_unlock(&cola->mutex);

            if(hay_proceso){
           
                for(int i= 0; i<list_size(procesos_exec); i++){
                    pthread_mutex_lock(&mutex_procesos_exec);
                    t_proceso* procesoExec = list_get(procesos_exec, i);
                    pthread_mutex_unlock(&mutex_procesos_exec);
                    if(procesoExec->pid == cpu->procesoEjecutando){
                        pthread_mutex_lock(&mutex_procesos_exec);
                        list_remove_element(procesos_exec, procesoExec);
                        pthread_mutex_unlock(&mutex_procesos_exec);
                        pthread_mutex_lock(&cola->mutex);
                        t_proceso* procesoCMN = queue_pop(cola->cola);
                        pthread_mutex_unlock(&cola->mutex);

                        mandar_proceso_a_cpu(procesoCMN, cpu);
                        cpu->esta_ocupada = true;
                        cpu->procesoEjecutando = procesoCMN->pid;

                        pthread_mutex_lock(&mutex_procesos_exec);
                        list_add(procesos_exec, procesoCMN);
                        pthread_mutex_unlock(&mutex_procesos_exec);
                    }
                }
            } else {
                cpu->esta_ocupada = false;
                cpu->procesoEjecutando = -1;
            }
        }
    }

}

long long tiempo_actual_ms()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    //log_warning(kernel_log,"el tiempo actual es %lld",tv.tv_sec * 1000LL + tv.tv_usec / 1000LL);
    return tv.tv_sec * 1000LL + tv.tv_usec / 1000LL;
}
