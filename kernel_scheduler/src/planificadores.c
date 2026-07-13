#include "../headers/planificadores.h"
#include "../headers/atender.h"
char *mostrar_proc(void *elem)
{
    if (elem == NULL)
    {
        return "Seg Null WTF";
    }
    t_proceso *e = (t_proceso *)elem;
    char *result = malloc(100);
    if (result)
    {
        sprintf(result, "Proc_k{PID:%d}\n",e->pid);
    }
    return result;
}
char *mostrar_lista(char *init, t_list *lista, char *(*elemento_printer)(void *))
{
    if (list_size(lista) == 0)
    {
        return "lista vacia";
    }
    char *result = malloc(100);
    sprintf(result, "%s\n", init);
    for (int i = 0; i < list_size(lista); ++i)
    {
        char *temp = elemento_printer(list_get(lista, i));
        strcat(result, temp);
        // free(temp);
    }
    return result;
}
void plani_largo()
{
    log_warning(kernel_log, "estoy esperando nuevo proceso de la cola de new");
    sem_wait(&sem_new);
    log_warning(kernel_log, "pase el sem new");

    if (!queue_is_empty(cola_new))
    {
        t_proceso *proceso0 = queue_peek(cola_new);
        if (proceso0->pid == 0)
        {
            enviar_proceso_a_memoria(proceso0);
        }
        if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
        {
            pthread_mutex_lock(&mutex_lista_colasMulti);
            for (int i = 0; i < list_size(lista_colasMulti); i++)
            {
                colas_multiNivel *encolarCola = list_get(lista_colasMulti, i);
                if (proceso0->prioridad == encolarCola->prioridad)
                {
                    pthread_mutex_lock(&encolarCola->mutex);
                    queue_push(encolarCola->cola, proceso0);
                    pthread_mutex_unlock(&encolarCola->mutex);
                }
            }
            pthread_mutex_unlock(&mutex_lista_colasMulti); // hola
        }
        log_warning(kernel_log, "voy a hacer pop");
        pthread_mutex_lock(&mutex_cola_new);
        t_proceso *proceso = queue_pop(cola_new);
        pthread_mutex_unlock(&mutex_cola_new);

        pthread_mutex_lock(&mutex_cola_ready);
        queue_push(cola_ready, proceso);
        pthread_mutex_unlock(&mutex_cola_ready);
        proceso->estado = READY;

        sem_post(&sem_ready);
        log_warning(kernel_log, "NUEVO PROCESO EN READY");
    }
}

void plani_corto()
{
    if (compactacion)
    {
       return;
    }
    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        if(compactacion)
        {
            sem_post(&sem_ready);
            sem_post(&sem_cpu_libre);
            return;
        }
        t_cpu *cpu = list_get(cpus_conectadas, i);
        if (strcmp(PLANIFICATION_ALGORITHM, "FIFO") == 0)
        {
           
            FIFO(cpu);
        }
        if (strcmp(PLANIFICATION_ALGORITHM, "RR") == 0)
        {
            
            RR(cpu);
        }
        if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
        {
            
            CMN(cpu);
        }
    }
}

void plani_medio()
{
    chequeo_suspension();
}

void planificar_largo()
{
    while (1)
    {
        plani_largo();
    }
}

void planificar_medio()
{
    // while (1)
    // {
    plani_medio();
    // }
}

void planificar_corto()
{
    while (1)
    {
        sem_wait(&sem_ready);
        sem_wait(&sem_cpu_libre);
        plani_corto();
    }
}

void enviar_proceso_a_memoria(t_proceso *proceso)
{
    t_paquete *paquete = crear_paquete(NUEVO);
    agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
    int tam = strlen(proceso->path_archivo);
    agregar_a_paquete(paquete, &tam, sizeof(int));
    agregar_a_paquete(paquete, proceso->path_archivo, tam);
    enviar_paquete(paquete, fd_memoria);
    eliminar_paquete(paquete);
    log_info(kernel_log, "Envie paquete NUEVO a memoria");
}

void chequeo_suspension()
{
    sem_wait(&sem_cola_block);
    while (1)
    {
        usleep(100 * 1000);

        long long ahora = tiempo_actual_pb();

        pthread_mutex_lock(&mutex_cola_block);

        int tamanio = queue_size(cola_block);

        for (int i = 0; i < tamanio; i++)
        {
            t_proceso *proceso = list_get(cola_block->elements, i);

            long long tiempo_bloqueado = ahora - proceso->tiempo_block;

            if (tiempo_bloqueado >= SUSPENSION_TIMEOUT)
            {
                log_info(kernel_log, "%s",mostrar_lista("Elems c_block pre coso: ",cola_block->elements,mostrar_proc));                
                log_info(kernel_log, "cola block");
                
                int cant=list_size(cola_block->elements);
                log_info(kernel_log,"la cant en la cola de block pre es %d",cant);
                sacar_proceso_por_pid(proceso->pid, cola_block);
                cant=list_size(cola_block->elements);
                log_info(kernel_log,"la cant en la cola de block post es %d",cant);
                pthread_mutex_unlock(&mutex_cola_block);
                log_info(kernel_log, "%s",mostrar_lista("Elems c_block pos coso:  ",cola_block->elements,mostrar_proc));  

                proceso->estado = SUSP_BLOCK;

                pthread_mutex_lock(&mutex_cola_suspBlock);
                queue_push(cola_suspBlock, proceso);
                pthread_mutex_unlock(&mutex_cola_suspBlock);
                log_info(kernel_log, "Proceso %d suspendido por tiempo de bloqueo", proceso->pid);

                aviso_mem_suspension(proceso->pid, fd_memoria);

                pthread_mutex_lock(&mutex_cola_block);

                tamanio = queue_size(cola_block);
                i = -1;
            }
        }
        pthread_mutex_unlock(&mutex_cola_block);
    }

    return NULL;
}