#include "../headers/planificadores.h"
#include "../headers/atender.h"
#include "../headers/algoritmos.h"

char *mostrar_proc(void *elem)
{
    if (elem == NULL)
    {
        return "Seg Null WTF";
    }

    t_proceso *proceso = (t_proceso *)elem;

    char *resultado = malloc(64);

    if (resultado != NULL)
    {
        snprintf(resultado, 64, "Proc_k{PID:%d}\n", proceso->pid);
    }

    return resultado;
}

char *mostrar_lista(
    char *inicio,
    t_list *lista,
    char *(*elemento_printer)(void *))
{
    if (lista == NULL || list_is_empty(lista))
    {
        return strdup("lista vacia");
    }

    size_t capacidad = 256;
    size_t longitud = 0;

    char *resultado = malloc(capacidad);

    if (resultado == NULL)
    {
        return NULL;
    }

    resultado[0] = '\0';

    size_t longitud_inicio = strlen(inicio) + 2;

    if (longitud_inicio >= capacidad)
    {
        capacidad = longitud_inicio + 128;
        resultado = realloc(resultado, capacidad);

        if (resultado == NULL)
        {
            return NULL;
        }
    }

    longitud += snprintf(
        resultado + longitud,
        capacidad - longitud,
        "%s\n",
        inicio);

    for (int i = 0; i < list_size(lista); i++)
    {
        char *texto_elemento = elemento_printer(list_get(lista, i));

        if (texto_elemento == NULL)
        {
            continue;
        }

        size_t longitud_elemento = strlen(texto_elemento);

        if (longitud + longitud_elemento + 1 >= capacidad)
        {
            while (longitud + longitud_elemento + 1 >= capacidad)
            {
                capacidad *= 2;
            }

            char *nuevo_resultado = realloc(resultado, capacidad);

            if (nuevo_resultado == NULL)
            {
                free(resultado);
                free(texto_elemento);
                return NULL;
            }

            resultado = nuevo_resultado;
        }

        memcpy(
            resultado + longitud,
            texto_elemento,
            longitud_elemento + 1);

        longitud += longitud_elemento;
        free(texto_elemento);
    }

    return resultado;
}

static t_cpu *buscar_cpu_libre(void)
{
    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        t_cpu *cpu = list_get(cpus_conectadas, i);

        if (cpu == NULL)
        {
            continue;
        }

        pthread_mutex_lock(&cpu->mutex);

        bool esta_libre = !cpu->esta_ocupada;

        pthread_mutex_unlock(&cpu->mutex);

        if (esta_libre)
        {
            return cpu;
        }
    }

    return NULL;
}

static colas_multiNivel *buscar_cola_cmn_por_prioridad(int prioridad)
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

void plani_largo()
{
    log_warning(
        kernel_log,
        "Estoy esperando un nuevo proceso de la cola NEW");

    sem_wait(&sem_new);

    pthread_mutex_lock(&mutex_cola_new);

    t_proceso *proceso = queue_pop(cola_new);

    pthread_mutex_unlock(&mutex_cola_new);

    if (proceso == NULL)
    {
        log_error(
            kernel_log,
            "sem_new activo, pero cola_new estaba vacia");
        return;
    }

    if (proceso->pid == 0)
    {
        enviar_proceso_a_memoria(proceso);
    }

    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
    {
        colas_multiNivel *cola =
            buscar_cola_cmn_por_prioridad(proceso->prioridad);

        if (cola == NULL)
        {
            log_error(
                kernel_log,
                "No existe una cola CMN para la prioridad %d del PID %d",
                proceso->prioridad,
                proceso->pid);

            pthread_mutex_lock(&mutex_cola_new);
            queue_push(cola_new, proceso);
            pthread_mutex_unlock(&mutex_cola_new);

            sem_post(&sem_new);
            usleep(10 * 1000);
            return;
        }
        if (proceso_esta_en_cola(cola->cola, proceso))
        {
            log_error(
                kernel_log,
                "INTENTO DUPLICADO ALGORITMO CMN: ptr=%p pid=%d prioridad=%d",
                (void *)proceso,
                proceso->pid,
                proceso->prioridad);

            abort();
        }
        pthread_mutex_lock(&cola->mutex);
        queue_push(cola->cola, proceso);
        pthread_mutex_unlock(&cola->mutex);
    }

    /*
     * Se conserva cola_ready también para CMN porque el resto del proyecto
     * todavía la usa como representación general del estado READY.
     */
    pthread_mutex_lock(&mutex_cola_ready);
    queue_push(cola_ready, proceso);
    pthread_mutex_unlock(&mutex_cola_ready);

    proceso->estado = READY;

    log_info(
        kernel_log,
        "## (%d) Pasa del estado NEW al estado READY",
        proceso->pid);

    

    /*
     * El desalojo por prioridad se revisa cuando aparece un proceso nuevo
     * en READY. No debe esperar a que exista una CPU libre.
     */
   /*  if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
    {
        pthread_mutex_lock(&mutex_lista_cpu); */
        revisar_desalojo_por_prioridad(proceso);
      /*   pthread_mutex_unlock(&mutex_lista_cpu);
    } */
    sem_post(&sem_ready);
}

void plani_corto()
{
    if (compactacion)
    {
        sem_post(&sem_ready);
        sem_post(&sem_cpu_libre);
        usleep(10 * 1000);
        return;
    }

    pthread_mutex_lock(&mutex_lista_cpu);
    t_cpu *cpu = buscar_cpu_libre();
    pthread_mutex_unlock(&mutex_lista_cpu);

    if (cpu == NULL)
    {
        log_error(
            kernel_log,
            "sem_cpu_libre activo, pero no se encontro una CPU libre");

        sem_post(&sem_ready);
        //sem_post(&sem_cpu_libre);
        return;
    }

    if (strcmp(PLANIFICATION_ALGORITHM, "FIFO") == 0)
    {
        FIFO(cpu);
    }
    else if (strcmp(PLANIFICATION_ALGORITHM, "RR") == 0)
    {
        RR(cpu);
    }
    else if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
    {
        CMN(cpu);
    }
    else
    {
        log_error(
            kernel_log,
            "Algoritmo de planificacion desconocido: %s",
            PLANIFICATION_ALGORITHM);

        sem_post(&sem_ready);
        sem_post(&sem_cpu_libre);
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
    plani_medio();
}

void planificar_corto()
{
    while (1)
    {
        /*
         * sem_ready reserva un proceso READY.
         * sem_cpu_libre reserva una CPU libre.
         *
         * Los desalojos no pasan por este camino.
         */
        sem_wait(&sem_ready);
        sem_wait(&sem_cpu_libre);

        plani_corto();
    }
}

void enviar_proceso_a_memoria(t_proceso *proceso)
{
    t_paquete *paquete = crear_paquete(NUEVO);

    agregar_a_paquete(
        paquete,
        &proceso->pid,
        sizeof(int));

    int tamanio_path = strlen(proceso->path_archivo);

    agregar_a_paquete(
        paquete,
        &tamanio_path,
        sizeof(int));

    agregar_a_paquete(
        paquete,
        proceso->path_archivo,
        tamanio_path);

    enviar_paquete(paquete, fd_memoria);
    eliminar_paquete(paquete);

    log_info(
        kernel_log,
        "Envie paquete NUEVO a memoria para PID %d",
        proceso->pid);
    sem_wait(&sem_confirmacionMem);
}

void chequeo_suspension()
{

    while (1)
    {
        sem_wait(&sem_cola_block);

        pthread_mutex_lock(&mutex_cola_block);

        if (queue_is_empty(cola_block)){
            pthread_mutex_unlock(&mutex_cola_block);
            continue;
        }

        long long ahora = tiempo_actual_pb();
        t_proceso *proceso = list_get(cola_block->elements, 0);

        if (proceso == NULL)
        {
            // sem_post(&sem_cola_block);
            abort();
        }

        long long tiempo_bloqueado =
            ahora - proceso->tiempo_block;

        if (tiempo_bloqueado < SUSPENSION_TIMEOUT)
        {
            sem_post(&sem_cola_block);
            pthread_mutex_unlock(&mutex_cola_block);
            usleep((SUSPENSION_TIMEOUT / 2)*1000);
            continue;
        }

        sacar_proceso_por_pid(
            proceso->pid,
            cola_block);

        proceso->estado = SUSP_BLOCK;

        pthread_mutex_unlock(&mutex_cola_block);

        pthread_mutex_lock(&mutex_cola_suspBlock);
        queue_push(cola_suspBlock, proceso);
        pthread_mutex_unlock(&mutex_cola_suspBlock);

        log_info(
            kernel_log,
            "Proceso %d suspendido por tiempo de bloqueo",
            proceso->pid);
            log_info(kernel_log, "## (%d) Pasa del estado BLOCK al estado SUSP_BLOCK", proceso->pid);

        aviso_mem_suspension(
            proceso->pid,
            fd_memoria);

    //     pthread_mutex_lock(&mutex_cola_block);

    //     cantidad = queue_size(cola_block);
    //    //i = -1;

    //     pthread_mutex_unlock(&mutex_cola_block);
    }
}
