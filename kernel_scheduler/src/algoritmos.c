#include "../headers/algoritmos.h"
#include <sys/time.h>
#include <unistd.h>

typedef struct
{
    t_cpu *cpu;
    int pid;
    int quantum;
} t_timer_quantum;

static t_proceso *sacar_siguiente_ready()
{
    if(queue_is_empty(cola_ready)){
        return NULL;
    }
    pthread_mutex_lock(&mutex_cola_ready);

    t_proceso *proceso = queue_pop(cola_ready);

    pthread_mutex_unlock(&mutex_cola_ready);

    return proceso;
}

static void agregar_a_exec(t_proceso *proceso)
{
    proceso->estado = EXEC;

    pthread_mutex_lock(&mutex_cola_exec);
    queue_push(cola_exec, proceso);
    pthread_mutex_unlock(&mutex_cola_exec);
}

static colas_multiNivel *buscar_cola_por_prioridad(int prioridad)
{
    colas_multiNivel *cola_encontrada = NULL;

    pthread_mutex_lock(&mutex_lista_colasMulti);

    for (int i = 0; i < list_size(lista_colasMulti); i++)
    {
        colas_multiNivel *cola = list_get(lista_colasMulti, i);

        if (cola != NULL && cola->prioridad == prioridad)
        {
            cola_encontrada = cola;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_colasMulti);

    return cola_encontrada;
}

static t_proceso *buscar_proceso_exec_por_pid(int pid)
{
    t_proceso *proceso_encontrado = NULL;

    pthread_mutex_lock(&mutex_procesos_exec);

    for (int i = 0; i < list_size(procesos_exec); i++)
    {
        t_proceso *proceso = list_get(procesos_exec, i);

        if (proceso != NULL && proceso->pid == pid)
        {
            proceso_encontrado = proceso;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_procesos_exec);

    return proceso_encontrado;
}

static void *esperar_fin_quantum(void *arg)
{
    t_timer_quantum *timer = (t_timer_quantum *)arg;

    usleep(timer->quantum * 1000);

    pthread_mutex_lock(&timer->cpu->mutex);

    bool mismo_proceso =
        timer->cpu->esta_ocupada &&
        timer->cpu->procesoEjecutando == timer->pid;

    bool puede_desalojar =
        mismo_proceso &&
        !timer->cpu->desalojo_pendiente &&
        !compactacion;

    if (puede_desalojar)
    {
        timer->cpu->desalojo_pendiente = true;
    }

    pthread_mutex_unlock(&timer->cpu->mutex);

    if (puede_desalojar)
    {
        log_info(
            kernel_log,
            "## (%d) - Solicitud de desalojo por fin de quantum",
            timer->pid);

        enviar_desalojo_fin_quantum(timer->cpu);
    }

    free(timer);
    return NULL;
}

void iniciar_timer_quantum(
    t_cpu *cpu,
    int pid)
{
    t_timer_quantum *timer =
        malloc(sizeof(t_timer_quantum));

    if (timer == NULL)
    {
        log_error(
            kernel_log,
            "No se pudo reservar memoria para el timer del PID %d",
            pid);
        return;
    }

    timer->cpu = cpu;
    timer->pid = pid;
    timer->quantum = RR_QUANTUM;

    pthread_t hilo_quantum;

    int resultado = pthread_create(
        &hilo_quantum,
        NULL,
        esperar_fin_quantum,
        timer);

    if (resultado != 0)
    {
        log_error(
            kernel_log,
            "No se pudo crear el hilo de quantum para PID %d",
            pid);

        free(timer);
        return;
    }

    pthread_detach(hilo_quantum);
}

void FIFO(t_cpu *cpu)
{
    if (compactacion)
    {
        sem_post(&sem_ready);
        sem_post(&sem_cpu_libre);
        return;
    }

    t_proceso *proceso = sacar_siguiente_ready();

    if (proceso == NULL)
    {
        log_error(
            kernel_log,
            "FIFO: sem_ready activo, pero cola_ready estaba vacia");

        sem_post(&sem_cpu_libre);
        return;
    }

    agregar_a_exec(proceso);
    mandar_proceso_a_cpu(proceso, cpu);

    log_info(
        kernel_log,
        "## (%d) Pasa del estado READY al estado EXEC",
        proceso->pid);
}

void RR(t_cpu *cpu)
{
    if (compactacion)
    {
        sem_post(&sem_ready);
        sem_post(&sem_cpu_libre);
        return;
    }

    t_proceso *proceso = sacar_siguiente_ready();

    if (proceso == NULL)
    {
        log_error(
            kernel_log,
            "RR: sem_ready activo, pero cola_ready estaba vacia");

        sem_post(&sem_cpu_libre);
        return ;
    }

    agregar_a_exec(proceso);
    mandar_proceso_a_cpu(proceso, cpu);
    iniciar_timer_quantum(cpu, proceso->pid);

    log_info(
        kernel_log,
        "## (%d) Pasa del estado READY al estado EXEC",
        proceso->pid);
}

void CMN(t_cpu *cpu)
{
    if (compactacion)
    {
        sem_post(&sem_ready);
        sem_post(&sem_cpu_libre);
        return;
    }

    colas_multiNivel *cola_elegida = NULL;

    pthread_mutex_lock(&mutex_lista_colasMulti);

    for (int i = 0; i < list_size(lista_colasMulti); i++)
    {
        colas_multiNivel *cola = list_get(lista_colasMulti, i);

        if (cola == NULL)
        {
            continue;
        }

        pthread_mutex_lock(&cola->mutex);

        bool tiene_procesos =
            !queue_is_empty(cola->cola);

        pthread_mutex_unlock(&cola->mutex);

        if (tiene_procesos)
        {
            cola_elegida = cola;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_colasMulti);

    if (cola_elegida == NULL)
    {
        log_error(
            kernel_log,
            "CMN: sem_ready activo, pero no hay procesos en las colas multinivel");

        sem_post(&sem_cpu_libre);
        return;
    }

    if (strcmp(cola_elegida->algoritmo, "FIFO") == 0)
    {
        FIFO_CMN(cpu, cola_elegida);
    }
    else if (strcmp(cola_elegida->algoritmo, "RR") == 0)
    {
        RR_CMN(cpu, cola_elegida);
    }
    else
    {
        log_error(
            kernel_log,
            "CMN: algoritmo no reconocido: %s",
            cola_elegida->algoritmo);

        sem_post(&sem_ready);
        sem_post(&sem_cpu_libre);
    }
}

void mandar_proceso_a_cpu(
    t_proceso *proceso,
    t_cpu *cpu)
{
    t_paquete *paquete = crear_paquete(PROCESO);

    pthread_mutex_lock(&cpu->mutex);

    cpu->tiempo_ejecutando = tiempo_actual_ms();
    cpu->esta_ocupada = true;
    cpu->procesoEjecutando = proceso->pid;
    cpu->desalojo_pendiente = false;

    pthread_mutex_unlock(&cpu->mutex);

    proceso->estado = EXEC;

    agregar_a_paquete(
        paquete,
        &proceso->pid,
        sizeof(int));

    log_info(
        kernel_log,
        "Mandando PID %d a CPU fd=%d",
        proceso->pid,
        cpu->fd_cpu);

    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
}

void enviar_desalojo_fin_quantum(t_cpu *cpu)
{
    t_paquete *paquete = crear_paquete(FIN_QUANTUM);

    int valor = 1;

    agregar_a_paquete(
        paquete,
        &valor,
        sizeof(int));

    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
}

void enviar_desalojo_por_prioridad(t_cpu *cpu)
{
    t_paquete *paquete = crear_paquete(DESALOJO);

    int valor = 1;

    agregar_a_paquete(
        paquete,
        &valor,
        sizeof(int));

    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
}

void FIFO_CMN(t_cpu *cpu,colas_multiNivel *cola)
{
    if (compactacion)
    {
        sem_post(&sem_ready);
        sem_post(&sem_cpu_libre);
        return;
    }
    pthread_mutex_lock(&mutex_cola_ready);
    pthread_mutex_lock(&cola->mutex);

    t_proceso *proceso = queue_pop(cola->cola);
    log_warning(kernel_log,"FIFO_CMN POP: proceso=%p pid=%d cola=%p restantes=%d", (void *)proceso,proceso != NULL ? proceso->pid : -1, (void *)cola->cola, queue_size(cola->cola));
    // pthread_mutex_unlock(&cola->mutex);

    if (proceso == NULL)
    {
        log_error(kernel_log,"FIFO_CMN: la cola elegida estaba vacia");

        pthread_mutex_unlock(&mutex_cola_ready);
        pthread_mutex_unlock(&cola->mutex);

        sem_post(&sem_cpu_libre);
        return;
    }

    // pthread_mutex_lock(&mutex_cola_ready);
    sacar_proceso_por_pid(proceso->pid, cola_ready);
    pthread_mutex_unlock(&cola->mutex);
    pthread_mutex_unlock(&mutex_cola_ready);

    agregar_a_exec(proceso);

    pthread_mutex_lock(&mutex_procesos_exec);
    list_add(procesos_exec, proceso);
    pthread_mutex_unlock(&mutex_procesos_exec);

    mandar_proceso_a_cpu(proceso, cpu);

    log_info(
        kernel_log,
        "## (%d) Pasa del estado READY al estado EXEC",
        proceso->pid);
}

void RR_CMN(
    t_cpu *cpu,
    colas_multiNivel *cola)
{
    if (compactacion)
    {
        sem_post(&sem_ready);
        sem_post(&sem_cpu_libre);
        return;
    }

    pthread_mutex_lock(&cola->mutex);

    t_proceso *proceso = queue_pop(cola->cola);

    pthread_mutex_unlock(&cola->mutex);

    if (proceso == NULL)
    {
        log_error(
            kernel_log,
            "RR_CMN: la cola elegida estaba vacia");

        sem_post(&sem_cpu_libre);
        return;
    }

    pthread_mutex_lock(&mutex_cola_ready);
    sacar_proceso_por_pid(proceso->pid, cola_ready);
    pthread_mutex_unlock(&mutex_cola_ready);

    agregar_a_exec(proceso);

    pthread_mutex_lock(&mutex_procesos_exec);
    list_add(procesos_exec, proceso);
    pthread_mutex_unlock(&mutex_procesos_exec);

    mandar_proceso_a_cpu(proceso, cpu);
    iniciar_timer_quantum(cpu, proceso->pid);

    log_info(
        kernel_log,
        "## (%d) Pasa del estado READY al estado EXEC",
        proceso->pid);
}
void revisar_desalojo_por_prioridad(t_proceso *proceso_nuevo)
{
    if (proceso_nuevo == NULL)
        return;

    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") != 0)
        return;

    if (!QUEUE_PREEMPTION || compactacion)
        return;

    t_cpu *cpu_elegida = NULL;
    int pid_elegido = -1;
    int prioridad_elegida = -1;
    bool hay_cpu_libre = false;

    pthread_mutex_lock(&mutex_lista_cpu);

    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        t_cpu *cpu = list_get(cpus_conectadas, i);

        if (cpu == NULL)
            continue;

        pthread_mutex_lock(&cpu->mutex);

        bool esta_libre =
            !cpu->esta_ocupada &&
            cpu->procesoEjecutando == -1;

        bool candidata =
            cpu->esta_ocupada &&
            cpu->procesoEjecutando != -1 &&
            !cpu->desalojo_pendiente;

        int pid_ejecutando = cpu->procesoEjecutando;

        pthread_mutex_unlock(&cpu->mutex);

        if (esta_libre)
        {
            hay_cpu_libre = true;
            break;
        }

        if (!candidata)
            continue;

        t_proceso *proceso_ejecutando =
            buscar_proceso_exec_por_pid(pid_ejecutando);

        if (proceso_ejecutando == NULL)
        {
            log_warning(
                kernel_log,
                "CMN: PID %d figura en CPU pero no en procesos_exec",
                pid_ejecutando);
            continue;
        }

        if (proceso_nuevo->prioridad >= proceso_ejecutando->prioridad)
            continue;

        if (cpu_elegida == NULL ||
            proceso_ejecutando->prioridad > prioridad_elegida)
        {
            cpu_elegida = cpu;
            pid_elegido = proceso_ejecutando->pid;
            prioridad_elegida = proceso_ejecutando->prioridad;
        }
    }

    if (hay_cpu_libre || cpu_elegida == NULL)
    {
        pthread_mutex_unlock(&mutex_lista_cpu);
        return;
    }

    pthread_mutex_lock(&cpu_elegida->mutex);

    bool sigue_correspondiendo =
        cpu_elegida->esta_ocupada &&
        cpu_elegida->procesoEjecutando == pid_elegido &&
        !cpu_elegida->desalojo_pendiente;

    if (sigue_correspondiendo)
        cpu_elegida->desalojo_pendiente = true;

    pthread_mutex_unlock(&cpu_elegida->mutex);
    pthread_mutex_unlock(&mutex_lista_cpu);

    if (!sigue_correspondiendo)
        return;

    log_info(
        kernel_log,
        "## (%d) - Desalojado por proceso de cola más prioritaria: PID %d - Prioridad %d",
        pid_elegido,
        proceso_nuevo->pid,
        proceso_nuevo->prioridad);

    enviar_desalojo_por_prioridad(cpu_elegida);
}

long long tiempo_actual_ms()
{
    struct timeval tv;

    gettimeofday(&tv, NULL);

    return tv.tv_sec * 1000LL +
           tv.tv_usec / 1000LL;
}
bool proceso_esta_en_cola(t_queue *cola, t_proceso *proceso)
{
    if (cola == NULL || proceso == NULL)
        return false;

    for (int i = 0; i < list_size(cola->elements); i++)
    {
        t_proceso *actual =
            list_get(cola->elements, i);

        if (actual == proceso)
            return true;

        if (actual != NULL &&
            actual->pid == proceso->pid)
        {
            return true;
        }
    }

    return false;
}
