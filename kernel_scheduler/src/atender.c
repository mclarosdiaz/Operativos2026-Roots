#include "../headers/atender.h"
#include <sys/time.h>

bool compactacion;
int cpus;

pthread_mutex_t mutex_lista_cpu;
pthread_mutex_t mutex_lista_io;
pthread_mutex_t mutex_lista_proceso;
pthread_mutex_t mutex_id_io;
pthread_mutex_t mutex_pid;
pthread_mutex_t mutex_cola_ready;
pthread_mutex_t mutex_cola_block;
pthread_mutex_t mutex_cola_new;
pthread_mutex_t mutex_lista_mutex;
pthread_mutex_t mutex_cola_exec;
pthread_mutex_t mutex_procesos_exec;
pthread_mutex_t mutex_lista_colasMulti;
pthread_mutex_t mutex_pedidos;
pthread_mutex_t mutex_cola_suspReady;
pthread_mutex_t mutex_cola_suspBlock;
pthread_mutex_t mutex_flag_cpus;

t_list *cpus_conectadas;
t_list *ios_conectadas;
t_list *lista_procesos;
t_list *mutex_creados;
t_list *lista_colasMulti;
t_list *procesos_exec;

t_queue *cola_new;
t_queue *cola_ready;
t_queue *cola_exec;
t_queue *cola_block;
t_queue *cola_suspBlock;
t_queue *cola_suspReady;

sem_t sem_espacio_mem;
sem_t sem_new;
sem_t sem_ready;
/* sem_t espera_FQ; */
// sem_t sem_desuspension;
sem_t sem_cola_block;
sem_t sem_cpu_libre;
sem_t sem_confirmacionMem;

int memoria_disponible;
int prioridadVieja;
int cpusDesalojadas;

void *atender_cpu(void *arg)
{
    t_cpu *conexion = (t_cpu *)arg;

    int fd_cpu = conexion->fd_cpu;
    log_warning(kernel_log, "fd_cpu es %d", fd_cpu);

    bool control_key = 1;
    while (control_key)
    {

        t_paquete *paquete = recibir_paquete(fd_cpu);

        if (paquete == NULL)
        {
            int id_cpu = conexion->id;
            log_warning(kernel_log, "recibir_paquete devolvio NULL");
            if (conexion->esta_ocupada)
            {
                pthread_mutex_lock(&mutex_lista_proceso);
                for (int i = 0; i < list_size(lista_procesos); i++)
                {
                    t_proceso *proceso = list_get(lista_procesos, i);
                    if (conexion->procesoEjecutando == proceso->pid)
                    {
                        pthread_mutex_lock(&mutex_cola_exec);
                        sacar_proceso_por_pid(proceso->pid, cola_exec);
                        pthread_mutex_unlock(&mutex_cola_exec);

                        list_remove_element(lista_procesos, proceso);

                        if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                        {
                            pthread_mutex_lock(&mutex_procesos_exec);
                            for (int k = 0; k < list_size(procesos_exec); k++)
                            {
                                t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                                if (procesoAEliminar->pid == proceso->pid)
                                {
                                    list_remove_element(procesos_exec, procesoAEliminar);
                                    break;
                                }
                            }
                            pthread_mutex_unlock(&mutex_procesos_exec);
                        }

                        finalizar_proceso(proceso, "CPU desconectada");
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_lista_proceso);
            }

            pthread_mutex_lock(&mutex_lista_cpu);
            list_remove_element(cpus_conectadas, conexion);
            cpus = list_size(cpus_conectadas);
            pthread_mutex_unlock(&mutex_lista_cpu);

            close(conexion->fd_cpu);

            log_error(kernel_log, "CPU %d desconectada", id_cpu);
            return NULL;
        }
        if (paquete->cod_op == 0)
        {
            log_warning(kernel_log, "paquete con cod_op==0 (posiblemente paquete vacio)");
            eliminar_paquete(paquete);
            continue;
        }

        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
        case ID:
        {
            int id_cpu = deserializar_int(paquete);
            conexion->id = id_cpu;
            log_info(kernel_log, "## CPU %d Conectada", conexion->id);
            sem_post(&sem_cpu_libre);
            break;
        }
        case STDIN:
        {
            log_info(kernel_log, "## (%d) - Solicitó syscall: STDIN", conexion->procesoEjecutando);

            int desplazamiento5 = 0;
            int tamanio5 = 0;
            int direccion_logica = 0;

            deserializar_stdin(paquete, &desplazamiento5, &direccion_logica, &tamanio5);

            t_pedido *pedido = malloc(sizeof(t_pedido));
            pedido->pid = conexion->procesoEjecutando;
            pedido->tamanio = tamanio5;
            pedido->dir_log = direccion_logica;

            log_info(kernel_log, "STDIN - tamaño: %d - dir logica: %d", tamanio5, direccion_logica);

            pthread_mutex_lock(&mutex_lista_io);
            for (int i = 0; i < list_size(ios_conectadas); i++)
            {
                t_io *io = list_get(ios_conectadas, i);

                if (io->tipo == 2)
                {
                    pthread_mutex_lock(&mutex_lista_proceso);
                    for (int j = 0; j < list_size(lista_procesos); j++)
                    {
                        t_proceso *procesoBloquear = list_get(lista_procesos, j);
                        if (procesoBloquear->pid == conexion->procesoEjecutando)
                        {
                            if (io->libre)
                            {
                                mandar_tamanio_a_io(procesoBloquear, io->fd_io, pedido->tamanio, pedido->pid);

                                pthread_mutex_lock(&mutex_cola_exec);
                                log_info(kernel_log, "cola exec");
                                sacar_proceso_por_pid(procesoBloquear->pid, cola_exec);
                                pthread_mutex_unlock(&mutex_cola_exec);

                                pthread_mutex_lock(&mutex_cola_block);
                                queue_push(cola_block, procesoBloquear);
                                procesoBloquear->tiempo_block = tiempo_actual_pb();
                                pthread_mutex_unlock(&mutex_cola_block);
                                sem_post(&sem_cola_block);
                                procesoBloquear->estado = BLOCK;

                                log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado BLOCK", procesoBloquear->pid);

                                io->libre = false;
                                pthread_mutex_lock(&mutex_pedidos);
                                list_add(io->pedidos, pedido);
                                pthread_mutex_unlock(&mutex_pedidos);

                                if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                {
                                    pthread_mutex_lock(&mutex_procesos_exec);
                                    for (int k = 0; k < list_size(procesos_exec); k++)
                                    {
                                        t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                                        if (procesoAEliminar->pid == procesoBloquear->pid)
                                        {
                                            list_remove_element(procesos_exec, procesoAEliminar);
                                        }
                                    }
                                    pthread_mutex_unlock(&mutex_procesos_exec);
                                }

                                pthread_mutex_lock(&conexion->mutex);
                                conexion->procesoEjecutando = -1;
                                conexion->esta_ocupada = false;
                                pthread_mutex_unlock(&conexion->mutex);
                                sem_post(&sem_cpu_libre);
                                break;
                            }
                            else
                            {
                                pthread_mutex_lock(&mutex_cola_exec);
                                log_info(kernel_log, "colar exec");
                                sacar_proceso_por_pid(procesoBloquear->pid, cola_exec);
                                pthread_mutex_unlock(&mutex_cola_exec);

                                pthread_mutex_lock(&mutex_cola_block);
                                queue_push(cola_block, procesoBloquear);
                                procesoBloquear->tiempo_block = tiempo_actual_pb();
                                pthread_mutex_unlock(&mutex_cola_block);
                                sem_post(&sem_cola_block);
                                procesoBloquear->estado = BLOCK;

                                log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado BLOCK", procesoBloquear->pid);

                                pthread_mutex_lock(&mutex_pedidos);
                                list_add(io->pedidos, pedido);
                                pthread_mutex_unlock(&mutex_pedidos);

                                if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                {
                                    pthread_mutex_lock(&mutex_procesos_exec);
                                    for (int k = 0; k < list_size(procesos_exec); k++)
                                    {
                                        t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                                        if (procesoAEliminar->pid == procesoBloquear->pid)
                                        {
                                            list_remove_element(procesos_exec, procesoAEliminar);
                                        }
                                    }
                                    pthread_mutex_unlock(&mutex_procesos_exec);
                                }

                                pthread_mutex_lock(&conexion->mutex);
                                conexion->procesoEjecutando = -1;
                                conexion->esta_ocupada = false;
                                pthread_mutex_unlock(&conexion->mutex);
                                sem_post(&sem_cpu_libre);

                                break;
                            }
                        }
                    }

                    pthread_mutex_unlock(&mutex_lista_proceso);
                }
            }
            pthread_mutex_unlock(&mutex_lista_io);
            break;
        }
        case STDOUT: // Chequearlo todo
        {
            log_info(kernel_log, "## (%d) - Solicitó syscall: STDOUT", conexion->procesoEjecutando);

            int desplazamiento4 = 0;
            int tamanio4 = 0;
            int direccion_fisica = 0;
            int pid = conexion->procesoEjecutando;

            deserializar_stdin(paquete, &desplazamiento4, &direccion_fisica, &tamanio4);

            log_info(kernel_log, "STDOUT - tamaño: %d - dir logica: %d", tamanio4, direccion_fisica);

            pthread_mutex_lock(&mutex_lista_proceso);
            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *procesoBuscado = list_get(lista_procesos, j);
                if (procesoBuscado->pid == conexion->procesoEjecutando)
                {
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "colar exec");
                    sacar_proceso_por_pid(procesoBuscado->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    pthread_mutex_lock(&mutex_cola_block);
                    queue_push(cola_block, procesoBuscado);
                    procesoBuscado->tiempo_block = tiempo_actual_pb();
                    pthread_mutex_unlock(&mutex_cola_block);
                    sem_post(&sem_cola_block);
                    procesoBuscado->estado = BLOCK;

                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado BLOCK", procesoBuscado->pid);

                    mandar_info_mem(tamanio4, direccion_fisica, pid, fd_memoria);

                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        pthread_mutex_lock(&mutex_procesos_exec);
                        for (int k = 0; k < list_size(procesos_exec); k++)
                        {
                            t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                            if (procesoAEliminar->pid == procesoBuscado->pid)
                            {
                                list_remove_element(procesos_exec, procesoAEliminar);
                            }
                        }
                        pthread_mutex_unlock(&mutex_procesos_exec);
                    }

                    pthread_mutex_lock(&conexion->mutex);
                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    pthread_mutex_unlock(&conexion->mutex);
                    sem_post(&sem_cpu_libre);

                    break;
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);
            break;
        }
        case SLEEP:
        {
            log_info(kernel_log, "## (%d) - Solicitó syscall: SLEEP", conexion->procesoEjecutando);

            int des = 0;
            int *tiempo_ptr = extraer_paquete(paquete, &des, sizeof(int));
            int tiempo = *tiempo_ptr;

            free(tiempo_ptr);
            log_info(kernel_log, "tiempo es %d", tiempo);

            t_pedido *pedido2 = malloc(sizeof(t_pedido));
            pedido2->pid = conexion->procesoEjecutando;
            pedido2->tamanio = tiempo; // TAMANIO ES EL TIEMPO EN SLEEP
            pedido2->dir_log = 0;

            log_info(kernel_log, "antes del mutex de lista io");
            pthread_mutex_lock(&mutex_lista_io);
            for (int i = 0; i < list_size(ios_conectadas); i++)
            {
                log_info(kernel_log, "dentro del for de io sleep");
                t_io *io = list_get(ios_conectadas, i);
                if (io->tipo == 1)
                {
                    log_info(kernel_log, "io tipo 1");
                    pthread_mutex_lock(&mutex_lista_proceso);
                    for (int j = 0; j < list_size(lista_procesos); j++)
                    {

                        t_proceso *procesoBloquear = list_get(lista_procesos, j);
                        if (procesoBloquear->pid == conexion->procesoEjecutando)
                        {
                            if (io->libre)
                            {
                                t_paquete *paquete_io = crear_paquete(SLEEP);
                                agregar_a_paquete(paquete_io, &pedido2->pid, sizeof(int));
                                agregar_a_paquete(paquete_io, &pedido2->tamanio, sizeof(int));
                                pthread_mutex_lock(&mutex_cola_exec);
                                log_info(kernel_log, "colar exec");
                                sacar_proceso_por_pid(procesoBloquear->pid, cola_exec);
                                pthread_mutex_unlock(&mutex_cola_exec);

                                pthread_mutex_lock(&mutex_cola_block);
                                queue_push(cola_block, procesoBloquear);
                                procesoBloquear->tiempo_block = tiempo_actual_pb();
                                pthread_mutex_unlock(&mutex_cola_block);
                                procesoBloquear->estado = BLOCK;
                                sem_post(&sem_cola_block);

                                log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado BLOCK", procesoBloquear->pid);

                                pthread_mutex_lock(&mutex_pedidos);
                                list_add(io->pedidos, pedido2);
                                pthread_mutex_unlock(&mutex_pedidos);

                                enviar_paquete(paquete_io, io->fd_io);
                                eliminar_paquete(paquete_io);
                                io->libre = false;
                                if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                {
                                    pthread_mutex_lock(&mutex_procesos_exec);
                                    for (int k = 0; k < list_size(procesos_exec); k++)
                                    {
                                        t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                                        if (procesoAEliminar->pid == procesoBloquear->pid)
                                        {
                                            list_remove_element(procesos_exec, procesoAEliminar);
                                        }
                                    }
                                    pthread_mutex_unlock(&mutex_procesos_exec);
                                }

                                pthread_mutex_lock(&conexion->mutex);
                                conexion->procesoEjecutando = -1;
                                conexion->esta_ocupada = false;
                                pthread_mutex_unlock(&conexion->mutex);
                                sem_post(&sem_cpu_libre);

                                break;
                            }
                            else
                            {
                                log_warning(kernel_log, "IO SLEEP no esta libre");

                                pthread_mutex_lock(&mutex_cola_exec);
                                log_info(kernel_log, "colar exec");
                                sacar_proceso_por_pid(procesoBloquear->pid, cola_exec);
                                pthread_mutex_unlock(&mutex_cola_exec);

                                pthread_mutex_lock(&mutex_cola_block);
                                queue_push(cola_block, procesoBloquear);
                                procesoBloquear->tiempo_block = tiempo_actual_pb();
                                pthread_mutex_unlock(&mutex_cola_block);
                                procesoBloquear->estado = BLOCK;
                                sem_post(&sem_cola_block);

                                log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado BLOCK", procesoBloquear->pid);

                                pthread_mutex_lock(&mutex_pedidos);
                                list_add(io->pedidos, pedido2);
                                pthread_mutex_unlock(&mutex_pedidos);

                                if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                {
                                    pthread_mutex_lock(&mutex_procesos_exec);
                                    for (int k = 0; k < list_size(procesos_exec); k++)
                                    {
                                        t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                                        if (procesoAEliminar->pid == procesoBloquear->pid)
                                        {
                                            list_remove_element(procesos_exec, procesoAEliminar);
                                        }
                                    }
                                    pthread_mutex_unlock(&mutex_procesos_exec);
                                }

                                pthread_mutex_lock(&conexion->mutex);
                                conexion->procesoEjecutando = -1;
                                conexion->esta_ocupada = false;
                                pthread_mutex_unlock(&conexion->mutex);
                                sem_post(&sem_cpu_libre);

                                break;
                            }
                        }
                    }
                    pthread_mutex_unlock(&mutex_lista_proceso);
                }
                continue;
            }
            pthread_mutex_unlock(&mutex_lista_io);
            break;
        }
        case DESALOJO:
        {
            int pid = deserializar_int(paquete);

            pthread_mutex_lock(&mutex_lista_proceso);

            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *procesoDesalojado = list_get(lista_procesos, j);

                if (pid == procesoDesalojado->pid)
                {
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "colar exec");
                    sacar_proceso_por_pid(procesoDesalojado->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    procesoDesalojado->estado = READY;

                    pthread_mutex_lock(&mutex_cola_ready);
                    queue_push(cola_ready, procesoDesalojado);
                    pthread_mutex_unlock(&mutex_cola_ready);

                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", procesoDesalojado->pid);

                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        pthread_mutex_lock(&mutex_lista_colasMulti);

                        for (int i = 0; i < list_size(lista_colasMulti); i++)
                        {
                            colas_multiNivel *cola = list_get(lista_colasMulti, i);

                            if (procesoDesalojado->prioridad == cola->prioridad)
                            {
                                pthread_mutex_lock(&mutex_procesos_exec);
                                list_remove_element(procesos_exec, procesoDesalojado);
                                pthread_mutex_unlock(&mutex_procesos_exec);

                                /* if (proceso_esta_en_cola(cola->cola, procesoDesalojado))
                                {

                                    log_error(
                                        kernel_log,
                                        "INTENTO DUPLICADO 444 CMN: ptr=%p pid=%d prioridad=%d",
                                        (void *)procesoDesalojado,
                                        procesoDesalojado->pid,
                                        procesoDesalojado->prioridad);

                                    abort();
                                } */
                                pthread_mutex_lock(&cola->mutex);
                                queue_push(cola->cola, procesoDesalojado);
                                pthread_mutex_unlock(&cola->mutex);
                                break;
                            }
                        }

                        pthread_mutex_unlock(&mutex_lista_colasMulti);
                    }

                    pthread_mutex_lock(&conexion->mutex);
                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    conexion->desalojo_pendiente = false;
                    pthread_mutex_unlock(&conexion->mutex);
                    sem_post(&sem_cpu_libre);

                    sem_post(&sem_ready);

                    break;
                }
            }

            pthread_mutex_unlock(&mutex_lista_proceso);

            break;
        }
        case MUTEX_CREATE:
        {
            log_info(kernel_log, "Cree un nuevo mutex");
            t_mutex *mutex = malloc(sizeof(t_mutex));
            int desplazamiento0 = 0;
            mutex->nombre = deserializar_char(paquete, &desplazamiento0);
            /*for(int i1=0 ; i1< list_size(mutex_creados); i1++){
                t_mutex* pruebaMutex = list_get(mutex_creados, i1);
                if(pruebaMutex->nombre == mutex->nombre){
                    log_error(kernel_log, "No se puede crear un mutex ya existente");
                    break;
                }
            }*/
            mutex->ocupado = false;
            mutex->pid_duenio = -1;
            mutex->cola_espera = queue_create();
            mutex->herenciaDePrioridades = false;
            mutex->prioridadViejaProceso = -1;
            pthread_mutex_lock(&mutex_lista_mutex);
            list_add(mutex_creados, mutex);
            pthread_mutex_unlock(&mutex_lista_mutex);

            pthread_mutex_lock(&mutex_lista_proceso);
            for (int z = 0; z < list_size(lista_procesos); z++)
            {
                t_proceso *proceso2 = list_get(lista_procesos, z);
                if (conexion->procesoEjecutando == proceso2->pid)
                {
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "colar exec");
                    sacar_proceso_por_pid(proceso2->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    proceso2->estado = READY;
                    pthread_mutex_lock(&mutex_cola_ready);
                    queue_push(cola_ready, proceso2);
                    pthread_mutex_unlock(&mutex_cola_ready);

                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", proceso2->pid);
                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        for (int j = 0; j < list_size(lista_procesos); j++)
                        {
                            t_proceso *proceso2 = list_get(lista_procesos, j);
                            if (conexion->procesoEjecutando == proceso2->pid)
                            {
                                pthread_mutex_lock(&mutex_lista_colasMulti);
                                for (int k = 0; k < list_size(lista_colasMulti); k++)
                                {
                                    colas_multiNivel *cola = list_get(lista_colasMulti, k);
                                    if (proceso2->prioridad == cola->prioridad)
                                    {
                                        if (proceso_esta_en_cola(cola->cola, proceso2))
                                        {
                                            log_error(
                                                kernel_log,
                                                "INTENTO DUPLICADO 533 CMN: ptr=%p pid=%d prioridad=%d",
                                                (void *)proceso2,
                                                proceso2->pid,
                                                proceso2->prioridad);

                                            abort();
                                        }
                                        pthread_mutex_lock(&cola->mutex);
                                        queue_push(cola->cola, proceso2);
                                        pthread_mutex_unlock(&cola->mutex);

                                        pthread_mutex_lock(&mutex_procesos_exec);
                                        list_remove_element(procesos_exec, proceso2);
                                        pthread_mutex_unlock(&mutex_procesos_exec);
                                        break;
                                    }
                                }
                                pthread_mutex_unlock(&mutex_lista_colasMulti);
                            }
                        }
                    }
                    pthread_mutex_lock(&conexion->mutex);
                    log_info(kernel_log, "soy 488");
                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    pthread_mutex_unlock(&conexion->mutex);
                    log_info(kernel_log, "el tamnanio de la cola ready es %d y de exec es %d", list_size(cola_ready->elements), list_size(cola_exec->elements));
                    sem_post(&sem_ready);
                    sem_post(&sem_cpu_libre);
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);
            break;
        }
        case MUTEX_LOCK:
        {
            bool encontrado1 = false;
            int desplazamiento1 = 0;
            char *mutexPedido = deserializar_char(paquete, &desplazamiento1);

            pthread_mutex_lock(&mutex_lista_mutex);
            if (!list_is_empty(mutex_creados))
            {
                for (int j = 0; j < list_size(mutex_creados); j++)
                {
                    t_mutex *nuevoMutex = list_get(mutex_creados, j);

                    if (strcmp(nuevoMutex->nombre, mutexPedido) == 0)
                    {
                        encontrado1 = true;
                        if (!nuevoMutex->ocupado)
                        {
                            nuevoMutex->ocupado = true;
                            nuevoMutex->pid_duenio = conexion->procesoEjecutando;
                            log_info(kernel_log, "## (%d) Toma el Mutex %s", nuevoMutex->pid_duenio, nuevoMutex->nombre);

                            for (int z = 0; z < list_size(lista_procesos); z++)
                            {
                                t_proceso *proceso2 = list_get(lista_procesos, z);
                                if (conexion->procesoEjecutando == proceso2->pid)
                                {
                                    pthread_mutex_lock(&mutex_cola_exec);
                                    log_info(kernel_log, "colar exec");
                                    sacar_proceso_por_pid(proceso2->pid, cola_exec);
                                    pthread_mutex_unlock(&mutex_cola_exec);

                                    proceso2->estado = READY;
                                    pthread_mutex_lock(&mutex_cola_ready);
                                    queue_push(cola_ready, proceso2);
                                    pthread_mutex_unlock(&mutex_cola_ready);

                                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", proceso2->pid);

                                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                    {
                                        pthread_mutex_lock(&mutex_lista_proceso);
                                        for (int j = 0; j < list_size(lista_procesos); j++)
                                        {
                                            t_proceso *proceso2 = list_get(lista_procesos, j);
                                            if (conexion->procesoEjecutando == proceso2->pid)
                                            {
                                                pthread_mutex_lock(&mutex_lista_colasMulti);
                                                for (int k = 0; k < list_size(lista_colasMulti); k++)
                                                {
                                                    colas_multiNivel *cola = list_get(lista_colasMulti, k);
                                                    if (proceso2->prioridad == cola->prioridad)
                                                    {
                                                        if (proceso_esta_en_cola(cola->cola, proceso2))
                                                        {
                                                            log_error(
                                                                kernel_log,
                                                                "INTENTO DUPLICADO 625 CMN: ptr=%p pid=%d prioridad=%d",
                                                                (void *)proceso2,
                                                                proceso2->pid,
                                                                proceso2->prioridad);

                                                            abort();
                                                        }
                                                        pthread_mutex_lock(&cola->mutex);
                                                        queue_push(cola->cola, proceso2);
                                                        pthread_mutex_unlock(&cola->mutex);

                                                        pthread_mutex_lock(&mutex_procesos_exec);
                                                        list_remove_element(procesos_exec, proceso2);
                                                        pthread_mutex_unlock(&mutex_procesos_exec);
                                                    }
                                                }
                                                pthread_mutex_unlock(&mutex_lista_colasMulti);
                                            }
                                        }
                                        pthread_mutex_unlock(&mutex_lista_proceso);
                                    }
                                    pthread_mutex_lock(&conexion->mutex);
                                    conexion->procesoEjecutando = -1;
                                    conexion->esta_ocupada = false;
                                    pthread_mutex_unlock(&conexion->mutex);
                                    sem_post(&sem_cpu_libre);

                                    sem_post(&sem_ready);
                                }
                            }
                        }
                        else
                        {
                            log_warning(kernel_log, "No puede usar el mutex, ya que otro proceso lo esta utilizando, enconlo proceso %d", conexion->procesoEjecutando);
                            pthread_mutex_lock(&mutex_lista_proceso);
                            for (int i = 0; i < list_size(lista_procesos); i++)
                            {
                                t_proceso *proceso = list_get(lista_procesos, i); // este quiere el mutex

                                log_warning(kernel_log, "estoy antes del if de comparacion");
                                log_info(kernel_log, " lista tiene %d", list_size(lista_procesos));
                                log_info(kernel_log, " proceso pid es %d vs proceso ejecutando %d", proceso->pid, conexion->procesoEjecutando);
                                if (proceso->pid == conexion->procesoEjecutando)
                                {
                                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                    {

                                        for (int j = 0; j < list_size(lista_procesos); j++)
                                        {
                                            t_proceso *proceso2 = list_get(lista_procesos, j); // este tiene el mutex
                                            if (nuevoMutex->pid_duenio == proceso2->pid)
                                            {
                                                if (proceso2->prioridad > proceso->prioridad)
                                                {
                                                    nuevoMutex->prioridadViejaProceso = proceso2->prioridad;
                                                    int prioridadNueva = proceso->prioridad;
                                                    proceso2->prioridad = prioridadNueva;
                                                    nuevoMutex->herenciaDePrioridades = true;
                                                    log_info(kernel_log, "## %d Cambio de prioridad: %d - %d", nuevoMutex->pid_duenio, nuevoMutex->prioridadViejaProceso, proceso2->prioridad);
                                                    break;
                                                }
                                            }
                                        }
                                    }
                                    log_warning(kernel_log, "entre al if");
                                    /* log_warning(kernel_log, "entre al if");
                                    mandar_desalojo_por_ausencia_mutex(conexion);
                                    log_warning(kernel_log, "mande paquete de desalojo por mutexocupado");
                                    enviar_sigo_a_cpu(conexion);
                                    sem_wait(&conexion->desalojo_mutex);
                                    log_warning(kernel_log, "pase sem de desalojo mutex"); */
                                    push_ordenado_por_prioridad(nuevoMutex->cola_espera, proceso);

                                    pthread_mutex_lock(&mutex_cola_exec);
                                    log_info(kernel_log, "colar exec");
                                    sacar_proceso_por_pid(proceso->pid, cola_exec);
                                    pthread_mutex_unlock(&mutex_cola_exec);

                                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                    {
                                        pthread_mutex_lock(&mutex_procesos_exec);
                                        list_remove_element(procesos_exec, proceso);
                                        pthread_mutex_unlock(&mutex_procesos_exec);
                                    }

                                    proceso->estado = BLOCK;
                                    pthread_mutex_lock(&mutex_cola_block);
                                    queue_push(cola_block, proceso);
                                    proceso->tiempo_block = tiempo_actual_pb();
                                    pthread_mutex_unlock(&mutex_cola_block);
                                    sem_post(&sem_cola_block);

                                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado BLOCK", proceso->pid);

                                    pthread_mutex_lock(&conexion->mutex);
                                    conexion->procesoEjecutando = -1;
                                    conexion->esta_ocupada = false;
                                    pthread_mutex_unlock(&conexion->mutex);
                                    sem_post(&sem_cpu_libre);

                                    break;
                                }
                            }
                            pthread_mutex_unlock(&mutex_lista_proceso);
                        }

                        break;
                    }
                }
            }
            pthread_mutex_unlock(&mutex_lista_mutex);
            if (!encontrado1)
            {
                log_warning(kernel_log, "Mutex %s no existe", mutexPedido);
            }
            free(mutexPedido);
            break;
        }
        case MUTEX_UNLOCK:
            // consultar cola primero
            // sacar proceso de block
            {
                bool encontrado = false;
                int desplazamiento2 = 0;
                char *mutexALiberar = deserializar_char(paquete, &desplazamiento2);
                pthread_mutex_lock(&mutex_lista_mutex);
                for (int j = 0; j < list_size(mutex_creados); j++)
                {
                    t_mutex *nuevoMutex = list_get(mutex_creados, j);

                    if (strcmp(nuevoMutex->nombre, mutexALiberar) == 0)
                    {
                        encontrado = true;

                        pthread_mutex_lock(&mutex_lista_proceso);
                        if (nuevoMutex->pid_duenio == conexion->procesoEjecutando)
                        {
                            for (int i = 0; i < list_size(lista_procesos); i++)
                            {
                                t_proceso *proceso2 = list_get(lista_procesos, i);
                                if (conexion->procesoEjecutando == proceso2->pid)
                                {
                                    pthread_mutex_lock(&mutex_cola_exec);
                                    log_info(kernel_log, "colar exec");
                                    sacar_proceso_por_pid(proceso2->pid, cola_exec);
                                    pthread_mutex_unlock(&mutex_cola_exec);

                                    proceso2->estado = READY;
                                    pthread_mutex_lock(&mutex_cola_ready);
                                    queue_push(cola_ready, proceso2);
                                    pthread_mutex_unlock(&mutex_cola_ready);

                                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", proceso2->pid);

                                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                    {
                                        if (nuevoMutex->herenciaDePrioridades)
                                        {

                                            for (int k = 0; k < list_size(lista_procesos); k++)
                                            {
                                                t_proceso *procesoPrioridadVieja = list_get(lista_procesos, k);
                                                if (procesoPrioridadVieja->pid == conexion->procesoEjecutando)
                                                {
                                                    log_info(kernel_log, "## %d Cambio de prioridad: %d - %d", procesoPrioridadVieja->pid, procesoPrioridadVieja->prioridad, nuevoMutex->prioridadViejaProceso);
                                                    procesoPrioridadVieja->prioridad = nuevoMutex->prioridadViejaProceso;
                                                    nuevoMutex->prioridadViejaProceso = -1;
                                                    nuevoMutex->herenciaDePrioridades = false;
                                                }
                                            }
                                        }

                                        for (int j = 0; j < list_size(lista_procesos); j++)
                                        {
                                            t_proceso *proceso2 = list_get(lista_procesos, j);
                                            if (conexion->procesoEjecutando == proceso2->pid)
                                            {
                                                pthread_mutex_lock(&mutex_lista_colasMulti);
                                                for (int k = 0; k < list_size(lista_colasMulti); k++)
                                                {
                                                    colas_multiNivel *cola = list_get(lista_colasMulti, k);
                                                    if (proceso2->prioridad == cola->prioridad)
                                                    {
                                                        if (proceso_esta_en_cola(cola->cola, proceso2))
                                                        {
                                                            log_error(kernel_log, "INTENTO DUPLICADO 812 CMN: ptr=%p pid=%d prioridad=%d", (void *)proceso2, proceso2->pid, proceso2->prioridad);

                                                            abort();
                                                        }
                                                        pthread_mutex_lock(&cola->mutex);
                                                        queue_push(cola->cola, proceso2);
                                                        pthread_mutex_unlock(&cola->mutex);

                                                        pthread_mutex_lock(&mutex_procesos_exec);
                                                        list_remove_element(procesos_exec, proceso2);
                                                        pthread_mutex_unlock(&mutex_procesos_exec);
                                                    }
                                                }
                                                pthread_mutex_unlock(&mutex_lista_colasMulti);
                                            }
                                        }
                                    }

                                    pthread_mutex_lock(&conexion->mutex);
                                    conexion->procesoEjecutando = -1;
                                    conexion->esta_ocupada = false;
                                    pthread_mutex_unlock(&conexion->mutex);

                                    log_info(kernel_log, "## (%d) Libera el Mutex %s", nuevoMutex->pid_duenio, nuevoMutex->nombre);
                                    sem_post(&sem_cpu_libre);
                                    sem_post(&sem_ready);
                                }
                            }

                            if (queue_is_empty(nuevoMutex->cola_espera))
                            {
                                nuevoMutex->ocupado = false;
                                nuevoMutex->pid_duenio = -1;
                            }
                            else
                            {
                                t_proceso *siguiente = queue_pop(nuevoMutex->cola_espera);
                                nuevoMutex->ocupado = true;
                                nuevoMutex->pid_duenio = siguiente->pid;
                                log_info(kernel_log, "## (%d) Toma el Mutex %s", nuevoMutex->pid_duenio, nuevoMutex->nombre);
                                pthread_mutex_lock(&mutex_cola_block);
                                log_info(kernel_log, "colar block");
                                t_proceso *chequeo = sacar_proceso_por_pid(siguiente->pid, cola_block);
                                pthread_mutex_unlock(&mutex_cola_block);
                                if (chequeo == NULL)
                                {
                                    log_info(kernel_log, "proceso con pid: %d no esta en block, busco en susp_block", siguiente->pid);
                                    pthread_mutex_lock(&mutex_cola_suspBlock);
                                    chequeo = sacar_proceso_por_pid(siguiente->pid, cola_suspBlock);
                                    pthread_mutex_unlock(&mutex_cola_suspBlock);

                                    pthread_mutex_lock(&mutex_cola_suspReady);
                                    queue_push(cola_suspReady, chequeo);
                                    pthread_mutex_unlock(&mutex_cola_suspReady);

                                    chequeo->tiempo_suspReady = tiempo_actual_pb();
                                    chequeo->estado = SUSP_RAEDY;

                                    log_info(kernel_log, "## (%d) Pasa del estado SUSP_BLOCK al estado SUSP_READY", chequeo->pid);

                                    // aviso_mem_desuspension(chequeo->pid, fd_memoria); // esta funcion manda pid a memoria para que sepa que se desuspendio un proceso
                                    consultar_por_memoria(chequeo->pid, fd_memoria);
                                }
                                else
                                {

                                    siguiente->estado = READY;

                                    pthread_mutex_lock(&mutex_cola_ready);
                                    queue_push(cola_ready, siguiente);
                                    pthread_mutex_unlock(&mutex_cola_ready);

                                    log_info(kernel_log, "## (%d) Pasa del estado BLOCK al estado READY", siguiente->pid);
                                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                                    {
                                        pthread_mutex_lock(&mutex_lista_colasMulti);
                                        for (int i = 0; i < list_size(lista_colasMulti); i++)
                                        {
                                            colas_multiNivel *cola = list_get(lista_colasMulti, i);
                                            if (cola->prioridad == siguiente->prioridad)
                                            {
                                                if (proceso_esta_en_cola(cola->cola, siguiente))
                                                {
                                                    log_error(kernel_log, "INTENTO DUPLICADO 895 CMN: ptr=%p pid=%d prioridad=%d", (void *)siguiente, siguiente->pid, siguiente->prioridad);

                                                    abort();
                                                }
                                                pthread_mutex_lock(&cola->mutex);
                                                queue_push(cola->cola, siguiente);
                                                pthread_mutex_unlock(&cola->mutex);
                                                break;
                                            }
                                        }
                                        pthread_mutex_unlock(&mutex_lista_colasMulti);
                                    }

                                    sem_post(&sem_ready);
                                }
                            }
                        }
                        pthread_mutex_unlock(&mutex_lista_proceso);
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_lista_mutex);
                if (!encontrado)
                {
                    log_warning(kernel_log, "Mutex %s no existe", mutexALiberar);
                }
                free(mutexALiberar);

                break;
            }
        case MUTEX_OCUPADO:
        {
            pthread_mutex_lock(&conexion->mutex);
            conexion->procesoEjecutando = -1;
            conexion->esta_ocupada = false;
            pthread_mutex_unlock(&conexion->mutex);
            // sem_post(&conexion->desalojo_mutex);
            sem_post(&sem_cpu_libre);
            break;
        }
        case FIN_QUANTUM:
        {
            bool bandera = true;
            int pid = conexion->procesoEjecutando;

            if (pid == -1)
            {
                log_warning(kernel_log, "FIN_QUANTUM ignorado: la CPU ya fue liberada por otro motivo");
                // sem_post(&conexion->espera_FQ);
                break;
            }

            pthread_mutex_lock(&mutex_lista_proceso);
            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *proceso = list_get(lista_procesos, j);
                if (proceso->pid == conexion->procesoEjecutando)
                {
                    bandera = false;
                    log_info(kernel_log, "el pid que se comprar en el finQ es %d", proceso->pid);
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "colar exec");
                    sacar_proceso_por_pid(proceso->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    proceso->estado = READY;

                    pthread_mutex_lock(&mutex_cola_ready);
                    queue_push(cola_ready, proceso);
                    pthread_mutex_unlock(&mutex_cola_ready);

                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", proceso->pid);

                    pthread_mutex_lock(&conexion->mutex);

                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    pthread_mutex_unlock(&conexion->mutex);

                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        pthread_mutex_lock(&mutex_lista_colasMulti);
                        for (int i = 0; i < list_size(lista_colasMulti); i++)
                        {
                            colas_multiNivel *unaCola = list_get(lista_colasMulti, i);
                            if (proceso->prioridad == unaCola->prioridad)
                            {
                                pthread_mutex_lock(&unaCola->mutex);
                                queue_push(unaCola->cola, proceso);
                                pthread_mutex_unlock(&unaCola->mutex);

                                pthread_mutex_lock(&mutex_procesos_exec);
                                list_remove_element(procesos_exec, proceso);
                                pthread_mutex_unlock(&mutex_procesos_exec);
                            }
                        }
                        pthread_mutex_unlock(&mutex_lista_colasMulti);
                    }
                    sem_post(&sem_cpu_libre);
                    sem_post(&sem_ready);
                    break;
                }
            }
            if (bandera)
            {
                if (existe_proceso_en_cola(cola_block, pid))
                {
                    log_info(kernel_log, "Proceso ya fue desalojado por otro motivo");
                }
                else
                {
                    log_error(kernel_log, "NO FUE POSIBLE ENCONTRAR PROCESO CON PID: %d", pid);
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);
            log_warning(kernel_log, "##(%d) desalojo por fin de quantum", pid);
            // sem_post(&conexion->espera_FQ);
            break;
        }
        case MEM_ALLOC:
        {
            int pid = conexion->procesoEjecutando;

            log_info(kernel_log, "## (%d) - Solicitó syscall: MEM_ALLOC", pid);

            int desplazamiento = 0;

            int *id_segmento_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));

            int *tamanio_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));

            if (id_segmento_ptr == NULL || tamanio_ptr == NULL)
            {
                log_error(kernel_log, "MEM_ALLOC mal deserializado para PID %d", pid);

                free(id_segmento_ptr);
                free(tamanio_ptr);
                break;
            }

            int idSegmento = *id_segmento_ptr;
            int tamanio = *tamanio_ptr;

            free(id_segmento_ptr);
            free(tamanio_ptr);

            t_proceso *proceso = NULL;

            for (int i = 0; i < list_size(lista_procesos); i++)
            {
                t_proceso *aux = list_get(lista_procesos, i);

                if (aux != NULL && aux->pid == pid)
                {
                    proceso = aux;
                    break;
                }
            }

            if (proceso == NULL)
            {
                log_error(kernel_log, "No se encontró PID %d para MEM_ALLOC", pid);
                break;
            }

            pthread_mutex_lock(&mutex_cola_exec);

            sacar_proceso_por_pid(proceso->pid, cola_exec);

            pthread_mutex_unlock(&mutex_cola_exec);

            pthread_mutex_lock(&mutex_procesos_exec);

            list_remove_element(procesos_exec, proceso);

            pthread_mutex_unlock(&mutex_procesos_exec);

            proceso->estado = BLOCK;
            pthread_mutex_lock(&mutex_cola_block);

            if (!proceso_esta_en_cola(cola_block, proceso))
            {
                queue_push(cola_block, proceso);
            }
            else
            {
                log_error(kernel_log, "MEM_ALLOC: PID %d ya estaba en cola BLOCK", proceso->pid);
            }

            pthread_mutex_unlock(&mutex_cola_block);
            log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado BLOCK", proceso->pid);

            pthread_mutex_lock(&conexion->mutex);

            conexion->procesoEjecutando = -1;
            conexion->esta_ocupada = false;

            pthread_mutex_unlock(&conexion->mutex);

            t_paquete *paqueteMemAlloc = crear_paquete(MEM_ALLOC);

            agregar_a_paquete(paqueteMemAlloc, &idSegmento, sizeof(int));

            agregar_a_paquete(paqueteMemAlloc, &tamanio, sizeof(int));

            agregar_a_paquete(paqueteMemAlloc, &pid, sizeof(int));

            enviar_paquete(paqueteMemAlloc, fd_memoria);

            eliminar_paquete(paqueteMemAlloc);

            sem_post(&sem_cpu_libre);

            break;
        }
        case MEM_FREE:
        {
            log_info(kernel_log, "## (%d) - Solicitó syscall: MEM_FREE", conexion->procesoEjecutando);

            int desplazamiento = 0;
            t_paquete *paqueteMemFree = crear_paquete(MEM_FREE);
            int *id_segmento_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));

            int idSegmento = *id_segmento_ptr;
            free(id_segmento_ptr);
            agregar_a_paquete(paqueteMemFree, &idSegmento, sizeof(int));

            if (conexion->procesoEjecutando == -1)
            {
                log_error(kernel_log, "El proceso ejecutando es -1");
                abort();
            }
            agregar_a_paquete(paqueteMemFree, &conexion->procesoEjecutando, sizeof(int));
            enviar_paquete(paqueteMemFree, fd_memoria);
            eliminar_paquete(paqueteMemFree);
            for (int i = 0; i < list_size(lista_procesos); i++)
            {
                t_proceso *proceso2 = list_get(lista_procesos, i);
                if (conexion->procesoEjecutando == proceso2->pid)
                {
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "colar exec");
                    sacar_proceso_por_pid(proceso2->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    proceso2->estado = READY;
                    pthread_mutex_lock(&mutex_cola_ready);
                    queue_push(cola_ready, proceso2);
                    pthread_mutex_unlock(&mutex_cola_ready);

                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", proceso2->pid);

                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        for (int k = 0; k < list_size(lista_colasMulti); k++)
                        {
                            colas_multiNivel *cola = list_get(lista_colasMulti, k);
                            if (proceso2->prioridad == cola->prioridad)
                            {
                                if (proceso_esta_en_cola(cola->cola, proceso2))
                                {
                                    log_error(
                                        kernel_log,
                                        "INTENTO DUPLICADO 1156 CMN: ptr=%p pid=%d prioridad=%d",
                                        (void *)proceso2,
                                        proceso2->pid,
                                        proceso2->prioridad);

                                    abort();
                                }
                                pthread_mutex_lock(&cola->mutex);
                                queue_push(cola->cola, proceso2);
                                pthread_mutex_unlock(&cola->mutex);

                                pthread_mutex_lock(&mutex_procesos_exec);
                                list_remove_element(procesos_exec, proceso2);
                                pthread_mutex_unlock(&mutex_procesos_exec);
                            }
                        }
                    }

                    usleep(100);

                    pthread_mutex_lock(&conexion->mutex);
                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    pthread_mutex_unlock(&conexion->mutex);

                    sem_post(&sem_ready);
                    sem_post(&sem_cpu_libre);
                    recorrer_cola_susReady(cola_suspReady);
                }
            }
            break;
        }
        case INIT_PROC:
        {
            log_info(kernel_log, "## (%d) - Solicitó syscall: INIT_PROC", conexion->procesoEjecutando);

            log_info(kernel_log, "me llego init proc");
            int desplazamiento = 0;
            char *path = NULL;
            int prioridad = 0;
            deserializar_path_y_prioridad(paquete, &desplazamiento, &path, &prioridad);

            t_proceso *proceso = malloc(sizeof(t_proceso));
            proceso->pid = asignar_pid();
            proceso->prioridad = prioridad;
            proceso->path_archivo = path;
            proceso->estado = NEW;
            proceso->tiempo_block = 0;
            proceso->tiempo_suspReady = 0;

            pthread_mutex_lock(&mutex_lista_proceso);
            list_add(lista_procesos, proceso);
            pthread_mutex_unlock(&mutex_lista_proceso);

            t_paquete *paqueteMem = crear_paquete(NUEVO);
            agregar_a_paquete(paqueteMem, &proceso->pid, sizeof(int));
            int tamanio2 = strlen(proceso->path_archivo) + 1;
            agregar_a_paquete(paqueteMem, &tamanio2, sizeof(int)); // AVISO A MEMORIA, mando PID y PATH
            agregar_a_paquete(paqueteMem, proceso->path_archivo, tamanio2);
            enviar_paquete(paqueteMem, fd_memoria);
            eliminar_paquete(paqueteMem);

            log_info(kernel_log, "Mande aviso de pid %d a memoria", proceso->pid);

            pthread_mutex_lock(&mutex_cola_new);
            queue_push(cola_new, proceso);
            pthread_mutex_unlock(&mutex_cola_new);
            sem_wait(&sem_confirmacionMem);
            sem_post(&sem_new);

            log_info(kernel_log, "## (%d) Se crea el proceso - Estado: NEW", proceso->pid);

            pthread_mutex_lock(&mutex_lista_proceso);
            for (int i = 0; i < list_size(lista_procesos); i++)
            {
                t_proceso *proceso2 = list_get(lista_procesos, i);
                if (conexion->procesoEjecutando == proceso2->pid)
                {
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "colar exec");
                    sacar_proceso_por_pid(proceso2->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    proceso2->estado = READY;
                    pthread_mutex_lock(&mutex_cola_ready);
                    queue_push(cola_ready, proceso2);
                    pthread_mutex_unlock(&mutex_cola_ready);

                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", proceso2->pid);

                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        for (int k = 0; k < list_size(lista_colasMulti); k++)
                        {
                            colas_multiNivel *cola = list_get(lista_colasMulti, k);
                            if (proceso2->prioridad == cola->prioridad)
                            {
                                if (proceso_esta_en_cola(cola->cola, proceso2))
                                {
                                    log_error(
                                        kernel_log,
                                        "INTENTO DUPLICADO 1257 CMN: ptr=%p pid=%d prioridad=%d",
                                        (void *)proceso2,
                                        proceso2->pid,
                                        proceso2->prioridad);

                                    abort();
                                }
                                pthread_mutex_lock(&cola->mutex);
                                queue_push(cola->cola, proceso2);
                                pthread_mutex_unlock(&cola->mutex);

                                pthread_mutex_lock(&mutex_procesos_exec);
                                list_remove_element(procesos_exec, proceso2);
                                pthread_mutex_unlock(&mutex_procesos_exec);
                            }
                        }
                    }

                    pthread_mutex_lock(&conexion->mutex);
                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    pthread_mutex_unlock(&conexion->mutex);
                    sem_post(&sem_cpu_libre);
                    sem_post(&sem_ready);
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);

            log_info(kernel_log, "Cree proceso %d con prioridad %d", proceso->pid, proceso->prioridad);

            break;
        }
        case EXIT:
        {
            log_info(kernel_log, "## (%d) - Solicitó syscall: EXIT", conexion->procesoEjecutando);

            int des = 0;
            int *pid_ptr =
                extraer_paquete(
                    paquete,
                    &des,
                    sizeof(int));

            int pid = *pid_ptr;
            free(pid_ptr);
            pthread_mutex_lock(&mutex_cola_exec);
            log_info(kernel_log, "colar exec");
            t_proceso *procesoN = sacar_proceso_por_pid(pid, cola_exec);
            pthread_mutex_unlock(&mutex_cola_exec);
            if (procesoN == NULL)
            {
                log_error(kernel_log, "PROCESO ES NULL");
                break;
            }
            pthread_mutex_lock(&conexion->mutex);
            conexion->procesoEjecutando = -1;
            conexion->esta_ocupada = false;
            pthread_mutex_unlock(&conexion->mutex);

            pthread_mutex_lock(&mutex_lista_proceso);
            if (!list_remove_element(lista_procesos, procesoN))
            {
                log_error(kernel_log, "NO se pudo remover el proceso de la lista de procesos");
            }
            pthread_mutex_unlock(&mutex_lista_proceso);

            if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
            {
                pthread_mutex_lock(&mutex_procesos_exec);
                for (int k = 0; k < list_size(procesos_exec); k++)
                {
                    t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                    if (procesoAEliminar->pid == procesoN->pid)
                    {
                        list_remove_element(procesos_exec, procesoAEliminar);
                    }
                }
                pthread_mutex_unlock(&mutex_procesos_exec);
            }
            sem_post(&sem_cpu_libre);
            finalizar_proceso(procesoN, "FINALIZO PROCESO");

            break;
        }
        case BSOD:
        {
            log_info(kernel_log, "Me llego confirmacion de BSOD de CPU");
            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *procesoN = list_get(lista_procesos, j);
                if (conexion->procesoEjecutando == procesoN->pid)
                {
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "cola exec");
                    sacar_proceso_por_pid(procesoN->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    pthread_mutex_lock(&mutex_cola_ready);
                    list_add_in_index(cola_ready->elements, 0, procesoN);
                    pthread_mutex_unlock(&mutex_cola_ready);

                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        pthread_mutex_lock(&mutex_lista_colasMulti);
                        for (int k = 0; k < list_size(lista_colasMulti); k++)
                        {
                            colas_multiNivel *cola = list_get(lista_colasMulti, k);
                            if (procesoN->prioridad == cola->prioridad)
                            {
                                pthread_mutex_lock(&cola->mutex);
                                list_add_in_index(cola->cola->elements, 0, procesoN);
                                pthread_mutex_unlock(&cola->mutex);

                                pthread_mutex_lock(&mutex_procesos_exec);
                                list_remove_element(procesos_exec, procesoN);
                                pthread_mutex_unlock(&mutex_procesos_exec);
                            }
                        }
                        pthread_mutex_unlock(&mutex_lista_colasMulti);
                    }

                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", procesoN->pid);

                    pthread_mutex_lock(&conexion->mutex);
                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    pthread_mutex_unlock(&conexion->mutex);
                    sem_post(&sem_cpu_libre);
                    sem_post(&sem_ready);
                }
            }

            log_info(kernel_log, "mandando paquete a memoria de BSOD");
            t_paquete *paqueteBsod = crear_paquete(BSOD);
            int valor = 1;
            agregar_a_paquete(paqueteBsod, &valor, sizeof(int));
            enviar_paquete(paqueteBsod, fd_memoria);
            eliminar_paquete(paqueteBsod);

            log_info(kernel_log, "Finalizando kernel...");
            finalizar_kernel();
            break;
        }
        case SEG_FAULT:
        {
            int pid_segfault = deserializar_int(paquete);

            pthread_mutex_lock(&mutex_lista_proceso);

            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *proceso_aux = list_get(lista_procesos, j);

                if (proceso_aux != NULL && proceso_aux->pid == pid_segfault)
                {
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "cola exec");
                    sacar_proceso_por_pid(proceso_aux->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    // proceso->estado = EXIT_E;
                    pthread_mutex_lock(&conexion->mutex);
                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    pthread_mutex_unlock(&conexion->mutex);

                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        pthread_mutex_lock(&mutex_procesos_exec);
                        for (int k = 0; k < list_size(procesos_exec); k++)
                        {
                            t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                            if (procesoAEliminar->pid == proceso_aux->pid)
                            {
                                list_remove_element(procesos_exec, procesoAEliminar);
                            }
                        }
                        pthread_mutex_unlock(&mutex_procesos_exec);
                    }

                    list_remove_element(lista_procesos, proceso_aux);

                    sem_post(&sem_cpu_libre);

                    finalizar_proceso(proceso_aux, "SEG_FAULT");
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);
            break;
        }
        case INICIAR_COMPACTACION:
        {
            log_info(kernel_log, "## confirmacion de inicio de compactación de cpu");

            int pid_desalojado = -1;

            pthread_mutex_lock(&conexion->mutex);
            if (conexion->esta_ocupada && conexion->procesoEjecutando != -1)
            {
                pid_desalojado = conexion->procesoEjecutando;
            }
            pthread_mutex_unlock(&conexion->mutex);

            bool todas_confirmaron = false;

            pthread_mutex_lock(&mutex_flag_cpus);
            cpus = cpus - 1;
            if (pid_desalojado != -1)
            {
                cpusDesalojadas++;
            }
            todas_confirmaron = (cpus == 0);
            pthread_mutex_unlock(&mutex_flag_cpus);

            pthread_mutex_lock(&mutex_lista_proceso);
            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *procesoN = list_get(lista_procesos, j);
                if (pid_desalojado == procesoN->pid)
                {
                    pthread_mutex_lock(&mutex_cola_exec);
                    log_info(kernel_log, "cola exec");
                    sacar_proceso_por_pid(procesoN->pid, cola_exec);
                    pthread_mutex_unlock(&mutex_cola_exec);

                    procesoN->estado = READY;

                    pthread_mutex_lock(&mutex_cola_ready);
                    list_add_in_index(cola_ready->elements, 0, procesoN);
                    pthread_mutex_unlock(&mutex_cola_ready);

                    if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        pthread_mutex_lock(&mutex_lista_colasMulti);
                        for (int k = 0; k < list_size(lista_colasMulti); k++)
                        {
                            colas_multiNivel *cola = list_get(lista_colasMulti, k);
                            if (procesoN->prioridad == cola->prioridad)
                            {
                                pthread_mutex_lock(&cola->mutex);
                                list_add_in_index(cola->cola->elements, 0, procesoN);
                                pthread_mutex_unlock(&cola->mutex);

                                pthread_mutex_lock(&mutex_procesos_exec);
                                list_remove_element(procesos_exec, procesoN);
                                pthread_mutex_unlock(&mutex_procesos_exec);
                                break;
                            }
                        }
                        pthread_mutex_unlock(&mutex_lista_colasMulti);
                    }

                    log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", procesoN->pid);

                    pthread_mutex_lock(&conexion->mutex);
                    conexion->procesoEjecutando = -1;
                    conexion->esta_ocupada = false;
                    pthread_mutex_unlock(&conexion->mutex);
                    /* sem_post(&sem_cpu_libre);
                    sem_post(&sem_ready); */
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);
            if (todas_confirmaron)
            {
                t_paquete *paqueteCompactacion = crear_paquete(INICIAR_COMPACTACION);
                int value = 1;
                agregar_a_paquete(paqueteCompactacion, &value, sizeof(int));
                enviar_paquete(paqueteCompactacion, fd_memoria);
                eliminar_paquete(paqueteCompactacion);
            }
            break;
        }
        default:
        {
            log_error(kernel_log, "RECIBI ALGO DESCONOCIDO DE CPU %d", cod_op);
            break;
        }
        }
        eliminar_paquete(paquete);
    }
}

void *atender_io(void *arg)
{
    t_io *conexion = (t_io *)arg;

    int fd_io = conexion->fd_io;
    log_warning(kernel_log, "fd_io es %d", fd_io);

    bool control_key = 1;
    while (control_key)
    {
        t_paquete *paquete = recibir_paquete(fd_io);
        if (paquete == NULL)
        {
            log_warning(kernel_log, "recibir_paquete devolvio NULL");
            break;
        }
        if (paquete->cod_op == 0)
        {
            log_warning(kernel_log, "paquete con cod_op==0 (posiblemente paquete vacio)");
            eliminar_paquete(paquete);
            continue;
        }

        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
        case TIPO_IO:
        {
            t_tipo_io tipoIO = deserializar_int(paquete);
            conexion->tipo = tipoIO;
            log_info(kernel_log, "## IO %d Conectada", conexion->tipo);
            break;
        }
        case FIN_STDIN:
        {
            log_info(kernel_log, "Me llego fin de stdin");

            t_pedido *pedido = list_get(conexion->pedidos, 0);

            enviar_stdin_a_memoria(paquete, pedido);
            log_info(kernel_log, "ENVIE paquete a memoria de fin stdin");

            pthread_mutex_lock(&mutex_lista_proceso);
            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *procesoBloquear = list_get(lista_procesos, j);
                if (procesoBloquear->pid == pedido->pid)
                {
                    log_info(kernel_log, "FIn de stdin pedido por pid: %d", procesoBloquear->pid);
                    pthread_mutex_lock(&mutex_cola_block);
                    log_info(kernel_log, "cola block");
                    t_proceso *chequeo = sacar_proceso_por_pid(procesoBloquear->pid, cola_block);
                    pthread_mutex_unlock(&mutex_cola_block);
                    if (chequeo == NULL)
                    {
                        log_info(kernel_log, "proceso con pid: %d no esta en block, busco en susp_block", procesoBloquear->pid);
                        log_info(kernel_log, "cola susblock");
                        pthread_mutex_lock(&mutex_cola_suspBlock);
                        chequeo = sacar_proceso_por_pid(procesoBloquear->pid, cola_suspBlock);
                        pthread_mutex_unlock(&mutex_cola_suspBlock);
                        pthread_mutex_lock(&mutex_cola_suspReady);
                        queue_push(cola_suspReady, chequeo);
                        pthread_mutex_unlock(&mutex_cola_suspReady);
                        chequeo->tiempo_suspReady = tiempo_actual_pb();
                        chequeo->estado = SUSP_RAEDY;

                        log_info(kernel_log, "## (%d) finalizó IO y pasa a SUSP. READY", chequeo->pid);

                        // aviso_mem_desuspension(chequeo->pid, fd_memoria);
                        consultar_por_memoria(chequeo->pid, fd_memoria);
                    }
                    else
                    {

                        pthread_mutex_lock(&mutex_cola_ready);
                        queue_push(cola_ready, procesoBloquear);
                        pthread_mutex_unlock(&mutex_cola_ready);

                        log_info(kernel_log, "## (%d) finalizó IO y pasa a READY", procesoBloquear->pid);

                        procesoBloquear->estado = READY;
                        if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                        {
                            pthread_mutex_lock(&mutex_lista_colasMulti);
                            for (int k = 0; k < list_size(lista_colasMulti); k++)
                            {
                                colas_multiNivel *cola = list_get(lista_colasMulti, k);
                                if (procesoBloquear->prioridad == cola->prioridad)
                                {
                                    if (proceso_esta_en_cola(cola->cola, procesoBloquear))
                                    {
                                        log_error(
                                            kernel_log,
                                            "INTENTO DUPLICADO 1500 CMN: ptr=%p pid=%d prioridad=%d",
                                            (void *)procesoBloquear,
                                            procesoBloquear->pid,
                                            procesoBloquear->prioridad);

                                        abort();
                                    }
                                    pthread_mutex_lock(&cola->mutex);
                                    queue_push(cola->cola, procesoBloquear);
                                    pthread_mutex_unlock(&cola->mutex);
                                }
                            }
                            pthread_mutex_unlock(&mutex_lista_colasMulti);
                        }

                        procesoBloquear->estado = READY;
                        revisar_desalojo_por_prioridad(procesoBloquear);
                        sem_post(&sem_ready);
                        log_info(kernel_log, "hice post en ready");
                    }

                    pthread_mutex_lock(&mutex_pedidos);
                    list_remove_element(conexion->pedidos, pedido);
                    log_info(kernel_log, "elimine pedido de la lista");
                    pthread_mutex_unlock(&mutex_pedidos);

                    if (!list_is_empty(conexion->pedidos))
                    {
                        log_info(kernel_log, "hay mas procesos en io");
                        pedido = list_get(conexion->pedidos, 0);
                        log_info(kernel_log, "tome un nuevo pedido");
                        for (int k = 0; k < list_size(lista_procesos); k++)
                        {
                            t_proceso *mandarAIo = list_get(lista_procesos, k);
                            if (pedido->pid == mandarAIo->pid)
                            {
                                mandar_tamanio_a_io(mandarAIo, conexion->fd_io, pedido->tamanio, pedido->pid);
                                log_info(kernel_log, "mande a io pedido con pid: %d", mandarAIo->pid);
                                break;
                            }
                        }
                        break;
                    }
                    else
                    {
                        conexion->libre = true;
                        log_info(kernel_log, "no hay mas procesos esperando io STDIN");
                        break;
                    }
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);
            break;
        }
        case FIN_STDOUT:
        {
            t_pedido *pedido = list_get(conexion->pedidos, 0);

            pthread_mutex_lock(&mutex_lista_proceso);
            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *procesoBloquear = list_get(lista_procesos, j);
                if (procesoBloquear->pid == pedido->pid)
                {
                    log_info(kernel_log, "pedido de pid: %d", pedido->pid);
                    pthread_mutex_lock(&mutex_cola_block);
                    log_info(kernel_log, "cola block");
                    t_proceso *chequeo = sacar_proceso_por_pid(procesoBloquear->pid, cola_block);
                    pthread_mutex_unlock(&mutex_cola_block);
                    if (chequeo == NULL)
                    {
                        log_info(kernel_log, "proceso con pid: %d no esta en block, busco en susp_block", procesoBloquear->pid);
                        log_info(kernel_log, "cola susblock");
                        pthread_mutex_lock(&mutex_cola_suspBlock);
                        chequeo = sacar_proceso_por_pid(procesoBloquear->pid, cola_suspBlock);
                        pthread_mutex_unlock(&mutex_cola_suspBlock);
                        pthread_mutex_lock(&mutex_cola_suspReady);
                        queue_push(cola_suspReady, chequeo);
                        pthread_mutex_unlock(&mutex_cola_suspReady);
                        chequeo->tiempo_suspReady = tiempo_actual_pb();
                        chequeo->estado = SUSP_RAEDY;

                        log_info(kernel_log, "## (%d) finalizó IO y pasa a SUSP. READY", chequeo->pid);

                        // aviso_mem_desuspension(chequeo->pid, fd_memoria);
                        consultar_por_memoria(chequeo->pid, fd_memoria);
                    }
                    else
                    {

                        pthread_mutex_lock(&mutex_cola_ready);
                        queue_push(cola_ready, procesoBloquear);
                        pthread_mutex_unlock(&mutex_cola_ready);

                        log_info(kernel_log, "## (%d) finalizó IO y pasa a READY", procesoBloquear->pid);

                        if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                        {
                            pthread_mutex_lock(&mutex_lista_colasMulti);
                            for (int k = 0; k < list_size(lista_colasMulti); k++)
                            {
                                colas_multiNivel *cola = list_get(lista_colasMulti, k);
                                if (procesoBloquear->prioridad == cola->prioridad)
                                {
                                    if (proceso_esta_en_cola(cola->cola, procesoBloquear))
                                    {
                                        log_error(
                                            kernel_log,
                                            "INTENTO DUPLICADO 1601CMN: ptr=%p pid=%d prioridad=%d",
                                            (void *)procesoBloquear,
                                            procesoBloquear->pid,
                                            procesoBloquear->prioridad);

                                        abort();
                                    }
                                    pthread_mutex_lock(&cola->mutex);
                                    queue_push(cola->cola, procesoBloquear);
                                    pthread_mutex_unlock(&cola->mutex);
                                }
                            }
                            pthread_mutex_unlock(&mutex_lista_colasMulti);
                        }

                        procesoBloquear->estado = READY;
                        revisar_desalojo_por_prioridad(procesoBloquear);
                        sem_post(&sem_ready);

                        procesoBloquear->estado = READY;
                    }

                    pthread_mutex_lock(&mutex_pedidos);
                    list_remove_element(conexion->pedidos, pedido);
                    pthread_mutex_unlock(&mutex_pedidos);

                    if (!list_is_empty(conexion->pedidos))
                    {
                        pedido = list_get(conexion->pedidos, 0);

                        mandar_info_mem(pedido->tamanio, pedido->dir_log, pedido->pid, fd_memoria);
                    }
                    else
                    {
                        conexion->libre = true;
                        break;
                    }
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);
            break;
        }
        case FIN_SLEEP:
        {
            log_info(kernel_log, "estoy en fin de sleep");
            int des = 0;
            int *pid_ptr = extraer_paquete(paquete, &des, sizeof(int));

            int pid = *pid_ptr;
            free(pid_ptr);
            log_warning(kernel_log, "Elememntos de la lista de io: %d", list_size(conexion->pedidos));
            t_pedido *pedido = list_get(conexion->pedidos, 0);
            if (pid != pedido->pid)
            {
                log_error(kernel_log, "El pid recibido por IO es diferente al de la lista de pedidos IO:%d PEDIDO:%d", pid, pedido->pid);
            }
            pthread_mutex_lock(&mutex_lista_proceso);
            log_error(kernel_log, "El %d", pid != pedido->pid);
            for (int j = 0; j < list_size(lista_procesos); j++)
            {
                t_proceso *procesoBloquear = list_get(lista_procesos, j);
                log_warning(kernel_log, "pedido->pid = %d y proceso->pid = %d", pedido->pid, procesoBloquear->pid);
                if (procesoBloquear->pid == pedido->pid) // pedido->pid deberia ser el mismo que pid
                {
                    pthread_mutex_lock(&mutex_cola_block);
                    log_info(kernel_log, "cola block");
                    t_proceso *chequeo = sacar_proceso_por_pid(procesoBloquear->pid, cola_block);
                    pthread_mutex_unlock(&mutex_cola_block);
                    if (chequeo == NULL)
                    {
                        log_info(kernel_log, "proceso con pid: %d no esta en block, busco en susp_block", procesoBloquear->pid);
                        log_info(kernel_log, "cola susblock");
                        pthread_mutex_lock(&mutex_cola_suspBlock);
                        chequeo = sacar_proceso_por_pid(procesoBloquear->pid, cola_suspBlock);
                        pthread_mutex_unlock(&mutex_cola_suspBlock);
                        pthread_mutex_lock(&mutex_cola_suspReady);
                        queue_push(cola_suspReady, chequeo);
                        pthread_mutex_unlock(&mutex_cola_suspReady);
                        chequeo->tiempo_suspReady = tiempo_actual_pb();

                        chequeo->estado = SUSP_RAEDY;

                        log_info(kernel_log, "## (%d) finalizó IO y pasa a SUSP. READY", chequeo->pid);

                        // aviso_mem_desuspension(chequeo->pid, fd_memoria);
                        consultar_por_memoria(chequeo->pid, fd_memoria);
                    }
                    else
                    {

                        pthread_mutex_lock(&mutex_cola_ready);
                        queue_push(cola_ready, procesoBloquear);
                        pthread_mutex_unlock(&mutex_cola_ready);

                        log_info(kernel_log, "## (%d) finalizó IO y pasa a READY ", procesoBloquear->pid);

                        procesoBloquear->estado = READY;
                        if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                        {
                            pthread_mutex_lock(&mutex_lista_colasMulti);
                            for (int y = 0; y < list_size(lista_colasMulti); y++)
                            {
                                colas_multiNivel *colas = list_get(lista_colasMulti, y);
                                if (colas->prioridad == procesoBloquear->prioridad)
                                {
                                    pthread_mutex_lock(&colas->mutex);
                                    queue_push(colas->cola, procesoBloquear);
                                    pthread_mutex_unlock(&colas->mutex);
                                    break;
                                }
                            }
                            pthread_mutex_unlock(&mutex_lista_colasMulti);
                        }
                        procesoBloquear->estado = READY;
                        revisar_desalojo_por_prioridad(procesoBloquear);
                        sem_post(&sem_ready);
                    }
                    pthread_mutex_lock(&mutex_pedidos);
                    log_warning(kernel_log, "borre de la lista de pedido: %d", pedido->pid);
                    list_remove_element(conexion->pedidos, pedido);
                    log_warning(kernel_log, " la cantidad de la lista de pedidos es %d", list_size(conexion->pedidos));
                    pthread_mutex_unlock(&mutex_pedidos);
                    if (!list_is_empty(conexion->pedidos))
                    {
                        pedido = list_get(conexion->pedidos, 0);
                        for (int k = 0; k < list_size(lista_procesos); k++)
                        {
                            t_proceso *mandarAIo = list_get(lista_procesos, k);
                            if (pedido->pid == mandarAIo->pid)
                            {
                                t_paquete *paquete_io = crear_paquete(SLEEP);
                                agregar_a_paquete(paquete_io, &pedido->pid, sizeof(int));
                                agregar_a_paquete(paquete_io, &pedido->tamanio, sizeof(int)); // TAMANIO ES EL TIEMPO
                                enviar_paquete(paquete_io, conexion->fd_io);
                                eliminar_paquete(paquete_io);
                                log_info(kernel_log, "mande siguiente io del pid %d y tiempo %d", mandarAIo->pid, pedido->tamanio);
                                break;
                            }
                        }
                        break;
                    }
                    else
                    {
                        conexion->libre = true;
                        break;
                    }

                    /* if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                    {
                        for (int k = 0; k < list_size(procesos_exec); k++)
                        {
                            t_proceso *procesoAEliminar = list_get(procesos_exec, k);
                            if (procesoAEliminar->pid == procesoBloquear->pid)
                            {
                                pthread_mutex_lock(&mutex_procesos_exec);
                                list_remove_element(procesos_exec, procesoAEliminar);
                                pthread_mutex_unlock(&mutex_procesos_exec);
                            }
                        }
                    } */
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);
            break;
        }
        default:
        {
            log_error(kernel_log, "RECIBI ALGO DESCONOCIDO DE IO");
            break;
        }
        }
        eliminar_paquete(paquete);
        // return;
    }
}

void *atender_memory(void *arg)
{
    bool control_key = 1;
    while (control_key)
    {
        t_paquete *paquete = recibir_paquete(fd_memoria);

        if (paquete == NULL)
        {
            log_info(kernel_log, "KM se desconectó");

            if (fd_memoria != -1)
            {
                close(fd_memoria);
                fd_memoria = -1;
            }
            log_info(kernel_log, "Finalizando KS...");
            finalizar_kernel();
            return NULL;
        }
        if (paquete->cod_op == 0)
        {
            log_warning(kernel_log, "paquete con cod_op==0 (posiblemente paquete vacio)");
            eliminar_paquete(paquete);
            continue;
        }

        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
        case BSOD:
        {
            int cont = 0;
            pthread_mutex_lock(&mutex_lista_cpu);
            for (int i = 0; i < list_size(cpus_conectadas); i++)
            {
                t_cpu *cpu = list_get(cpus_conectadas, i);
                if (!cpu->esta_ocupada && cpu->procesoEjecutando == -1)
                {
                    cont++;
                }
            }

            if (cont == list_size(cpus_conectadas))
            {
                pthread_mutex_unlock(&mutex_lista_cpu);
                finalizar_kernel();
            }
            else
            {
                t_paquete *paquete = crear_paquete(BSOD);
                enviar_desalojo_total(paquete, cpus_conectadas); // envia un int a cada CPU para que desalojen
                eliminar_paquete(paquete);
                pthread_mutex_unlock(&mutex_lista_cpu);
            }
            break;
            // finalizar_kernel();
        }
        case ERROR_SEGMENTO:
        {
            int pid = deserializar_int(paquete);
            log_info(kernel_log, "el pid recibido en error de segmento es %d", pid);
            pthread_mutex_lock(&mutex_lista_proceso);
            for (int i = 0; i < list_size(lista_procesos); i++)
            {
                t_proceso *proceso = list_get(lista_procesos, i);

                if (pid == proceso->pid)
                {
                    if (proceso->estado == EXEC)
                    {
                        pthread_mutex_lock(&mutex_cola_exec);
                        log_info(kernel_log, "cola exec");
                        sacar_proceso_por_pid(pid, cola_exec);
                        pthread_mutex_unlock(&mutex_cola_exec);
                        if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                        {
                            pthread_mutex_lock(&mutex_lista_colasMulti);
                            for (int k = 0; k < list_size(lista_colasMulti); k++)
                            {
                                colas_multiNivel *cola = list_get(lista_colasMulti, k);
                                if (proceso->prioridad == cola->prioridad)
                                {
                                    pthread_mutex_lock(&cola->mutex);
                                    sacar_proceso_por_pid(proceso->pid, cola->cola);
                                    pthread_mutex_unlock(&cola->mutex);

                                    pthread_mutex_lock(&mutex_procesos_exec);
                                    list_remove_element(procesos_exec, proceso);
                                    pthread_mutex_unlock(&mutex_procesos_exec);
                                }
                            }
                            pthread_mutex_unlock(&mutex_lista_colasMulti);
                        }
                    }
                    else if (proceso->estado == READY)
                    {
                        sem_wait(&sem_ready);
                        pthread_mutex_lock(&mutex_cola_ready);

                        t_proceso *removido = sacar_proceso_por_pid(proceso->pid, cola_ready);

                        pthread_mutex_unlock(&mutex_cola_ready);

                        if (removido == NULL)
                        {
                            log_error(kernel_log, "ERROR_SEGMENTO: PID %d figuraba READY pero no estaba en cola_ready", proceso->pid);
                        }

                        if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                        {
                            pthread_mutex_lock(&mutex_lista_colasMulti);

                            for (int k = 0; k < list_size(lista_colasMulti); k++)
                            {
                                colas_multiNivel *cola = list_get(lista_colasMulti, k);

                                if (cola != NULL && cola->prioridad == proceso->prioridad)
                                {
                                    pthread_mutex_lock(&cola->mutex);

                                    sacar_proceso_por_pid(proceso->pid, cola->cola);

                                    pthread_mutex_unlock(&cola->mutex);

                                    break;
                                }
                            }

                            pthread_mutex_unlock(&mutex_lista_colasMulti);
                        }
                    }
                    else if (proceso->estado == BLOCK)
                    {
                        pthread_mutex_lock(&mutex_cola_block);
                        log_info(kernel_log, "cola block");
                        t_proceso *chequeo = sacar_proceso_por_pid(pid, cola_block);
                        pthread_mutex_unlock(&mutex_cola_block);

                        if (chequeo == NULL)
                        {
                            log_info(kernel_log, "PID %d no estaba en BLOCK, busco en SUSP_BLOCK", pid);

                            pthread_mutex_lock(&mutex_cola_suspBlock);

                            chequeo = sacar_proceso_por_pid(pid, cola_suspBlock);

                            pthread_mutex_unlock(&mutex_cola_suspBlock);

                            if (chequeo == NULL)
                            {
                                log_error(kernel_log, "ERROR_SEGMENTO: PID %d no estaba en BLOCK ni SUSP_BLOCK", pid);
                            }
                        }
                    }
                    else if (proceso->estado == SUSP_RAEDY)
                    {
                        pthread_mutex_lock(&mutex_cola_suspReady);

                        sacar_proceso_por_pid(proceso->pid, cola_suspReady);

                        pthread_mutex_unlock(&mutex_cola_suspReady);
                    }

                    if (!list_remove_element(lista_procesos, proceso))
                    {
                        log_error(kernel_log, "NO se pudo remover el proceso de la lista de procesos");
                    }
                    finalizar_proceso(proceso, "ERROR_SEGMENTO");
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_lista_proceso);

            break;
        }
        case AMPLIACION_MEMORIA:
        {
            int des = 0;
            int tamanio = *(int *)extraer_paquete(paquete, &des, sizeof(int));
            log_info(kernel_log, "Se amplio la memoria %d", tamanio);
            recorrer_cola_susReady(cola_suspReady);
            break;
        }
        case INICIAR_COMPACTACION:
        {
            log_info(kernel_log, "## Inicio de compactación");
            compactacion = true;

            pthread_mutex_lock(&mutex_lista_cpu);
            pthread_mutex_lock(&mutex_flag_cpus);
            cpus = list_size(cpus_conectadas);
            cpusDesalojadas = 0;
            pthread_mutex_unlock(&mutex_flag_cpus);

            t_paquete *paquete = crear_paquete(INICIAR_COMPACTACION);
            enviar_desalojo_total(paquete, cpus_conectadas);
            eliminar_paquete(paquete);
            // recorrer_cola_susReady(cola_suspReady);
            pthread_mutex_unlock(&mutex_lista_cpu);

            if (cpus == 0)
            {
                t_paquete *confirmacion = crear_paquete(INICIAR_COMPACTACION);

                int value = 1;

                agregar_a_paquete(confirmacion, &value, sizeof(int));

                enviar_paquete(confirmacion, fd_memoria);
                eliminar_paquete(confirmacion);
            }
            break;
        }
        case FIN_COMPACTACION:
        {
            int desplazamiento = 0;

            int *pid_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));

            if (pid_ptr == NULL)
            {
                log_error(kernel_log, "FIN_COMPACTACION llegó sin PID");
                break;
            }

            int pid = *pid_ptr;
            free(pid_ptr);

            log_info(kernel_log, "## Fin de compactación para PID %d", pid);

            pthread_mutex_lock(&mutex_cola_block);
            t_proceso *proceso = sacar_proceso_por_pid(pid, cola_block);
            pthread_mutex_unlock(&mutex_cola_block);

            if (proceso == NULL)
            {
                log_error(kernel_log, "FIN_COMPACTACION: PID %d no estaba en cola BLOCK", pid);

                compactacion = false;
                break;
            }

            if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
            {
                bool encolado = false;

                pthread_mutex_lock(&mutex_lista_colasMulti);

                for (int i = 0; i < list_size(lista_colasMulti); i++)
                {
                    colas_multiNivel *cola = list_get(lista_colasMulti, i);

                    if (cola != NULL && (cola->prioridad == proceso->prioridad))
                    {
                        pthread_mutex_lock(&cola->mutex);

                        if (!proceso_esta_en_cola(cola->cola, proceso))
                        {
                            queue_push(cola->cola, proceso);
                            encolado = true;
                        }
                        else
                        {
                            log_error(kernel_log, "FIN_COMPACTACION: PID %d ya estaba en cola CMN", pid);
                        }

                        pthread_mutex_unlock(&cola->mutex);
                        break;
                    }
                }

                pthread_mutex_unlock(&mutex_lista_colasMulti);

                /* if (!encolado)
                {
                    log_error(kernel_log, "FIN_COMPACTACION: no se pudo encolar PID %d con prioridad %d", pid, proceso->prioridad);

                    proceso->estado = BLOCK;

                    pthread_mutex_lock(&mutex_cola_block);
                    queue_push(cola_block, proceso);
                    pthread_mutex_unlock(&mutex_cola_block);

                    compactacion = false;

                    break;
                } */
            }

            pthread_mutex_lock(&mutex_cola_ready);
            if (!proceso_esta_en_cola(cola_ready, proceso))
            {
                queue_push(cola_ready, proceso);
                proceso->estado = READY;
                pthread_mutex_unlock(&mutex_cola_ready);
                compactacion = false;
            }
            else
            {
                pthread_mutex_unlock(&mutex_cola_ready);
                log_error(kernel_log, "FIN_COMPACTACION: PID %d ya estaba en READY", pid);
                compactacion = false;
                break;
            }

            log_info(kernel_log, "## (%d) Pasa del estado BLOCK a READY por FIN_COMPACTACION", pid);

            pthread_mutex_lock(&mutex_flag_cpus);

            int cantidad_desalojadas = cpusDesalojadas;
            cpusDesalojadas = 0;

            pthread_mutex_unlock(&mutex_flag_cpus);

            for (int j = 0; j < cantidad_desalojadas; j++)
            {
                sem_post(&sem_cpu_libre);
                sem_post(&sem_ready);
            }

            sem_post(&sem_ready);

            break;
        }
        case STDOUT_MEM:
        {
            log_warning(kernel_log, "me llego STDOUT MEM");
            int desplazamiento4 = 0;
            int tamanio4 = 0;
            int dir_fisica;
            int pid = 0;

            deserializar_stdout(paquete, &desplazamiento4, &pid, &tamanio4, &dir_fisica);
            log_warning(kernel_log, "deserialice");
            t_pedido *pedido1 = malloc(sizeof(t_pedido));
            pedido1->pid = pid;
            pedido1->tamanio = tamanio4;
            pedido1->dir_log = -1; // en realidad es fisica no se para que necesi9ta la direccion de nuevo
            log_warning(kernel_log, "antes del mutex");
            pthread_mutex_lock(&mutex_lista_io);
            log_warning(kernel_log, "despues del mutex");
            for (int i = 0; i < list_size(ios_conectadas); i++)
            {
                t_io *io = list_get(ios_conectadas, i);
                if (io->tipo == 3)
                {
                    log_warning(kernel_log, "if de tipo 3");
                    pthread_mutex_lock(&mutex_lista_proceso);
                    for (int j = 0; j < list_size(lista_procesos); j++)
                    {
                        log_warning(kernel_log, "dentro del for de lista de procesos");
                        t_proceso *procesoBloquear = list_get(lista_procesos, j);
                        if (procesoBloquear->pid == pedido1->pid)
                        {
                            log_warning(kernel_log, "en el if de pids== a pid");
                            if (io->libre)
                            {
                                log_warning(kernel_log, "io libre");

                                pthread_mutex_lock(&mutex_pedidos);
                                list_add(io->pedidos, pedido1);
                                pthread_mutex_unlock(&mutex_pedidos);

                                enviar_stdout_a_io(paquete, io);

                                io->libre = false;
                            }
                            else
                            {
                                log_warning(kernel_log, "no esta libre la io???");

                                pthread_mutex_lock(&mutex_pedidos);
                                list_add(io->pedidos, pedido1);
                                pthread_mutex_unlock(&mutex_pedidos);
                            }
                        }
                    }
                    pthread_mutex_unlock(&mutex_lista_proceso);
                }
                log_warning(kernel_log, "pase el if");
            }
            pthread_mutex_unlock(&mutex_lista_io);
            break;
        }
        case DESUSPENSION:
        {
            int pid = deserializar_int(paquete);
            pthread_mutex_lock(&mutex_cola_suspReady);
            log_info(kernel_log, "cola susready");
            t_proceso *proceso = sacar_proceso_por_pid(pid, cola_suspReady);
            pthread_mutex_unlock(&mutex_cola_suspReady);

            log_info(kernel_log, "## (%d) Pasa del estado SUSP_READY al estado READY", proceso->pid);

            if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
            {
                pthread_mutex_lock(&mutex_lista_colasMulti);
                for (int k = 0; k < list_size(lista_colasMulti); k++)
                {
                    colas_multiNivel *cola = list_get(lista_colasMulti, k);
                    if (cola->prioridad == proceso->prioridad)
                    {
                        if (proceso_esta_en_cola(cola->cola, proceso))
                        {
                            log_error(kernel_log, "INTENTO DUPLICADO 1970 CMN: ptr=%p pid=%d prioridad=%d", (void *)proceso, proceso->pid, proceso->prioridad);

                            abort();
                        }
                        pthread_mutex_lock(&cola->mutex);
                        queue_push(cola->cola, proceso);
                        pthread_mutex_unlock(&cola->mutex);
                    }
                }
                pthread_mutex_unlock(&mutex_lista_colasMulti);
            }

            pthread_mutex_lock(&mutex_cola_ready);
            queue_push(cola_ready, proceso);
            pthread_mutex_unlock(&mutex_cola_ready);
            proceso->estado = READY;

            log_info(kernel_log, "## (%d) Pasa de SUSP_READY a READY", pid);

            revisar_desalojo_por_prioridad(proceso);
            sem_post(&sem_ready);
            break;
        }
        case MEM_DISPONIBLE:
        {
            int desplazamiento = 0;

            int *pid_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));

            int *resultado_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));

            if (pid_ptr == NULL || resultado_ptr == NULL)
            {
                free(pid_ptr);
                free(resultado_ptr);

                log_error(kernel_log, "Paquete MEM_DISPONIBLE invalido");
                break;
            }

            int pid = *pid_ptr;
            int resultado = *resultado_ptr;

            free(pid_ptr);
            free(resultado_ptr);

            log_info(kernel_log, "MEM_DISPONIBLE: pid=%d resultado=%d", pid, resultado);
            if (resultado)
            {
                log_info(kernel_log, "hay espaciopara desuspender PID:%d", pid);
                aviso_mem_desuspension(pid, fd_memoria);
            }
            else
            {
                log_info(kernel_log, "No hay espacio en memoria para desuspender proceso %d, pid");
            }
            break;
        }
        case NUEVO:
        {
            log_info(kernel_log, "Me llego la confirmacion de creacion proceso de memoria");
            sem_post(&sem_confirmacionMem);
            break;
        }
        case MEM_ALLOC_OK:
        {
            int desplazamiento = 0;

            int *pid_ptr = extraer_paquete(
                paquete,
                &desplazamiento,
                sizeof(int));

            if (pid_ptr == NULL)
            {
                log_error(
                    kernel_log,
                    "MEM_ALLOC_OK llegó sin PID");

                break;
            }

            int pid = *pid_ptr;
            free(pid_ptr);

            pthread_mutex_lock(&mutex_cola_block);
            t_proceso *proceso = sacar_proceso_por_pid(pid, cola_block);
            pthread_mutex_unlock(&mutex_cola_block);

            if (proceso == NULL)
            {
                log_error(kernel_log, "MEM_ALLOC_OK: PID %d no estaba en cola BLOCK", pid);
                break;
            }

            if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
            {
                bool encolado = false;

                pthread_mutex_lock(&mutex_lista_colasMulti);

                for (int i = 0; i < list_size(lista_colasMulti); i++)
                {
                    colas_multiNivel *cola = list_get(lista_colasMulti, i);

                    if (cola != NULL && (cola->prioridad == proceso->prioridad))
                    {
                        pthread_mutex_lock(&cola->mutex);
                        if (!proceso_esta_en_cola(cola->cola, proceso))
                        {
                            queue_push(cola->cola, proceso);
                            encolado = true;
                        }
                        else
                        {
                            log_error(kernel_log, "MEM_ALLOC_OK: PID %d ya estaba en la cola CMN", pid);
                        }
                        pthread_mutex_unlock(&cola->mutex);
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_lista_colasMulti);

                if (!encolado)
                {
                    log_error(kernel_log, "MEM_ALLOC_OK: no se encontró cola para PID %d con prioridad %d", pid, proceso->prioridad);

                    proceso->estado = BLOCK;

                    pthread_mutex_lock(&mutex_cola_block);
                    queue_push(cola_block, proceso);
                    pthread_mutex_unlock(&mutex_cola_block);

                    break;
                }
            }
            pthread_mutex_lock(&mutex_cola_ready);
            if (!proceso_esta_en_cola(cola_ready, proceso))
            {

                queue_push(cola_ready, proceso);
                proceso->estado = READY;
                pthread_mutex_unlock(&mutex_cola_ready);

                revisar_desalojo_por_prioridad(proceso);
                sem_post(&sem_ready);
            }
            else
            {
                pthread_mutex_unlock(&mutex_cola_ready);
                log_error(kernel_log, "MEM_ALLOC_OK: PID %d ya estaba en READY", pid);
            }

            log_info(kernel_log, "## (%d) Pasa del estado BLOCK a READY por MEM_ALLOC_OK", pid);
            sem_post(&sem_ready);
            break;
        }
        default:
        {
            log_error(kernel_log, "RECIBI ALGO DESCONOCIDO DE MEMORY %d", cod_op);
            break;
        }
        }
        eliminar_paquete(paquete);
    }
}

void aceptar_conexiones_cpu(int fd_cliente)
{

    t_cpu *conexion = malloc(sizeof(t_cpu));
    if (conexion == NULL)
    {
        close(fd_cliente);
        return;
    }

    conexion->fd_cpu = fd_cliente;
    conexion->esta_ocupada = false;
    conexion->procesoEjecutando = -1;
    conexion->id = -1;
    conexion->tiempo_ejecutando = 0;
    conexion->desalojo_pendiente = false;
    // sem_init(&conexion->desalojo_mutex, 0, 0);
    // sem_init(&conexion->espera_FQ, 0, 0);
    pthread_mutex_init(&conexion->mutex, NULL);

    pthread_mutex_lock(&mutex_lista_cpu);
    list_add(cpus_conectadas, conexion);
    pthread_mutex_unlock(&mutex_lista_cpu);

    cpus = list_size(cpus_conectadas);

    pthread_t hilo_cpu;
    if (pthread_create(&hilo_cpu, NULL, atender_cpu, conexion) != 0)
    {
        pthread_mutex_lock(&mutex_lista_cpu);
        list_remove_element(cpus_conectadas, conexion);
        pthread_mutex_unlock(&mutex_lista_cpu);

        log_error(kernel_log, "No se pudo crear hilo para CPU %d", conexion->id);
        close(fd_cliente);
        free(conexion);
        return;
    }
    pthread_detach(hilo_cpu);
    return;
}

void aceptar_conexiones_io(int fd_cliente)
{
    t_io *conexion = malloc(sizeof(t_io));
    if (conexion == NULL)
    {
        close(fd_cliente);
        return;
    }

    conexion->fd_io = fd_cliente;
    conexion->id = id_io();
    conexion->libre = true;
    conexion->tipo = -1;
    conexion->pedidos = list_create();

    pthread_mutex_lock(&mutex_lista_io);
    list_add(ios_conectadas, conexion);
    pthread_mutex_unlock(&mutex_lista_io);

    pthread_t hilo_io;
    if (pthread_create(&hilo_io, NULL, atender_io, conexion) != 0)
    {
        pthread_mutex_lock(&mutex_lista_io);
        list_remove_element(ios_conectadas, conexion);
        pthread_mutex_unlock(&mutex_lista_io);

        log_error(kernel_log, "No se pudo crear hilo para IO %d", conexion->id);
        close(fd_cliente);
        free(conexion);
        return;
    }
    pthread_detach(hilo_io);
    return;
}

void *aceptar_conexiones(void *arg)
{
    int fd_servidor = *(int *)arg;
    free(arg);
    log_info(kernel_log, "Iniciando hilo aceptador con fd: %d", fd_servidor);

    while (1)
    {
        int fd_cliente = accept(fd_servidor, NULL, NULL);

        if (fd_cliente == -1)
        {
            log_error(kernel_log, "Error en accept()");
            continue;
        }

        int tipo_cliente;
        if (recv(fd_cliente, &tipo_cliente, sizeof(int), MSG_WAITALL) <= 0)
        {
            log_error(kernel_log, "Error recibiendo tipo de cliente");
            close(fd_cliente);
            continue;
        }

        switch (tipo_cliente)
        {
        case 1:
            aceptar_conexiones_cpu(fd_cliente);
            break;
        case 2:
            aceptar_conexiones_io(fd_cliente);
            break;
        default:
            log_warning(kernel_log, "Cliente desconocido. Tipo recibido: %d", tipo_cliente);
            close(fd_cliente);
            break;
        }
    }
    return NULL;
}

int sgte_id = 0;
int id_io()
{
    pthread_mutex_lock(&mutex_id_io);
    int id = sgte_id++;
    pthread_mutex_unlock(&mutex_id_io);
    return id;
}

void enviar_desalojo_total(t_paquete *paquete, t_list *lista_cpus)
{
    int aviso = 1;
    agregar_a_paquete(paquete, &aviso, sizeof(int));

    for (int i = 0; i < list_size(lista_cpus); i++)
    {
        t_cpu *cpu = list_get(lista_cpus, i);
        enviar_paquete(paquete, cpu->fd_cpu);

        // usleep(10000 * 1000);
        /*for (int j = 0; j < list_size(lista_procesos); j++)
        {
            t_proceso *procesoN = list_get(lista_procesos, j);
            if (cpu->procesoEjecutando == procesoN->pid)
            {
                pthread_mutex_lock(&mutex_cola_exec);
                log_info(kernel_log, "cola exec");
                sacar_proceso_por_pid(procesoN->pid, cola_exec);
                pthread_mutex_unlock(&mutex_cola_exec);

                pthread_mutex_lock(&mutex_cola_ready);
                queue_push(cola_ready, procesoN);
                pthread_mutex_unlock(&mutex_cola_ready);

                if (strcmp(PLANIFICATION_ALGORITHM, "CMN") == 0)
                {
                    pthread_mutex_lock(&mutex_lista_colasMulti);
                    for (int k = 0; k < list_size(lista_colasMulti); k++)
                    {
                        colas_multiNivel *cola = list_get(lista_colasMulti, k);
                        if (procesoN->prioridad == cola->prioridad)
                        {
                            pthread_mutex_lock(&cola->mutex);
                            queue_push(cola->cola, procesoN);
                            pthread_mutex_unlock(&cola->mutex);
                        }
                    }
                    pthread_mutex_unlock(&mutex_lista_colasMulti);
                }

                log_info(kernel_log, "## (%d) Pasa del estado EXEC al estado READY", procesoN->pid);

                pthread_mutex_lock(&cpu->mutex);
                cpu->procesoEjecutando = -1;
                cpu->esta_ocupada = false;
                pthread_mutex_unlock(&cpu->mutex);
                sem_post(&sem_cpu_libre);
                sem_post(&sem_ready);
            }
        } */
    }
    log_info(kernel_log, "TERMINE DE MANDAR DESALOJOS");
    return;
}

void finalizar_kernel()
{
    if (fd_memoria != -1)
    {
        t_paquete *fin = crear_paquete(EXIT);
        int a = 1;
        agregar_a_paquete(fin, &a, sizeof(int));
        enviar_paquete(fin, fd_memoria);
        eliminar_paquete(fin);
        close(fd_memoria);
    }
    pthread_mutex_lock(&mutex_lista_cpu);
    for (int i = 0; i < list_size(cpus_conectadas); i++)
    {
        t_cpu *cpu = list_get(cpus_conectadas, i);
        if (cpu->fd_cpu != -1)
            close(cpu->fd_cpu);
    }
    pthread_mutex_unlock(&mutex_lista_cpu);

    pthread_mutex_lock(&mutex_lista_io);
    for (int i = 0; i < list_size(ios_conectadas); i++)
    {
        t_io *io = list_get(ios_conectadas, i);
        if (io->fd_io != -1)
            close(io->fd_io);
    }
    pthread_mutex_unlock(&mutex_lista_io);

    queue_destroy_and_destroy_elements(cola_new, free);
    queue_destroy_and_destroy_elements(cola_ready, free);
    queue_destroy_and_destroy_elements(cola_block, free);

    list_destroy_and_destroy_elements(cpus_conectadas, free);
    list_destroy_and_destroy_elements(ios_conectadas, free);

    log_destroy(kernel_log);
    config_destroy(kernel_config);

    exit(EXIT_FAILURE);
}

int sgte_pid = 1;
int asignar_pid()
{
    pthread_mutex_lock(&mutex_pid);
    int id = sgte_pid++;
    pthread_mutex_unlock(&mutex_pid);
    log_warning(kernel_log, "PID ASIGNADO ES %d", id);
    return id;
}

void deserializar_path_y_prioridad(t_paquete *paquete, int *desplazamiento, char **path, int *prioridad)
{
    int tamanio = 0;

    // 1. leer tamaño del string
    memcpy(&tamanio, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);

    // 2. leer string
    *path = malloc(tamanio);
    if (*path == NULL)
        return;

    memcpy(*path, paquete->buffer->stream + *desplazamiento, tamanio);
    *desplazamiento += tamanio;

    // 3. leer prioridad
    memcpy(prioridad, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);
}

t_proceso *crear_proceso(char *path)
{
    t_proceso *proceso = malloc(sizeof(t_proceso));
    proceso->pid = 0;
    proceso->prioridad = 0;
    proceso->estado = 1;
    proceso->tiempo_block = 0;
    proceso->tiempo_suspReady = 0;
    proceso->path_archivo = strdup(path);
    return proceso;
}

void destruir_proceso(void *elem)
{
    t_proceso *proceso = elem;
    if (proceso == NULL)
        return;

    free(proceso->path_archivo);
    free(proceso);
}

void finalizar_proceso(t_proceso *proceso, char *motivo)
{
    // proceso->estado = EXIT_E;

    log_info(kernel_log, "\033[34m ## (%d) finalizo su ejecucion con motivo de %s \033[0", proceso->pid, motivo);

    t_paquete *paquete = crear_paquete(FINALIZAR_PROCESO);
    agregar_a_paquete(paquete, &(proceso->pid), sizeof(int));
    enviar_paquete(paquete, fd_memoria);
    eliminar_paquete(paquete);

    destruir_proceso(proceso);
}

// CHEQUEAR ESTO NOC SI ESTA BIEN
t_proceso *sacar_proceso_por_pid(int pid_buscado, t_queue *cola)
{
    t_proceso *procesoFinal = NULL;
    int tam = queue_size(cola);
    log_warning(kernel_log, "VOY A BUSCAR PID %d en una cola del tam %d", pid_buscado, tam);
    for (int i = 0; i < tam; i++)
    {
        t_proceso *proceso = list_get(cola->elements, i);
        if (proceso->pid == pid_buscado)
        {
            procesoFinal = proceso;
            list_remove_element(cola->elements, procesoFinal);
            log_info(kernel_log, "elimine pid %d de la cola %d", proceso->pid, proceso->estado);
            break;
        }
    }
    if (procesoFinal == NULL)
    {
        log_error(kernel_log, "NO ENCONTRE AL PID BUSCADO RARO %d", pid_buscado);
    }
    return procesoFinal;
}

void mandar_desalojo_por_ausencia_mutex(t_cpu *cpu)
{
    t_paquete *paquete = crear_paquete(MUTEX_OCUPADO);
    int valor = 1;
    agregar_a_paquete(paquete, &valor, sizeof(int));
    enviar_paquete(paquete, cpu->fd_cpu);
    log_warning(kernel_log, "envie paquete de mutex ocupado");
    eliminar_paquete(paquete);
}

char *deserializar_char(t_paquete *paquete, int *desplazamiento)
{
    int tamanio = 0;

    // 1. leer tamaño
    memcpy(&tamanio, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);

    // 2. reservar memoria
    char *buffer = malloc(tamanio);
    if (buffer == NULL)
        return NULL;

    // 3. copiar contenido
    memcpy(buffer, paquete->buffer->stream + *desplazamiento, tamanio);
    *desplazamiento += tamanio;

    return buffer; // ya incluye '\0'
}

void deserializar_stdout(t_paquete *paquete, int *desplazamiento, int *pid, int *tamanio, int *dir)
{
    memcpy(pid, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);

    memcpy(tamanio, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);

    memcpy(dir, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);
}
/* void deserializar_stdout(t_paquete *paquete, int *desplazamiento, int *pid, int *tamanio, void **dir)
{
    memcpy(pid, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);

    memcpy(tamanio, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);

    *dir = malloc(*tamanio);  // ← clave

    memcpy(*dir, paquete->buffer->stream + *desplazamiento, *tamanio);
    *desplazamiento += *tamanio;
} */
// esto me lo hizo chat gpt, no toque porque no se que quiere hacer kernel scheduler, que es dir? porque lo tratas desde tam?

void deserializar_stdin(t_paquete *paquete, int *desplazamiento, int *direccion_logica, int *tamanio)
{
    bool es8bits_dir = true;

    memcpy(&es8bits_dir, paquete->buffer->stream + *desplazamiento, sizeof(bool));
    *desplazamiento += sizeof(bool);

    if (es8bits_dir)
    {
        uint8_t valorDir = 0;

        memcpy(&valorDir, paquete->buffer->stream + *desplazamiento, sizeof(uint8_t));
        *desplazamiento += sizeof(uint8_t);

        *direccion_logica = valorDir;
    }
    else
    {
        uint32_t valorDir = 0;

        memcpy(&valorDir, paquete->buffer->stream + *desplazamiento, sizeof(uint32_t));
        *desplazamiento += sizeof(uint32_t);

        *direccion_logica = valorDir;
    }

    bool es8bits_tam = true;

    memcpy(&es8bits_tam, paquete->buffer->stream + *desplazamiento, sizeof(bool));
    *desplazamiento += sizeof(bool);

    if (es8bits_tam)
    {
        uint8_t valorTam = 0;

        memcpy(&valorTam, paquete->buffer->stream + *desplazamiento, sizeof(uint8_t));
        *desplazamiento += sizeof(uint8_t);

        *tamanio = valorTam;

        log_warning(kernel_log, "valor tamanio: %u", valorTam);
    }
    else
    {
        uint32_t valorTam = 0;

        memcpy(&valorTam, paquete->buffer->stream + *desplazamiento, sizeof(uint32_t));
        *desplazamiento += sizeof(uint32_t);

        *tamanio = valorTam;
    }
}

void mandar_tamanio_a_io(t_proceso *proceso, int fd, int tamanio, int pid)
{
    t_paquete *paquete = crear_paquete(STDIN);
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, fd);
    eliminar_paquete(paquete);
}

void enviar_stdin_a_memoria(t_paquete *paquete_io, t_pedido *pedido)
{
    log_info(kernel_log, "Entre a enviar_stdin_a_memoria");

    int desplazamiento = 0;

    int pid_recibido = 0;
    memcpy(&pid_recibido, paquete_io->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    log_info(kernel_log, "PID recibido desde IO: %d", pid_recibido);
    log_info(kernel_log, "PID pedido: %d", pedido->pid);
    log_info(kernel_log, "Dir pedido: %d", pedido->dir_log);
    log_info(kernel_log, "Tamanio pedido: %d", pedido->tamanio);
    log_info(kernel_log, "Buffer total recibido de IO: %d", paquete_io->buffer->size);

    if (pid_recibido != pedido->pid)
    {
        log_error(kernel_log, "El PID recibido de IO (%d) no coincide con el pedido (%d)", pid_recibido, pedido->pid);
        return;
    }

    if (paquete_io->buffer->size < sizeof(int) + pedido->tamanio)
    {
        log_error(kernel_log, "El paquete de IO no tiene suficiente contenido. Size recibido: %d, esperado: %ld",
                  paquete_io->buffer->size,
                  sizeof(int) + pedido->tamanio);
        return;
    }

    void *contenido = paquete_io->buffer->stream + desplazamiento;

    t_paquete *paquete_memoria = crear_paquete(STDIN_MEM);

    agregar_a_paquete(paquete_memoria, &pedido->pid, sizeof(int));
    agregar_a_paquete(paquete_memoria, &pedido->dir_log, sizeof(int));
    agregar_a_paquete(paquete_memoria, &pedido->tamanio, sizeof(int));
    agregar_a_paquete(paquete_memoria, contenido, pedido->tamanio);

    log_info(kernel_log, "Enviando STDIN_MEM a memoria: PID=%d DIR=%d TAM=%d", pedido->pid, pedido->dir_log, pedido->tamanio);

    enviar_paquete(paquete_memoria, fd_memoria);

    log_info(kernel_log, "Envie STDIN_MEM a memoria");

    eliminar_paquete(paquete_memoria);
}

void mandar_info_mem(int tamanio, int dir, int pid, int fd)
{
    t_paquete *paquete = crear_paquete(STDOUT_MEM);
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, &dir, sizeof(int));
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, fd);
    eliminar_paquete(paquete);
}

void enviar_stdout_a_io(t_paquete *paquete_memoria, t_io *io)
{
    int desplazamiento = 0;

    int pid = 0;
    int tamanio = 0;

    memcpy(&pid, paquete_memoria->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);

    // salteamos dir_fisica_global que KM manda pero no necesitamos
    // desplazamiento += sizeof(int);

    memcpy(&tamanio, paquete_memoria->buffer->stream + desplazamiento, sizeof(int));
    desplazamiento += sizeof(int);
    log_info(kernel_log, "tamanio es %d", tamanio);

    void *contenido = paquete_memoria->buffer->stream + desplazamiento;

    t_paquete *paquete_io = crear_paquete(STDOUT);

    agregar_a_paquete(paquete_io, &pid, sizeof(int));
    agregar_a_paquete(paquete_io, &tamanio, sizeof(int));
    log_info(kernel_log, "el contenido es %s", contenido);
    agregar_a_paquete(paquete_io, contenido, tamanio);

    enviar_paquete(paquete_io, io->fd_io);
    eliminar_paquete(paquete_io);
}

void enviar_sigo_a_cpu(t_cpu *conexion)
{
    t_paquete *paqueteMutex = crear_paquete(SIGO);
    int uno = 1;
    agregar_a_paquete(paqueteMutex, &uno, sizeof(int));
    enviar_paquete(paqueteMutex, conexion->fd_cpu);
    eliminar_paquete(paqueteMutex);
}

void push_ordenado_por_prioridad(t_queue *cola, t_proceso *proceso_nuevo)
{
    int posicion = 0;

    while (posicion < list_size(cola->elements))
    {
        t_proceso *proceso_actual = list_get(cola->elements, posicion);

        // Si el nuevo tiene mayor prioridad, va antes
        if (proceso_nuevo->prioridad < proceso_actual->prioridad)
        {
            break;
        }

        posicion++;
    }

    list_add_in_index(cola->elements, posicion, proceso_nuevo);
}

bool existe_proceso_en_cola(t_queue *cola, int pid_buscado)
{
    for (int i = 0; i < queue_size(cola); i++)
    {
        t_proceso *proceso = list_get(cola->elements, i);

        if (proceso->pid == pid_buscado)
        {
            return true;
        }
    }

    return false;
}

long long tiempo_actual_pb()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    // log_warning(kernel_log,"el tiempo actual es %lld",tv.tv_sec * 1000LL + tv.tv_usec / 1000LL);
    return tv.tv_sec * 1000LL + tv.tv_usec / 1000LL;
}

void aviso_mem_desuspension(int pid, int fd)
{
    t_paquete *paquete = crear_paquete(DESUSPENSION);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, fd);
    eliminar_paquete(paquete);
}

void aviso_mem_suspension(int pid, int fd)
{
    t_paquete *paquete = crear_paquete(SUSPENSION);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, fd);
    eliminar_paquete(paquete);
}

void consultar_por_memoria(int pid, int fd)
{
    t_paquete *paquete = crear_paquete(MEM_DISPONIBLE);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, fd);
    eliminar_paquete(paquete);
    log_info(kernel_log, "envie paquete consultando memoria para pid %d", pid);
}

void recorrer_cola_susReady(t_queue *cola)
{
    if (queue_is_empty(cola))
    {
        log_info(kernel_log, "no hay ningun proceso en cola SUSPENDIO_READY");
        return;
    }

    t_proceso *procesoElegido = NULL;
    int indiceElegido = -1;

    int tamanio = queue_size(cola);

    pthread_mutex_lock(&mutex_cola_suspReady);
    for (int i = 0; i < tamanio; i++)
    {
        t_proceso *procesoActual = list_get(cola->elements, i);

        if (procesoElegido == NULL)
        {
            procesoElegido = procesoActual;
            indiceElegido = i;
        }
        else
        {
            bool tieneMayorPrioridad = procesoActual->prioridad < procesoElegido->prioridad;

            bool mismaPrioridadYMasTiempoSuspendido =
                procesoActual->prioridad == procesoElegido->prioridad &&
                procesoActual->tiempo_suspReady < procesoElegido->tiempo_suspReady;

            if (tieneMayorPrioridad || mismaPrioridadYMasTiempoSuspendido)
            {
                procesoElegido = procesoActual;
                indiceElegido = i;
            }
        }
    }
    pthread_mutex_unlock(&mutex_cola_suspReady);
    log_warning(kernel_log, "TENGO EL INDICE ELEGIDO %d", indiceElegido);
    if (indiceElegido != -1)
    {
        consultar_por_memoria(procesoElegido->pid, fd_memoria);
    }
    return;
}
