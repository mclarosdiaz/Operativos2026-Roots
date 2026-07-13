#include "../headers/algoritmos.h"
#include <sys/time.h>

void FIFO(t_cpu *cpu)
{

    //sem_wait(&sem_ready);

    if (compactacion)
    {
        sem_post(&sem_ready);
        return;
    }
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
            log_info(kernel_log, "## (%d) Pasa del estado READY al estado EXEC", proceso->pid);

            mandar_proceso_a_cpu(proceso, cpu);
        }
        else
        {
            // log_info(kernel_log, "cpu esta ocupada");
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
    //sem_wait(&sem_ready);
    if (compactacion)
    {
        sem_post(&sem_ready);
        return;
    }
    long long tiempo = tiempo_actual_ms() - cpu->tiempo_ejecutando;
    // log_warning(kernel_log, "tiempo transcurrido general: %lld", tiempo_actual_ms());
    // log_warning(kernel_log, "tiempo transcurrido de cpu: %lld del pid %d", cpu->tiempo_ejecutando,cpu->procesoEjecutando);
    // log_warning(kernel_log, "tiempo transcurrido: %lld", tiempo);

    if (cpu->esta_ocupada)
    {
        if (tiempo >= RR_QUANTUM)
        {

            int pid = cpu->procesoEjecutando;
            enviar_desalojo_fin_quantum(cpu);
            sem_wait(&cpu->espera_FQ);
            log_info(kernel_log, "## (%d) - Desalojado por fin de quantum", pid);
            if (compactacion)
            {
                sem_post(&sem_ready);
                return;
            }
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
                log_info(kernel_log, "## (%d) Pasa del estado READY al estado EXEC", proceso1->pid);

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
        log_info(kernel_log, "## (%d) Pasa del estado READY al estado EXEC", proceso->pid);

        mandar_proceso_a_cpu(proceso, cpu);

        cpu->esta_ocupada = true;
        cpu->procesoEjecutando = proceso->pid;
    }
}

void CMN(t_cpu *cpu)
{
    if (compactacion)
    {
        return;
    }
    colas_multiNivel *colaElegida = NULL;
    // log_warning(kernel_log,"voy a hacer lock");
    pthread_mutex_lock(&cpu->mutex);
    if (!cpu->esta_ocupada)
    {
        //sem_wait(&sem_ready);
        if (compactacion)
        {
            sem_post(&sem_ready);
            pthread_mutex_unlock(&cpu->mutex);
            return;
        }

        pthread_mutex_lock(&mutex_lista_colasMulti);

        for (int i = 0; i < list_size(lista_colasMulti); i++)
        {
            colas_multiNivel *cola = list_get(lista_colasMulti, i);

            if (!queue_is_empty(cola->cola))
            {
                colaElegida = cola;
                break;
            }
        }

        pthread_mutex_unlock(&mutex_lista_colasMulti);

        if (colaElegida == NULL)
        {
            pthread_mutex_unlock(&cpu->mutex);
            log_error(kernel_log, "CMN: sem_ready activo pero no hay procesos en colas multinivel");
            return;
        }

        if (strcmp(colaElegida->algoritmo, "FIFO") == 0)
        {
            // pthread_mutex_unlock(&cpu->mutex);
            FIFO_CMN(cpu, colaElegida);
        }
        else if (strcmp(colaElegida->algoritmo, "RR") == 0)
        {
            // pthread_mutex_unlock(&cpu->mutex);
            RR_CMN(cpu, colaElegida);
        }
        else
        {
            log_error(kernel_log, "CMN: algoritmo no reconocido: %s", colaElegida->algoritmo);
        }
        pthread_mutex_unlock(&cpu->mutex);
        return;
    }
    pthread_mutex_unlock(&cpu->mutex);

    t_proceso *procesoEjecutando = NULL;

    pthread_mutex_lock(&mutex_procesos_exec);

    for (int i = 0; i < list_size(procesos_exec); i++)
    {
        t_proceso *p = list_get(procesos_exec, i);

        if (p->pid == cpu->procesoEjecutando)
        {
            procesoEjecutando = p;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_procesos_exec);

    if (procesoEjecutando == NULL)
    {
        return;
    }

    colas_multiNivel *colaDelProceso = NULL;
    colas_multiNivel *colaMasPrioritaria = NULL;

    pthread_mutex_lock(&mutex_lista_colasMulti);

    for (int i = 0; i < list_size(lista_colasMulti); i++)
    {
        colas_multiNivel *cola = list_get(lista_colasMulti, i);

        if (cola->prioridad == procesoEjecutando->prioridad)
        {
            colaDelProceso = cola;
        }

        if (cola->prioridad < procesoEjecutando->prioridad &&
            !queue_is_empty(cola->cola))
        {
            colaMasPrioritaria = cola;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_colasMulti);

    if (colaMasPrioritaria != NULL)
    {
        pthread_mutex_lock(&colaMasPrioritaria->mutex);
        t_proceso *procesoNuevo = queue_peek(colaMasPrioritaria->cola);
        pthread_mutex_unlock(&colaMasPrioritaria->mutex);

        if (procesoNuevo != NULL)
        {
        log_info(kernel_log,
                "## (%d) Prioridad: %d - Desalojado por cola mas prioritaria por el proceso %d con prioridad %d", procesoEjecutando->pid, procesoEjecutando->prioridad, procesoNuevo->pid, procesoNuevo->prioridad);
        }
        
        pthread_mutex_lock(&mutex_procesos_exec);
        list_remove_element(procesos_exec, procesoEjecutando);
        pthread_mutex_unlock(&mutex_procesos_exec);

        enviar_desalojo_por_prioridad(cpu);
        return;
    }

    if (colaDelProceso != NULL &&
        strcmp(colaDelProceso->algoritmo, "RR") == 0)
    {
        long long tiempo = tiempo_actual_ms() - cpu->tiempo_ejecutando;

        log_warning(kernel_log,
                    "CMN RR: PID %d tiempo=%lld quantum=%d",
                    procesoEjecutando->pid,
                    tiempo,
                    RR_QUANTUM);

        if (tiempo >= RR_QUANTUM)
        {
            pthread_mutex_lock(&mutex_procesos_exec);
            list_remove_element(procesos_exec, procesoEjecutando);
            pthread_mutex_unlock(&mutex_procesos_exec);

            int pid2 = procesoEjecutando->pid;
            enviar_desalojo_fin_quantum(cpu);
            log_info(kernel_log, "## (%d) - Desalojado por fin de quantum", pid2);
            return;
        }
    }

    return;
}

void mandar_proceso_a_cpu(t_proceso *proceso, t_cpu *cpu)
{
    t_paquete *paquete = crear_paquete(PROCESO);
    // pthread_mutex_lock(&cpu->mutex);
    cpu->tiempo_ejecutando = tiempo_actual_ms();
    cpu->esta_ocupada = true;
    proceso->estado = EXEC;
    cpu->procesoEjecutando = proceso->pid;
    // pthread_mutex_unlock(&cpu->mutex);

    agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
    log_error(kernel_log, "MANDANDO PID %d a fd %d", proceso->pid, cpu->fd_cpu);
    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
    log_warning(kernel_log, "proceso con PID: %d se manda a ejecutar", proceso->pid);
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
    if (compactacion)
    {
        sem_post(&sem_ready);
        return;
    }
    pthread_mutex_lock(&cola->mutex);

    if (queue_is_empty(cola->cola))
    {

        pthread_mutex_unlock(&cola->mutex);
        sem_post(&sem_ready);
        return;
    }

    t_proceso *proceso = queue_pop(cola->cola);

    pthread_mutex_unlock(&cola->mutex);

    pthread_mutex_lock(&mutex_cola_ready);
    log_info(kernel_log, "cola ready");
    sacar_proceso_por_pid(proceso->pid, cola_ready);
    pthread_mutex_unlock(&mutex_cola_ready);

    proceso->estado = EXEC;

    pthread_mutex_lock(&mutex_cola_exec);
    queue_push(cola_exec, proceso);
    pthread_mutex_unlock(&mutex_cola_exec);

    log_info(kernel_log, "## (%d) Pasa del estado READY al estado EXEC", proceso->pid);

    pthread_mutex_lock(&mutex_procesos_exec);
    list_add(procesos_exec, proceso);
    pthread_mutex_unlock(&mutex_procesos_exec);

    mandar_proceso_a_cpu(proceso, cpu);
}

void RR_CMN(t_cpu *cpu, colas_multiNivel *cola)
{

    if (compactacion)
    {
        sem_post(&sem_ready);
        return;
    }
    pthread_mutex_lock(&cola->mutex);

    if (queue_is_empty(cola->cola))
    {
        pthread_mutex_unlock(&cola->mutex);
        sem_post(&sem_ready);
        return;
    }

    t_proceso *proceso = queue_pop(cola->cola);

    pthread_mutex_unlock(&cola->mutex);

    pthread_mutex_lock(&mutex_cola_ready);
    log_info(kernel_log, "colar ready");
    sacar_proceso_por_pid(proceso->pid, cola_ready);
    pthread_mutex_unlock(&mutex_cola_ready);

    proceso->estado = EXEC;

    pthread_mutex_lock(&mutex_cola_exec);
    queue_push(cola_exec, proceso);
    pthread_mutex_unlock(&mutex_cola_exec);
    log_info(kernel_log, "## (%d) Pasa del estado READY al estado EXEC", proceso->pid);

    pthread_mutex_lock(&mutex_procesos_exec);
    list_add(procesos_exec, proceso);
    pthread_mutex_unlock(&mutex_procesos_exec);

    mandar_proceso_a_cpu(proceso, cpu);
}

long long tiempo_actual_ms()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    // log_warning(kernel_log,"el tiempo actual es %lld",tv.tv_sec * 1000LL + tv.tv_usec / 1000LL);
    return tv.tv_sec * 1000LL + tv.tv_usec / 1000LL;
}
