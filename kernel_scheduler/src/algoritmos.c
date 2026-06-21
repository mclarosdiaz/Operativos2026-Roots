#include "../headers/algoritmos.h"
#include <sys/time.h>

void FIFO(t_cpu *cpu)
{

    sem_wait(&sem_ready);

    if (!queue_is_empty(cola_ready))
    {

        if (!cpu->esta_ocupada)
        {
            log_warning(kernel_log, "entre en el if de FIFO, cpu no esta ocupada");
            pthread_mutex_lock(&mutex_cola_ready);
            t_proceso *proceso = queue_pop(cola_ready);
            log_warning(kernel_log, "pid de proceso = %d", proceso->pid);
            pthread_mutex_unlock(&mutex_cola_ready);

            pthread_mutex_lock(&mutex_cola_exec);
            queue_push(cola_exec, proceso);
            log_error(kernel_log, "tamanio cola_EXEC %d", queue_size(cola_exec));
            pthread_mutex_unlock(&mutex_cola_exec);

            mandar_proceso_a_cpu(proceso, cpu);
        }
        else
        {
            log_info(kernel_log, "cpu esta ocupada");
            sem_post(&sem_ready);
        }
    }
    else
    {
        sem_post(&sem_ready);
    }
    return;
}

void RR(t_cpu *cpu)
{
    sem_wait(&sem_ready);

    long long tiempo = tiempo_actual_ms() - cpu->tiempo_ejecutando;
    // log_warning(kernel_log, "tiempo transcurrido general: %lld", tiempo_actual_ms());
    // log_warning(kernel_log, "tiempo transcurrido de cpu: %lld del pid %d", cpu->tiempo_ejecutando,cpu->procesoEjecutando);
    // log_warning(kernel_log, "tiempo transcurrido: %lld", tiempo);

    if (cpu->esta_ocupada)
    {
        if (tiempo >= RR_QUANTUM)
        {

            enviar_desalojo_fin_quantum(cpu);
            sem_wait(&cpu->espera_FQ);
            if (!queue_is_empty(cola_ready))
            {
                log_error(kernel_log, "tamaño de la cola ready %d", queue_size(cola_ready));
                pthread_mutex_lock(&mutex_cola_ready);
                t_proceso *proceso1 = queue_pop(cola_ready);
                pthread_mutex_unlock(&mutex_cola_ready);

                mandar_proceso_a_cpu(proceso1, cpu);

                pthread_mutex_lock(&mutex_cola_exec);
                queue_push(cola_exec, proceso1);
                pthread_mutex_unlock(&mutex_cola_exec);

                cpu->esta_ocupada = true;
                cpu->procesoEjecutando = proceso1->pid;
            }
        }
        else
        {
            sem_post(&sem_ready);
        }
    }
    else if (!queue_is_empty(cola_ready))
    {
        pthread_mutex_lock(&mutex_cola_ready);
        t_proceso *proceso = queue_pop(cola_ready);
        pthread_mutex_unlock(&mutex_cola_ready);
        log_error(kernel_log, "soy el del else if y el pid %d", proceso->pid);

        pthread_mutex_lock(&mutex_cola_exec);
        queue_push(cola_exec, proceso);
        pthread_mutex_unlock(&mutex_cola_exec);

        mandar_proceso_a_cpu(proceso, cpu);

        cpu->esta_ocupada = true;
        cpu->procesoEjecutando = proceso->pid;
    }
}
void CMN(t_cpu *cpu)
{
    sem_wait(&sem_ready);

    colas_multiNivel *colaElegida = NULL;

    pthread_mutex_lock(&mutex_lista_colasMulti);

    for (int i = 0; i < list_size(lista_colasMulti); i++)
    {
        colas_multiNivel *colaExplorada = list_get(lista_colasMulti, i);

        if (!queue_is_empty(colaExplorada->cola))
        {
            colaElegida = colaExplorada;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_colasMulti);

    if (colaElegida == NULL)
    {
        sem_post(&sem_ready);
        return;
    }

    if (strcmp(colaElegida->algoritmo, "FIFO") == 0)
    {
        FIFO_CMN(cpu, colaElegida);
    }
    else if (strcmp(colaElegida->algoritmo, "RR") == 0)
    {
        RR_CMN(cpu, colaElegida);
    }
    else
    {
        log_error(kernel_log, "El algoritmo de CMN no es reconocido");
        sem_post(&sem_ready);
    }
}
/* else
{
    pthread_mutex_lock(&mutex_procesos_exec);
    for (int k = 0; k < list_size(procesos_exec); k++)
    {
        t_proceso *procesoExec = list_get(procesos_exec, k);

        if (procesoExec->pid == cpu->procesoEjecutando)
        {
            colas_multiNivel *colaExec = list_get(lista_colasMulti, procesoExec->prioridad);
            if (strcmp(colaExec->algoritmo, "RR") == 0)
            {
                RR_CMN(cpu, colaExec);
            }
            pthread_mutex_lock(&mutex_lista_colasMulti);
            for (int i = 0; i < list_size(lista_colasMulti); i++)
            {
                colas_multiNivel *colaExplorada = list_get(lista_colasMulti, i);

                if (colaExec->prioridad > colaExplorada->prioridad)
                {
                    if (!queue_is_empty(colaExplorada->cola))
                    {
                        enviar_desalojo_por_prioridad(cpu);
                        sem_wait(&esperando_respuesta);

                        pthread_mutex_lock(&mutex_procesos_exec);
                        list_remove_element(procesos_exec, procesoExec);
                        pthread_mutex_unlock(&mutex_procesos_exec);

                        cpu->esta_ocupada = false;
                        cpu->procesoEjecutando = -1;

                        if (strcmp(colaExplorada->algoritmo, "FIFO") == 0)
                        {
                            FIFO_CMN(cpu, colaExplorada);
                            break;
                        }
                        else if (strcmp(colaExplorada->algoritmo, "RR") == 0)
                        {
                            RR_CMN(cpu, colaExplorada);
                            break;
                        }
                        else
                            log_error(kernel_log, "El argoritmo de la CMN, es no reconocido");
                    }
                }
            }
            pthread_mutex_unlock(&mutex_lista_colasMulti);
        }
    }
    pthread_mutex_unlock(&mutex_procesos_exec);
}
}
*/
void mandar_proceso_a_cpu(t_proceso *proceso, t_cpu *cpu)
{
    t_paquete *paquete = crear_paquete(PROCESO);

    cpu->tiempo_ejecutando = tiempo_actual_ms();
    cpu->esta_ocupada = true;
    proceso->estado = EXEC;
    cpu->procesoEjecutando = proceso->pid;

    agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);

    log_warning(kernel_log, "proceso con PID: %d se manda a ejecutar", proceso->pid);

    log_info(kernel_log, "envie paquete con pid %d %d", cpu->procesoEjecutando, proceso->pid);
}

void enviar_desalojo_fin_quantum(t_cpu *cpu)
{
    t_paquete *paquete = crear_paquete(FIN_QUANTUM);
    int valor = 1;
    agregar_a_paquete(paquete, &valor, sizeof(int));
    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
}

void enviar_desalojo_por_prioridad(t_cpu *cpu)
{
    t_paquete *paquete = crear_paquete(DESALOJO);
    int valor = 1;
    agregar_a_paquete(paquete, &valor, sizeof(int));
    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
}

void FIFO_CMN(t_cpu *cpu, colas_multiNivel *cola)
{
    if (!cpu->esta_ocupada)
    {
        pthread_mutex_lock(&cola->mutex);
        t_proceso *procesoCMN = queue_pop(cola->cola);
        pthread_mutex_unlock(&cola->mutex);

        pthread_mutex_lock(&mutex_cola_ready);
        sacar_proceso_por_pid(procesoCMN->pid, cola_ready);
        pthread_mutex_unlock(&mutex_cola_ready);

        mandar_proceso_a_cpu(procesoCMN, cpu);

        pthread_mutex_lock(&mutex_cola_exec);
        queue_push(cola_exec, procesoCMN);
        pthread_mutex_unlock(&mutex_cola_exec);

        pthread_mutex_lock(&mutex_procesos_exec);
        list_add(procesos_exec, procesoCMN);
        pthread_mutex_unlock(&mutex_procesos_exec);
    }
    else
    {
        bool cambio = true;
       
        for (int i = 0; i < list_size(lista_colasMulti); i++)
        {
            colas_multiNivel *colaN = list_get(lista_colasMulti, i);

            if (colaN->prioridad < cola->prioridad)
            {
                if (!queue_is_empty(colaN->cola))
                {
                    enviar_desalojo_por_prioridad(cpu);
                    sem_wait(&esperando_respuesta);

                    pthread_mutex_lock(&colaN->mutex);
                    t_proceso *procesoAEjecutar = queue_pop(colaN->cola);
                    pthread_mutex_unlock(&colaN->mutex);

                    mandar_proceso_a_cpu(procesoAEjecutar, cpu);

                    cambio = false;

                    pthread_mutex_lock(&mutex_cola_exec);
                    queue_push(cola_exec, procesoAEjecutar);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    pthread_mutex_lock(&mutex_procesos_exec);
                    list_add(procesos_exec, procesoAEjecutar);
                    pthread_mutex_unlock(&mutex_procesos_exec);
                }
            }
        }
       
        if (cambio)
        {
            log_info(kernel_log, "no hubo cambio de cola por en fifo por prioridades");
            sem_post(&sem_ready);
        }
    }
}

void RR_CMN(t_cpu *cpu, colas_multiNivel *cola)
{

    if (!cpu->esta_ocupada)
    {
        pthread_mutex_lock(&cola->mutex);
        t_proceso *procesoCMN = queue_pop(cola->cola);
        pthread_mutex_unlock(&cola->mutex);

        pthread_mutex_lock(&mutex_cola_ready);
        sacar_proceso_por_pid(procesoCMN->pid, cola_ready);
        pthread_mutex_unlock(&mutex_cola_ready);

        mandar_proceso_a_cpu(procesoCMN, cpu);

        pthread_mutex_lock(&mutex_cola_exec);
        queue_push(cola_exec, procesoCMN);
        pthread_mutex_unlock(&mutex_cola_exec);

        cpu->esta_ocupada = true;
        cpu->procesoEjecutando = procesoCMN->pid;

        pthread_mutex_lock(&mutex_procesos_exec);
        list_add(procesos_exec, procesoCMN);
        pthread_mutex_unlock(&mutex_procesos_exec);
    }
    else
    {
        bool mandar = true;
        bool control = true;
        long long tiempo = tiempo_actual_ms() - cpu->tiempo_ejecutando;
        if (tiempo >= RR_QUANTUM)
        {
            control = false;
            enviar_desalojo_fin_quantum(cpu);
            sem_wait(&cpu->espera_FQ);
        }

        for (int k = 0; k < list_size(lista_colasMulti); k++)
        {
            colas_multiNivel *colaNueva = list_get(lista_colasMulti, k);

            if (cola->prioridad > colaNueva->prioridad)
            {
                if (!queue_is_empty(colaNueva->cola))
                {
                    if (control)
                    {
                        enviar_desalojo_por_prioridad(cpu);
                        sem_wait(&esperando_respuesta);
                    }

                    pthread_mutex_lock(&colaNueva->mutex);
                    t_proceso *nuevoproceso = queue_pop(colaNueva->cola);
                    pthread_mutex_unlock(&colaNueva->mutex);

                    mandar_proceso_a_cpu(nuevoproceso, cpu);
                    mandar = false;

                    pthread_mutex_lock(&mutex_cola_exec);
                    queue_push(cola_exec, nuevoproceso);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    pthread_mutex_lock(&mutex_procesos_exec);
                    list_add(procesos_exec, nuevoproceso);
                    pthread_mutex_unlock(&mutex_procesos_exec);

                    cpu->esta_ocupada = true;
                    cpu->procesoEjecutando = nuevoproceso->pid;
                    break;
                }
            }
        }
        if (mandar)
        {
            if (!queue_is_empty(cola->cola))
            {
                if (control)
                {
                    if (tiempo >= RR_QUANTUM)
                    {
                        enviar_desalojo_fin_quantum(cpu);
                        sem_wait(&cpu->espera_FQ);
                    }
                    else
                    {
                        sem_post(&sem_ready);
                        return;
                    }
                }
                pthread_mutex_lock(&cola->mutex);
                t_proceso *nuevoproceso = queue_pop(cola->cola);
                pthread_mutex_unlock(&cola->mutex);

                mandar_proceso_a_cpu(nuevoproceso, cpu);

                pthread_mutex_lock(&mutex_cola_exec);
                queue_push(cola_exec, nuevoproceso);
                pthread_mutex_unlock(&mutex_cola_exec);

                pthread_mutex_lock(&mutex_procesos_exec);
                list_add(procesos_exec, nuevoproceso);
                pthread_mutex_unlock(&mutex_procesos_exec);

                cpu->esta_ocupada = true;
                cpu->procesoEjecutando = nuevoproceso->pid;
            }
        }
    }
}

long long tiempo_actual_ms()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    // log_warning(kernel_log,"el tiempo actual es %lld",tv.tv_sec * 1000LL + tv.tv_usec / 1000LL);
    return tv.tv_sec * 1000LL + tv.tv_usec / 1000LL;
}
