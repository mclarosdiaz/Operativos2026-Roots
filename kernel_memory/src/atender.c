#include "atender.h"

#include <stdlib.h>

t_list *lista_memory_stick;
t_list *lista_cpus;
int BLOCK_SIZE;
int SWAP_SIZE;
pthread_mutex_t mutex_lista_procesos_memoria;
pthread_mutex_t mutex_lista_huecos;
pthread_mutex_t mutex_lista_cpus;
pthread_mutex_t mutex_lista_ms;
pthread_mutex_t mutex_compactacion;
int PID_DESUSPENDER = -1;
pthread_mutex_t mutex_memoria_total;
int MEMORIA_TOTAL;
int FD_KS;
int FD_SWAP;
void *buffer_lectura;
sem_t sem_desuspender;
sem_t sem_kill;
sem_t sem_desuspender_compactacion;

int tamanioCompactacion;
int pidCompactacion;
int idSegmentoCompactacion;
int nbloqueGlobal = -1;
pthread_mutex_t mutex_shutdown = PTHREAD_MUTEX_INITIALIZER;
bool shutdown_en_curso = false;

void cerrar_todas_conexiones()
{
    // Evita que dos desconexiones simultáneas (ej. 2 MS a la vez) hagan esto dos veces
    pthread_mutex_lock(&mutex_shutdown);
    if (shutdown_en_curso)
    {
        pthread_mutex_unlock(&mutex_shutdown);
        return;
    }
    shutdown_en_curso = true;
    pthread_mutex_unlock(&mutex_shutdown);

    EN_FUNCIONAMIENTO = false;

    // Despierta al hilo aceptador (accept() bloqueado)
    shutdown(fd_server, SHUT_RDWR);
    close(fd_server);

    // Despierta a todos los hilos manejar_CPU
    pthread_mutex_lock(&mutex_lista_cpus);
    for (int i = 0; i < list_size(lista_cpus); i++)
    {
        t_cpu_cliente *cpu = list_get(lista_cpus, i);
        shutdown(cpu->fd_cpu, SHUT_RDWR);
    }
    pthread_mutex_unlock(&mutex_lista_cpus);

    // Despierta a todos los hilos manejar_memory_stick (incluidos los que no se desconectaron)
    pthread_mutex_lock(&mutex_lista_ms);
    for (int i = 0; i < list_size(lista_memory_stick); i++)
    {
        t_ms_cliente *ms = list_get(lista_memory_stick, i);
        shutdown(ms->fd_ms, SHUT_RDWR);
    }
    pthread_mutex_unlock(&mutex_lista_ms);

    // Despierta al hilo del Kernel Scheduler y al de SWAP
    if (FD_KS > 0)
        shutdown(FD_KS, SHUT_RDWR);
    if (FD_SWAP > 0)
        shutdown(FD_SWAP, SHUT_RDWR);

    // Despierta al hilo desuspender_proceso
    sem_post(&sem_desuspender);
    sem_post(&sem_kill);
}
t_list *requests_en_curso;
char *mostrar_bloque(void *elem)
{
    if (elem == NULL)
    {
        return "Null WTF";
    }
    t_bloque_swap *p = (t_bloque_swap *)elem;
    char *result = malloc(100);
    if (result)
    {
        sprintf(result, "n_bloque:%d\n pid:%d\n", p->nbloque, p->pid);
    }
    return result;
}
//@brief tiene el mutex de la lista de huecos
int espacio_huecos()
{
    int acum = 0;
    pthread_mutex_lock(&mutex_lista_huecos);
    for (int i = 0; i < list_size(lista_huecos); ++i)
    {
        t_hueco *h = list_get(lista_huecos, i);
        acum += h->tamanio;
    }
    pthread_mutex_unlock(&mutex_lista_huecos);
    return acum;
}

bool hay_espacio_total(int tamanio_segmento)
{
    int total_huecos = espacio_huecos();
    log_warning(mem_logger, "el espacio de hueco es %d y el tam total requerido es %d", total_huecos, tamanio_segmento);
    return (total_huecos - tamanio_segmento) >= 0;
}

void notificar_mss_a_cpu(int fd_cpu)
{
    t_paquete *paquete = crear_paquete(CPU_MEMORIA_DATA);
    int cantidad = list_size(lista_memory_stick);
    log_info(mem_logger, "Ms hasta ahora = %d", cantidad);
    t_ms_cliente *ms_s = malloc(sizeof(t_ms_cliente) * cantidad);
    log_warning(mem_logger, "enviadno info de ms_s a nueva cpu");

    for (int i = 0; i < cantidad; i++)
    {
        log_warning(mem_logger, "la cantidad de la lista es %d", cantidad);
        t_ms_cliente *ms_aux = list_get(lista_memory_stick, i);
        if (ms_aux == NULL)
        {
            log_error(mem_logger, "ms_aux es NULL en i=%d", i);
            abort();
        }
        else if (ms_aux->ms_puerto <= 0)
        {
            log_error(mem_logger, "puerto NULL en i=%d", i);
            continue;
        }
        ms_s[i] = *ms_aux;
    }
    log_warning(mem_logger, "termine envio puertos a nueva cpu");
    agregar_a_paquete(paquete, &cantidad, sizeof(int));
    agregar_a_paquete(paquete, ms_s, sizeof(t_ms_cliente) * cantidad);
    enviar_paquete(paquete, fd_cpu);
    eliminar_paquete(paquete);
    free(ms_s);
}
void notificar_segmentomax_a_cpu(int fd_cpu)
{
    t_paquete *paquete = crear_paquete(TAM_MAX_SEG);
    log_warning(mem_logger, "envio Max SEG a nueva cpu %d", fd_cpu);
    agregar_a_paquete(paquete, &SEGMENT_MAX_SIZE, sizeof(int));
    enviar_paquete(paquete, fd_cpu);
    eliminar_paquete(paquete);
}
void notificar_nueva_ms_a_cpus(t_ms_cliente *nueva_ms)
{
    int cantidad = list_size(lista_cpus);
    log_warning(mem_logger, "envio nueva ms a las cpus");
    for (int i = 0; i < cantidad; i++)
    {
        t_cpu_cliente *cpu_aux = list_get(lista_cpus, i);
        if (cpu_aux == NULL)
        {
            log_error(mem_logger, "cpu_aux es NULL en i=%d", i);
            abort();
        }
        t_paquete *paquete = crear_paquete(CPU_NUEVA_MS);
        agregar_a_paquete(paquete, nueva_ms, sizeof(t_ms_cliente));
        enviar_paquete(paquete, cpu_aux->fd_cpu);
        eliminar_paquete(paquete);
    }
    log_warning(mem_logger, "termino envio puertos a las cpus");
}

void manejar_CPU(int fd_cpu)
{
    t_cpu_cliente *cpu = malloc(sizeof(t_cpu_cliente));
    cpu->fd_cpu = fd_cpu;

    // cpu->cpu_id = list_size(lista_cpus); // revisar si manda cpu

    pthread_mutex_lock(&mutex_lista_cpus);
    list_add(lista_cpus, cpu);
    pthread_mutex_unlock(&mutex_lista_cpus);

    notificar_mss_a_cpu(fd_cpu);
    notificar_segmentomax_a_cpu(fd_cpu);

    log_info(mem_logger, "cliente conectada fd=%d", fd_cpu);

    while (EN_FUNCIONAMIENTO)
    {
        t_paquete *paquete_in = recibir_paquete(fd_cpu);

        if (!paquete_in)
        {
            log_info(mem_logger, "CPU desconectada fd=%d", fd_cpu);
            break;
        }

        switch (paquete_in->cod_op)
        {
        case ID:
        {
            int des = 0;
            int *id_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int id = *id_ptr;
            free(id_ptr);
            log_info(mem_logger, "## CPU %d Conectada", id);
            break;
        }
        case CONTEXTO:
        {
            int des = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);
            log_info(mem_logger, "listsize{%d}", list_size(lista_procesos_memoria));
            // hay un error aca
            t_proceso *proceso = buscar_proceso(lista_procesos_memoria, pid);
            if (proceso == NULL)
            {
                log_warning(mem_logger, "Proceso no encontrado %d", pid);
                break;
            }
            log_info(mem_logger, "Enviando contexto de Proceso{pid:%d, path:%s\n,pc:%d}", proceso->PID, proceso->path_archivo, proceso->registros->pc);

            t_paquete *paquete = crear_paquete(CONTEXTO);
            agregar_a_paquete(paquete, proceso->registros, sizeof(t_registrosProcesos));

            enviar_paquete(paquete, fd_cpu);
            eliminar_paquete(paquete);
            break;
        }
        case INSTRUCCION:
        {
            int des = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);
            int *pc_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int pc = *pc_ptr;
            free(pc_ptr);
            char *aux_buff = devolver_instruccion(pid, pc);
            usleep(INSTRUCTION_DELAY * 1000);

            t_paquete *paquete = crear_paquete(INSTRUCCION);
            int longtud = strlen(aux_buff) + 1;
            agregar_a_paquete(paquete, &longtud, sizeof(int));
            agregar_a_paquete(paquete, aux_buff, longtud);

            enviar_paquete(paquete, fd_cpu);
            eliminar_paquete(paquete);
            free(aux_buff);
            log_info(mem_logger, "Enviando instruccion de p%d a  CPU %d", pid, fd_cpu);
            break;
        }
        case ACTUALIZAR_CONTEXTO:
        {
            int des = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);
            t_registrosProcesos *regx = (t_registrosProcesos *)extraer_paquete(paquete_in, &des, sizeof(t_registrosProcesos));
            log_info(mem_logger, "Actualizo contectio PID:%d  r->pc = %d", pid, regx->pc);
            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            t_proceso *proc = buscar_proceso(lista_procesos_memoria, pid);
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);
            if (proc->registros != NULL)
            {
                free(proc->registros);
            }
            proc->registros = regx;
            break;
        }
        case TABLA_SEGMENTOS:
        {
            int des = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);

            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            t_proceso *proc = buscar_proceso(lista_procesos_memoria, pid);

            if (!proc)
            {
                pthread_mutex_unlock(&mutex_lista_procesos_memoria);
                log_error(mem_logger, "ERROR PROC NO ENCONTRADO");
                abort();
            }
            int cantidad_segmentos = list_size(proc->tabla_segmento);
            // log_info(mem_logger, "cantidad de segmentos a mandar es %d", cantidad_segmentos);
            t_segmento *ts_s = malloc(sizeof(t_segmento) * cantidad_segmentos);
            log_warning(mem_logger, "empaquetando segmentos de %d", pid);
            for (int i = 0; i < cantidad_segmentos; i++)
            {
                t_segmento *seg = list_get(proc->tabla_segmento, i);
                if (seg == NULL)
                {
                    log_error(mem_logger, "seg  es NULL en i=%d", i);
                    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
                    abort();
                }
                ts_s[i] = *seg;
            }
            t_paquete *paquete = crear_paquete(TABLA_SEGMENTOS);
            agregar_a_paquete(paquete, &cantidad_segmentos, sizeof(int));
            agregar_a_paquete(paquete, ts_s, sizeof(t_segmento) * cantidad_segmentos);
            enviar_paquete(paquete, fd_cpu);
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);

            eliminar_paquete(paquete);
            free(ts_s);
            log_info(mem_logger, "Enviando tabla segmento de pid %d a  CPU %d", pid, fd_cpu);
            break;
        }

        default:
            log_warning(mem_logger, "Op desconocida de CPU");
            break;
        }

        eliminar_paquete(paquete_in);
    }

    pthread_mutex_lock(&mutex_lista_cpus);
    list_remove_element(lista_cpus, cpu);
    pthread_mutex_unlock(&mutex_lista_cpus);

    free(cpu);
    close(fd_cpu);
}

void manejar_memory_stick(int fd_ms)
{
    t_ms_cliente *ms = malloc(sizeof(t_ms_cliente));
    ms->fd_ms = fd_ms;
    // ms->id = list_size(lista_memory_stick);

    log_info(mem_logger, "conexion de cliente fd=%d", fd_ms);

    while (EN_FUNCIONAMIENTO)
    {

        t_paquete *paquete_in = recibir_paquete(fd_ms);

        if (!paquete_in)
        {
            log_info(mem_logger, "MS desconectada");
            t_paquete *paquete_bsod = crear_paquete(BSOD);
            agregar_a_paquete(paquete_bsod, &ms->ms_puerto, sizeof(int));
            if (EN_FUNCIONAMIENTO)
                enviar_paquete(paquete_bsod, FD_KS);
            eliminar_paquete(paquete_bsod);
            cerrar_todas_conexiones();
            break;
        }

        switch (paquete_in->cod_op)
        {
        case MEMORY_STICK_DATA:
        {
            log_info(mem_logger, "DATA INICIAL MS RECIBIDA");
            int desplazamiento = 0;
            int *tam_mem_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int tam_mem = *tam_mem_ptr;
            free(tam_mem_ptr);
            int *puerto_ms_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int puerto_ms = *puerto_ms_ptr;
            free(puerto_ms_ptr);

            ms->ms_puerto = puerto_ms;
            ms->tamanio = tam_mem;
            pthread_mutex_lock(&mutex_memoria_total);
            ms->dir_inicio = MEMORIA_TOTAL;
            MEMORIA_TOTAL += ms->tamanio;
            pthread_mutex_unlock(&mutex_memoria_total);

            pthread_mutex_lock(&mutex_lista_ms);
            list_add(lista_memory_stick, ms);
            pthread_mutex_unlock(&mutex_lista_ms);

            pthread_mutex_lock(&mutex_lista_huecos);
            add_nuevo_hueco(ms->dir_inicio, ms->tamanio);
            pthread_mutex_unlock(&mutex_lista_huecos);

            notificar_nueva_ms_a_cpus(ms);
            log_info(mem_logger, "## Memory Stick de %d bytes Conectada", ms->tamanio);

            t_request *req = malloc(sizeof(t_request));
            req->id = puerto_ms;
            sem_init(&req->sem_fin, 0, 0);
            pthread_mutex_init(&req->lock, NULL);
            registrar_request(req);

            // notificar nueva memoria total a
            t_paquete *paquete = crear_paquete(AMPLIACION_MEMORIA);

            pthread_mutex_lock(&mutex_memoria_total);
            agregar_a_paquete(paquete, &MEMORIA_TOTAL, sizeof(int));
            pthread_mutex_unlock(&mutex_memoria_total);

            enviar_paquete(paquete, FD_KS);
            eliminar_paquete(paquete);

            pthread_mutex_lock(&mutex_lista_huecos);
            mergear_huecos();
            pthread_mutex_unlock(&mutex_lista_huecos);

            break;
        }
        case MS_READ:
        {
            int desplazamiento = 0;

            int *leng_ptr = extraer_paquete(
                paquete_in,
                &desplazamiento,
                sizeof(int));

            if (leng_ptr == NULL)
            {
                log_error(mem_logger, "MS_READ sin tamaño");
                break;
            }

            int leng = *leng_ptr;
            free(leng_ptr);

            if (leng <= 0)
            {
                log_error(
                    mem_logger,
                    "MS_READ recibió tamaño inválido: %d",
                    leng);
                break;
            }

            void *data = extraer_paquete(
                paquete_in,
                &desplazamiento,
                leng);

            if (data == NULL)
            {
                log_error(mem_logger, "MS_READ sin datos");
                break;
            }

            t_request *req =
                buscar_request(ms->ms_puerto);

            if (req == NULL)
            {
                log_error(
                    mem_logger,
                    "No existe request para MS puerto=%d",
                    ms->ms_puerto);

                free(data);
                break;
            }

            /*
             * No uses %s: los datos no necesariamente terminan
             * en '\0' y pueden ser binarios.
             */
            log_info(
                mem_logger,
                "Llegó MS_READ de %d bytes desde puerto %d",
                leng,
                ms->ms_puerto);

            pthread_mutex_lock(&req->lock);

            void *nuevo_buffer =
                realloc(req->buffer, leng);

            if (nuevo_buffer == NULL)
            {
                pthread_mutex_unlock(&req->lock);

                log_error(
                    mem_logger,
                    "No se pudo reservar buffer de %d bytes",
                    leng);

                free(data);
                break;
            }

            req->buffer = nuevo_buffer;

            memcpy(
                req->buffer,
                data,
                leng);

            pthread_mutex_unlock(&req->lock);

            free(data);

            sem_post(&req->sem_fin);

            log_info(mem_logger, "+ sem req");

            break;
        }
        default:
            log_warning(mem_logger, "Op desconocida de MS %d", paquete_in->cod_op);
            break;
        }

        eliminar_paquete(paquete_in);
    }

    pthread_mutex_lock(&mutex_lista_ms);
    bool efectivo = list_remove_element(lista_memory_stick, ms);
    pthread_mutex_unlock(&mutex_lista_ms);

    if (!efectivo)
    {
        log_warning(mem_logger, "MS fd:%d removido no encontrado", fd_ms);
    }

    free(ms);
    close(fd_ms);
}

void avisar_compactacion()
{
    int a = 1;
    t_paquete *paquete = crear_paquete(INICIAR_COMPACTACION);
    agregar_a_paquete(paquete, &a, sizeof(int));
    enviar_paquete(paquete, FD_KS);
    eliminar_paquete(paquete);
}

bool ordenar_por_base(void *a, void *b)
{
    t_segmento *sa = (t_segmento *)a;
    t_segmento *sb = (t_segmento *)b;

    return sa->base < sb->base;
}
void realizar_compactacion()
{
    log_info(mem_logger, "## Inicio de compactacion");

    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_huecos);
    pthread_mutex_lock(&mutex_lista_ms);

    t_list *lista_todos_segmentos = list_create();

    for (int i = 0; i < list_size(lista_procesos_memoria); i++)
    {
        t_proceso *proc =
            list_get(lista_procesos_memoria, i);

        if (proc == NULL)
            continue;

        for (int j = 0; j < list_size(proc->tabla_segmento); j++)
        {
            t_segmento *seg =
                list_get(proc->tabla_segmento, j);

            if (seg != NULL)
                list_add(lista_todos_segmentos, seg);
        }
    }

    list_sort(
        lista_todos_segmentos,
        ordenar_por_base);

    int proxima_base_libre = 0;

    for (int i = 0; i < list_size(lista_todos_segmentos); i++)
    {
        t_segmento *seg =
            list_get(lista_todos_segmentos, i);

        if (seg == NULL)
            continue;

        if (seg->base != proxima_base_libre)
        {
            mover_datos(
                seg->base,
                proxima_base_libre,
                seg->tamanio);

            seg->base = proxima_base_libre;
            seg->limite =
                seg->base +
                seg->tamanio -
                1;
        }

        proxima_base_libre += seg->tamanio;
    }

    list_clean_and_destroy_elements(
        lista_huecos,
        free);

    int espacio_libre =
        MEMORIA_TOTAL -
        proxima_base_libre;

    if (espacio_libre > 0)
    {
        /*
         * Esta función no debe volver a tomar
         * mutex_lista_huecos, porque ya está tomado.
         */
        add_nuevo_hueco(
            proxima_base_libre,
            espacio_libre);
    }

    usleep(COMPACTION_DELAY * 1000);

    pthread_mutex_unlock(&mutex_lista_ms);
    pthread_mutex_unlock(&mutex_lista_huecos);
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);

    log_info(mem_logger, "## Listas de control");

    pthread_mutex_lock(&mutex_lista_huecos);

    /* char *texto_huecos =
        mostrar_lista(
            "Huecos: ",
            lista_huecos,
            mostrar_hueco); */

    // log_info(mem_logger, "%s", texto_huecos);
    // free(texto_huecos);

    pthread_mutex_unlock(&mutex_lista_huecos);

    pthread_mutex_lock(&mutex_lista_procesos_memoria);

    /* char *texto_procesos =
        mostrar_lista(
            "Procesos en memoria: ",
            lista_procesos_memoria,
            mostrar_proceso);

    log_info(mem_logger, "%s", texto_procesos);
    free(texto_procesos); */

    pthread_mutex_unlock(
        &mutex_lista_procesos_memoria);

    log_info(mem_logger, "## Fin movimiento de compactacion");

    list_destroy(lista_todos_segmentos);
}
char *mostrar_proceso(void *elem)
{
    if (elem == NULL)
    {
        return "proces Null WTF";
    }
    t_proceso *p = (t_proceso *)elem;
    char *result = malloc(100);
    if (result)
    {
        sprintf(result, "Proceso.PID:%d\n      limite:%s\n",
                p->PID, mostrar_lista("Tabla Segmentos proc: ", p->tabla_segmento, mostrar_segmento));
    }
    return result;
}
char *mostrar_hueco(void *elem)
{
    if (elem == NULL)
    {
        return "Hueco Null WTF";
    }
    t_hueco *hueco = (t_hueco *)elem;
    char *result = malloc(100);
    if (result)
    {
        sprintf(result, "Hueco{inicio:%d, tamanio:%d, limite:%d}\n",
                hueco->inicio, hueco->tamanio, hueco->limite);
    }
    return result;
}
char *mostrar_segmento(void *elem)
{
    if (elem == NULL)
    {
        return "Seg Null WTF";
    }
    t_segmento *e = (t_segmento *)elem;
    char *result = malloc(100);
    if (result)
    {
        sprintf(result, "Seg{id:%d, inicio:%d, tamanio:%d, limite:%d}\n",
                e->numero_segmento, e->base, e->tamanio, e->limite);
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
bool hay_espacio_para_unswap(int pid)
{
    // checkear si hay espacio total para todos los segmentos del proceso suspendido
    pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
    int tam_proceso = 0;
    t_proceso *proc = buscar_proceso(lista_procesos_suspendidos, pid);
    for (int i = 0; i < list_size(proc->tabla_segmento); i++)
    {
        t_segmento *seg = (t_segmento *)list_get(proc->tabla_segmento, i);
        tam_proceso += seg->tamanio;
    }
    pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);
    return hay_espacio_total(tam_proceso);
}
void manejar_kernel_scheduler(int fd_ks)
{
    FD_KS = fd_ks;
    log_info(mem_logger, "## Kernel Scheduler Conectado - FD del socket: %d", FD_KS);

    while (EN_FUNCIONAMIENTO)
    {
        t_paquete *paquete_in = recibir_paquete(FD_KS);

        if (!paquete_in)
        {
            log_info(mem_logger, "KS desconectada");
            cerrar_todas_conexiones();
            break;
        }

        switch (paquete_in->cod_op)
        {
        case EXIT:
        {
            EN_FUNCIONAMIENTO = false;
            close(fd_server);
            sem_post(&sem_desuspender);
            log_info(mem_logger, "KS end", FD_KS);
            eliminar_paquete(paquete_in);
            close(FD_KS);
            return;
            break;
        }
        case NUEVO:
        {
            log_info(mem_logger, "Request NUEVO PROCESO");
            int desplazamiento = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);
            int *leng_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int)); // ya viene con +1
            int leng = *leng_ptr;
            free(leng_ptr);
            char *proc_path = (char *)extraer_paquete(paquete_in, &desplazamiento, leng);
            // log_warning(mem_logger, "El path del proc es %s", proc_path);
            t_proceso *proc = crear_proceso(pid, proc_path, leng); // if (!proc){/**/} // adentro crear proceso

            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            list_add(lista_procesos_memoria, proc);
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);
            log_info(mem_logger, "## PID: %d - Proceso Creado", pid);

            free(proc_path);
            t_paquete *paqueteConfirmacion = crear_paquete(NUEVO);
            agregar_a_paquete(paqueteConfirmacion, &pid, sizeof(int));
            enviar_paquete(paqueteConfirmacion, fd_ks);
            eliminar_paquete(paqueteConfirmacion);
            log_info(mem_logger, "Le envie confirmacion a kernel");
            break;
        }
        case SUSPENSION:
        {
            int desplazamiento = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);
            log_warning(mem_logger, "INICIO SUSPENDO PROCESO %d", pid);

            suspender_proceso(pid);

            // t_paquete *paquete = crear_paquete(SUSPENSION);
            // agregar_a_paquete(paquete, &pid, sizeof(int));
            // enviar_paquete(paquete, fd_ks);
            log_info(mem_logger, "TERMINE SUSPECION PID %d", pid);
            break;
        }
        case DESUSPENSION:
        {
            int desplazamiento = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);
            log_warning(mem_logger, "INICIO DESUSPENDO PROCESO %d", pid);
            PID_DESUSPENDER = pid;
            sem_post(&sem_desuspender);
            // desuspender_proceso(pid);
            break;
        }
        case STDOUT_MEM:
        {
            int desplazamiento_paquete = 0;

            int *tamanio_ptr = extraer_paquete(
                paquete_in,
                &desplazamiento_paquete,
                sizeof(int));
            int tamanio = *tamanio_ptr;
            free(tamanio_ptr);

            int *dir_logica_ptr = extraer_paquete(
                paquete_in,
                &desplazamiento_paquete,
                sizeof(int));
            int dir_logica = *dir_logica_ptr;
            free(dir_logica_ptr);

            int *pid_ptr = extraer_paquete(
                paquete_in,
                &desplazamiento_paquete,
                sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);

            int numero_segmento =
                dir_logica / SEGMENT_MAX_SIZE;

            int desplazamiento_segmento =
                dir_logica % SEGMENT_MAX_SIZE;

            pthread_mutex_lock(&mutex_lista_procesos_memoria);

            t_proceso *proceso =
                buscar_proceso(lista_procesos_memoria, pid);

            pthread_mutex_unlock(&mutex_lista_procesos_memoria);

            if (proceso == NULL)
            {
                log_error(
                    mem_logger,
                    "STDOUT_MEM: no existe el PID %d",
                    pid);

                break;
            }

            t_segmento *segmento =
                buscar_segmento(
                    proceso->tabla_segmento,
                    numero_segmento);

            if (segmento == NULL)
            {
                log_error(
                    mem_logger,
                    "STDOUT_MEM: PID %d no posee segmento %d",
                    pid,
                    numero_segmento);

                break;
            }

            if (desplazamiento_segmento + tamanio >
                segmento->tamanio)
            {
                log_error(
                    mem_logger,
                    "STDOUT_MEM: acceso fuera de segmento. "
                    "PID=%d SEG=%d desplazamiento=%d tamaño=%d límite=%d",
                    pid,
                    numero_segmento,
                    desplazamiento_segmento,
                    tamanio,
                    segmento->tamanio);

                break;
            }

            int dir_fisica_global =
                segmento->base + desplazamiento_segmento;

            log_info(
                mem_logger,
                "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d",
                pid,
                dir_fisica_global,
                tamanio);

            void *datos = malloc(tamanio);

            if (datos == NULL)
            {
                log_error(
                    mem_logger,
                    "STDOUT_MEM: no se pudo reservar memoria para %d bytes",
                    tamanio);

                break;
            }

            leer(
                dir_fisica_global,
                tamanio,
                datos);

            log_info(
                mem_logger,
                "## Datos leídos: %.*s",
                tamanio,
                (char *)datos);

            t_paquete *paquete_respuesta =
                crear_paquete(STDOUT_MEM);

            agregar_a_paquete(
                paquete_respuesta,
                &pid,
                sizeof(int));

            agregar_a_paquete(
                paquete_respuesta,
                &tamanio,
                sizeof(int));

            agregar_a_paquete(
                paquete_respuesta,
                datos,
                tamanio);

            enviar_paquete(
                paquete_respuesta,
                fd_ks);

            log_info(
                mem_logger,
                "STDOUT_MEM enviado para PID %d",
                pid);

            eliminar_paquete(paquete_respuesta);
            free(datos);

            break;
        }
        case STDIN_MEM:
        {
            int desplazamiento_paquete = 0;

            int *pid_ptr = extraer_paquete(
                paquete_in,
                &desplazamiento_paquete,
                sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);

            int *dir_logica_ptr = extraer_paquete(
                paquete_in,
                &desplazamiento_paquete,
                sizeof(int));
            int dir_logica = *dir_logica_ptr;
            free(dir_logica_ptr);

            int *tamanio_ptr = extraer_paquete(
                paquete_in,
                &desplazamiento_paquete,
                sizeof(int));
            int tamanio = *tamanio_ptr;
            free(tamanio_ptr);

            void *datos = extraer_paquete(
                paquete_in,
                &desplazamiento_paquete,
                tamanio);

            int numero_segmento = dir_logica / SEGMENT_MAX_SIZE;
            int desplazamiento_segmento = dir_logica % SEGMENT_MAX_SIZE;
            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            t_proceso *proceso = buscar_proceso(lista_procesos_memoria, pid);
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);
            if (proceso == NULL)
            {
                log_error(
                    mem_logger,
                    "STDIN_MEM: no existe el PID %d",
                    pid);

                free(datos);
                break;
            }

            t_segmento *segmento = buscar_segmento(proceso->tabla_segmento, numero_segmento);

            if (segmento == NULL)
            {
                log_error(
                    mem_logger,
                    "STDIN_MEM: PID %d no posee segmento %d",
                    pid,
                    numero_segmento);

                free(datos);
                break;
            }

            if (desplazamiento_segmento + tamanio > segmento->tamanio)
            {
                log_error(
                    mem_logger,
                    "STDIN_MEM: acceso fuera de segmento. "
                    "PID=%d SEG=%d desplazamiento=%d tamaño=%d límite=%d",
                    pid,
                    numero_segmento,
                    desplazamiento_segmento,
                    tamanio,
                    segmento->tamanio);

                free(datos);
                break;
            }

            int dir_fisica_global =
                segmento->base + desplazamiento_segmento;

            log_info(
                mem_logger,
                "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d",
                pid,
                dir_fisica_global,
                tamanio);

            escribir(
                dir_fisica_global,
                tamanio,
                datos);

            free(datos);
            break;
        }
        case MEM_FREE:
        {
            int des = 0;
            int *idSegemento_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int idSegemento = *idSegemento_ptr;
            free(idSegemento_ptr);
            int *pid_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);

            pthread_mutex_lock(&mutex_lista_procesos_memoria);

            libera_segmento(pid, idSegemento, lista_procesos_memoria);

            pthread_mutex_unlock(&mutex_lista_procesos_memoria);

            log_warning(mem_logger, "##Libero segmento %d de proceso %d", idSegemento, pid);
            break;
        }
        case FINALIZAR_PROCESO: // TERMINAR CASE
        {
            int des = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &des, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);
            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            t_proceso *proc = buscar_proceso(lista_procesos_memoria, pid);
            if (!proc)
            {
                log_error(mem_logger, "ERROR PROC %d NO ENCONTRADO EN MEMORIA", pid);
                pthread_mutex_unlock(&mutex_lista_procesos_memoria);
                pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
                proc = buscar_proceso(lista_procesos_suspendidos, pid);
                if (!proc)
                {
                    log_error(mem_logger, "ERROR PROC %d NO ENCONTRADO", pid);
                    abort();
                }
                for (int i = 0; i < list_size(proc->tabla_segmento); i++)
                {
                    int id_seg = ((t_segmento *)list_get(proc->tabla_segmento, i))->numero_segmento;
                    libera_segmento(pid, id_seg, lista_procesos_suspendidos);
                }
                if (!list_remove_element(lista_procesos_suspendidos, proc))
                {
                    log_error(mem_logger, "ERROR PROC %d NO REMOVIDO SUSPENDIDOS", pid);
                    abort();
                }

                pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);

                log_info(mem_logger, "##finalizo proceso %d", pid);
                break;
            }
            for (int i = 0; i < list_size(proc->tabla_segmento); i++)
            {
                int id_seg = ((t_segmento *)list_get(proc->tabla_segmento, i))->numero_segmento;
                libera_segmento(pid, id_seg, lista_procesos_memoria);
            }
            if (!list_remove_element(lista_procesos_memoria, proc))
            {
                log_error(mem_logger, "ERROR PROC %d NO REMOVIDO MEMORIA", pid);
                abort();
            }
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);

            log_info(mem_logger, "##finalizo proceso %d", pid);
            break;
        }
        case MEM_DISPONIBLE:
        {
            int desplazamiento = 0;
            int *pid_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int pid = *pid_ptr;
            free(pid_ptr);
            log_info(mem_logger, "##Recibi MEMORIA DISPONIBLE");

            int result = hay_espacio_para_unswap(pid) ? 1 : 0;
            t_paquete *paquete = crear_paquete(MEM_DISPONIBLE);
            agregar_a_paquete(paquete, &pid, sizeof(int));
            agregar_a_paquete(paquete, &result, sizeof(int));
            enviar_paquete(paquete, fd_ks);
            eliminar_paquete(paquete);
            break;
        }
        case MEM_ALLOC:
        {
            int desplazamiento = 0;

            int *idSegmento_ptr =
                extraer_paquete(
                    paquete_in,
                    &desplazamiento,
                    sizeof(int));

            int idSegmento = *idSegmento_ptr;
            free(idSegmento_ptr);

            int *tamanio_ptr =
                extraer_paquete(
                    paquete_in,
                    &desplazamiento,
                    sizeof(int));

            int tamanio = *tamanio_ptr;
            free(tamanio_ptr);

            int *pid_ptr =
                extraer_paquete(
                    paquete_in,
                    &desplazamiento,
                    sizeof(int));

            int pid = *pid_ptr;
            free(pid_ptr);
            if (tamanio > SEGMENT_MAX_SIZE)
            {
                t_paquete *respuesta = crear_paquete(ERROR_SEGMENTO);
                agregar_a_paquete(respuesta, &pid, sizeof(int));
                enviar_paquete(respuesta, fd_ks);
                eliminar_paquete(respuesta);
                break;
            }

            /*
             * Guardamos la operación pendiente por si
             * es necesario compactar.
             */
            pthread_mutex_lock(&mutex_compactacion);

            tamanioCompactacion = tamanio;
            pidCompactacion = pid;
            idSegmentoCompactacion = idSegmento;

            pthread_mutex_unlock(&mutex_compactacion);

            int base_asignada = -1;

            /*
             * Buscar y consumir el hueco dentro de la misma
             * sección crítica. Después no usamos el puntero.
             */
            pthread_mutex_lock(&mutex_lista_huecos);

            t_hueco *hueco =
                buscar_hueco(tamanio);

            if (hueco != NULL)
            {
                base_asignada = hueco->inicio;

                log_info(
                    mem_logger,
                    "Hueco elegido: inicio=%d tamanio=%d limite=%d",
                    hueco->inicio,
                    hueco->tamanio,
                    hueco->limite);

                ajustar_hueco(
                    hueco,
                    tamanio);
            }

            pthread_mutex_unlock(&mutex_lista_huecos);

            /*
             * No había hueco contiguo.
             */
            if (base_asignada == -1)
            {
                if (hay_espacio_total(tamanio))
                {
                    /*
                     * El proceso continúa bloqueado.
                     * No enviar MEM_ALLOC_OK.
                     */
                    avisar_compactacion();
                }
                else
                {
                    log_error(
                        mem_logger,
                        "No hay espacio para PID=%d segmento=%d tamanio=%d",
                        pid,
                        idSegmento,
                        tamanio);

                    t_paquete *respuesta =
                        crear_paquete(ERROR_SEGMENTO);

                    agregar_a_paquete(
                        respuesta,
                        &pid,
                        sizeof(int));

                    enviar_paquete(
                        respuesta,
                        fd_ks);

                    eliminar_paquete(respuesta);
                }

                break;
            }

            /*
             * Había hueco: creamos el segmento normalmente.
             */
            t_segmento *segmento =
                crear_segmento(
                    base_asignada,
                    tamanio);

            if (segmento == NULL)
            {
                log_error(
                    mem_logger,
                    "No se pudo crear segmento para PID=%d",
                    pid);

                t_paquete *respuesta =
                    crear_paquete(ERROR_SEGMENTO);

                agregar_a_paquete(
                    respuesta,
                    &pid,
                    sizeof(int));

                enviar_paquete(
                    respuesta,
                    fd_ks);

                eliminar_paquete(respuesta);

                break;
            }

            pthread_mutex_lock(
                &mutex_lista_procesos_memoria);

            t_proceso *p =
                buscar_proceso(
                    lista_procesos_memoria,
                    pid);

            if (p == NULL)
            {
                pthread_mutex_unlock(
                    &mutex_lista_procesos_memoria);

                log_error(
                    mem_logger,
                    "No existe PID=%d durante MEM_ALLOC",
                    pid);

                free(segmento);

                t_paquete *respuesta =
                    crear_paquete(ERROR_SEGMENTO);

                agregar_a_paquete(
                    respuesta,
                    &pid,
                    sizeof(int));

                enviar_paquete(
                    respuesta,
                    fd_ks);

                eliminar_paquete(respuesta);

                break;
            }

            add_segmento_a(
                p,
                segmento,
                idSegmento);

            pthread_mutex_unlock(
                &mutex_lista_procesos_memoria);

            log_info(
                mem_logger,
                "## PID: %d - Segmento Creado %d - Tamaño: %d - Base: %d",
                pid,
                idSegmento,
                tamanio,
                base_asignada);

            /*
             * La asignación terminó sin compactación.
             * Recién ahora Kernel Scheduler puede devolver
             * el proceso de BLOCK a READY.
             */
            t_paquete *respuesta =
                crear_paquete(MEM_ALLOC_OK);

            agregar_a_paquete(
                respuesta,
                &pid,
                sizeof(int));

            enviar_paquete(
                respuesta,
                fd_ks);

            eliminar_paquete(respuesta);

            log_info(
                mem_logger,
                "## MEM_ALLOC_OK enviado para PID %d",
                pid);

            /*
             * Ya no queda una compactación pendiente.
             */
            pthread_mutex_lock(&mutex_compactacion);

            tamanioCompactacion = -1;
            pidCompactacion = -1;
            idSegmentoCompactacion = -1;

            pthread_mutex_unlock(&mutex_compactacion);

            break;
        }
        case INICIAR_COMPACTACION:
        {
            log_info(mem_logger, "## Recibi INICIAR_COMPACTACION");

            pthread_mutex_lock(&mutex_compactacion);

            realizar_compactacion();

            int base_asignada = -1;

            pthread_mutex_lock(&mutex_lista_huecos);

            t_hueco *hueco = buscar_hueco(tamanioCompactacion);

            if (hueco != NULL)
            {
                base_asignada = hueco->inicio;
                ajustar_hueco(hueco, tamanioCompactacion);
            }

            pthread_mutex_unlock(&mutex_lista_huecos);

            if (base_asignada == -1)
            {
                log_error(
                    mem_logger,
                    "No hay hueco post compactacion: PID=%d seg=%d tam=%d",
                    pidCompactacion,
                    idSegmentoCompactacion,
                    tamanioCompactacion);

                t_paquete *error = crear_paquete(ERROR_SEGMENTO);

                agregar_a_paquete(
                    error,
                    &pidCompactacion,
                    sizeof(int));

                enviar_paquete(error, FD_KS);
                eliminar_paquete(error);

                pthread_mutex_unlock(&mutex_compactacion);
                break;
            }

            if (
                compactacion_por_suspencion &&
                nbloqueGlobal != -1 &&
                pidCompactacion != -1)
            {
                t_proceso *p = buscar_proceso(
                    lista_procesos_memoria,
                    pidCompactacion);

                if (p == NULL)
                {
                    log_error(
                        mem_logger,
                        "No existe PID %d post compactacion",
                        pidCompactacion);

                    pthread_mutex_unlock(&mutex_compactacion);
                    break;
                }

                t_segmento *segmento = buscar_segmento(
                    p->tabla_segmento,
                    idSegmentoCompactacion);

                if (segmento == NULL)
                {
                    log_error(
                        mem_logger,
                        "No existe segmento %d del PID %d",
                        idSegmentoCompactacion,
                        pidCompactacion);

                    pthread_mutex_unlock(&mutex_compactacion);
                    break;
                }

                realloc_segmento(segmento, base_asignada);

                void *buffer = malloc(segmento->tamanio);

                leer_swap(
                    nbloqueGlobal,
                    segmento->tamanio,
                    buffer);

                escribir(
                    segmento->base,
                    segmento->tamanio,
                    buffer);

                free(buffer);

                nbloqueGlobal = -1;

                sem_post(&sem_desuspender_compactacion);
            }
            else if (
                !compactacion_por_suspencion &&
                pidCompactacion != -1 &&
                nbloqueGlobal == -1)
            {
                t_proceso *p = buscar_proceso(
                    lista_procesos_memoria,
                    pidCompactacion);

                if (p == NULL)
                {
                    log_error(
                        mem_logger,
                        "No existe PID %d post compactacion",
                        pidCompactacion);

                    pthread_mutex_unlock(&mutex_compactacion);
                    break;
                }

                t_segmento *segmento = crear_segmento(
                    base_asignada,
                    tamanioCompactacion);

                add_segmento_a(
                    p,
                    segmento,
                    idSegmentoCompactacion);

                log_info(
                    mem_logger,
                    "## PID: %d - Segmento Creado %d - Tamaño: %d - Base: %d luego de compactar",
                    pidCompactacion,
                    idSegmentoCompactacion,
                    tamanioCompactacion,
                    base_asignada);
            }
            else
            {
                log_error(
                    mem_logger,
                    "Estado invalido post compactacion: bloque=%d pid=%d suspension=%d",
                    nbloqueGlobal,
                    pidCompactacion,
                    compactacion_por_suspencion);

                pthread_mutex_unlock(&mutex_compactacion);
                break;
            }

            /*
             * Recién acá:
             * - los datos ya fueron movidos;
             * - el hueco ya fue consumido;
             * - el segmento ya fue creado o reubicado.
             */
            t_paquete *fin = crear_paquete(FIN_COMPACTACION);

            int resultado = pidCompactacion;

            agregar_a_paquete(
                fin,
                &resultado,
                sizeof(int));

            enviar_paquete(
                fin,
                FD_KS);

            eliminar_paquete(fin);

            log_info(
                mem_logger,
                "## FIN_COMPACTACION enviado al Kernel Scheduler");

            pidCompactacion = -1;
            idSegmentoCompactacion = -1;
            tamanioCompactacion = -1;
            compactacion_por_suspencion = false;

            pthread_mutex_unlock(&mutex_compactacion);

            break;
        }
        default:
            log_warning(mem_logger, "Op desconocida de KS %d", paquete_in->cod_op);
            break;
        }

        eliminar_paquete(paquete_in);
    }

    close(FD_KS);
}

void manejar_SWAP(int fd_swp)
{
    FD_SWAP = fd_swp;
    log_info(mem_logger, "SWAP conectada fd=%d", FD_SWAP);

    t_request *req = malloc(sizeof(t_request));
    req->id = FD_SWAP;
    sem_init(&req->sem_fin, 0, 0);
    pthread_mutex_init(&req->lock, NULL);
    registrar_request(req);
    while (EN_FUNCIONAMIENTO)
    {
        t_paquete *paquete_in = recibir_paquete(FD_SWAP);

        if (!paquete_in)
        {
            log_info(mem_logger, "SWAP desconectada fd=%d", FD_SWAP);
            break;
        }

        switch (paquete_in->cod_op)
        {
        case SWAP_DATA:
        {
            int desplazamiento = 0;
            int *BLOCK_SIZE_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int *SWAP_SIZE_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            BLOCK_SIZE = *BLOCK_SIZE_ptr;
            SWAP_SIZE = *SWAP_SIZE_ptr;
            int cantidad_bloques = SWAP_SIZE / BLOCK_SIZE;

            pthread_mutex_lock(&mutex_lista_bloques);

            for (int i = 0; i < cantidad_bloques; i++)
            {
                t_bloque_swap *bloque =
                    crear_bloque_swap(-1, i, NULL);
                list_add(lista_bloques, bloque);
            }

            pthread_mutex_unlock(&mutex_lista_bloques);
            free(BLOCK_SIZE_ptr);
            free(SWAP_SIZE_ptr);
            log_info(mem_logger, "RECIBI DATA SWAP TBLOQ = %d , TSWAP=%d", BLOCK_SIZE, SWAP_SIZE);
            break;
        }
        case SWAPW:
        {
            log_info(mem_logger, "ESCRITURA EN SWAP EXITOSA");
            break;
        }
        case SWAPR:
        {
            t_request *req = buscar_request(FD_SWAP);
            int desplazamiento = 0;
            int *leng_ptr = extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int leng = *leng_ptr;
            free(leng_ptr);
            void *data = extraer_paquete(paquete_in, &desplazamiento, leng);

            pthread_mutex_lock(&req->lock);

            if (req->buffer == NULL)
            {
                req->buffer = malloc(leng);
                memcpy(req->buffer, data, leng);
            }
            else
            {
                free(req->buffer);
                req->buffer = malloc(leng);
                memcpy(req->buffer, data, leng);
            }
            pthread_mutex_unlock(&req->lock);
            free(data);
            sem_post(&req->sem_fin);
            log_info(mem_logger, "postee sem SREAD");
            break;
        }
        case MS_ERROR:
        {
            log_error(mem_logger, "ERROR EN EXRITURA SEAP");
            // TODO ABORT??
            break;
        }
        default:
            log_warning(mem_logger, "Op desconocida de SWAP");
            break;
        }

        eliminar_paquete(paquete_in);
    }

    close(FD_SWAP);
}

void *atender_clientes(void *arg)
{
    t_cliente_args *c_args = (t_cliente_args *)arg;
    int fd_cliente = c_args->fd_cliente;
    op_code tipo_cliente = c_args->tipo;
    log_warning(mem_logger, "soy cod op %d", tipo_cliente);
    free(arg);
    switch (tipo_cliente)
    {
    case CPU:
    {

        manejar_CPU(fd_cliente);
        break;
    }
    case MEMORY_STICK:
    {

        manejar_memory_stick(fd_cliente);
        break;
    }
    case KERNEL_SCHEDULER:
    {
        manejar_kernel_scheduler(fd_cliente);
        break;
    }
    case SWAP:
    {
        manejar_SWAP(fd_cliente);
        break;
    }
    default:
    {
        log_error(mem_logger, "tipo de cliente desconocido %d", tipo_cliente);
        close(fd_cliente);
        return NULL;
    }
    }
    return NULL;
}
void *aceptar_conexiones(void *arg)
{

    int fd_servidor = *(int *)arg;
    free(arg);
    log_info(mem_logger, "Iniciando hilo aceptador con fd: %d", fd_servidor);
    while (EN_FUNCIONAMIENTO)
    {
        log_info(mem_logger, "ACCEPTiNG INVITES");
        if (EN_FUNCIONAMIENTO == false)
        {
            log_info(mem_logger, "Servidor cerrando hilo aceptador");
            return;
        }
        int fd_cliente = accept(fd_server, NULL, NULL);
        log_info(mem_logger, "Cliente detectado con fd: %d", fd_cliente);
        if (fd_cliente < 0)
        {
            if (EN_FUNCIONAMIENTO == false)
            {
                log_info(mem_logger, "Servidor cerrando hilo aceptador");
                return;
            }
            log_error(mem_logger, "Error en accept()");
            return;
        }
        t_paquete *paquete = recibir_paquete(fd_cliente);
        if (!paquete)
        {
            log_error(mem_logger, "Error recibiendo tipo de cliente");
            close(fd_cliente);
            continue;
        }
        t_cliente_args *c_args_aux = malloc(sizeof(t_cliente_args));
        c_args_aux->fd_cliente = fd_cliente;
        c_args_aux->tipo = paquete->cod_op;
        eliminar_paquete(paquete);

        pthread_t hilo_atendedor;
        pthread_create(&hilo_atendedor, NULL, atender_clientes, c_args_aux);
        pthread_detach(hilo_atendedor);
    }
    log_info(mem_logger, "closing TRHEAD Accept");
}

char *devolver_instruccion(int pid, int pc)
{

    t_proceso *proceso = buscar_proceso(lista_procesos_memoria, pid);
    if (!proceso)
    {
        log_error(mem_logger, "PID %d no encontrado", pid);
        return NULL;
    }
    char *pathDelArchivo = armar_path_completo(SCRIPTS_BASEPATH, proceso->path_archivo);
    FILE *f = fopen(pathDelArchivo, "r");
    if (!f)
    {
        log_error(mem_logger, "Error abriendo archivo para PID %d con %s", pid, pathDelArchivo);
        return NULL;
    }

    char *buffer = NULL;
    size_t len = 0;
    int cont_linea = 0;

    while (getline(&buffer, &len, f) != -1)
    {

        if (cont_linea == pc)
        {
            char *instruccion = strdup(buffer);

            instruccion[strcspn(instruccion, "\n")] = '\0'; // esot lo puso gpt para sacr el salto de ln

            log_info(mem_logger, "## PID: %d - Obtener instrucción: %d - %s", pid, pc, instruccion);
            free(buffer);
            fclose(f);
            free(pathDelArchivo);
            return instruccion;
        }

        cont_linea++;
    }

    log_error(mem_logger, "PC %d fuera de rango para PID %d", pc, pid);
    // enviar o envio null
    free(pathDelArchivo);
    free(buffer);
    fclose(f);

    return NULL;
}

t_ms_cliente *buscar_ms(int dir_fisica_global)
{
    for (int i = 0; i < list_size(lista_memory_stick); ++i)
    {
        t_ms_cliente *ms = list_get(lista_memory_stick, i);
        if (dir_fisica_global >= ms->dir_inicio && dir_fisica_global < ms->dir_inicio + ms->tamanio)
            return ms;
    }
    return NULL;
}
void pedir_read(t_ms_cliente *ms, int direccion, int tamanio)
{
    t_paquete *paquete = crear_paquete(MS_READ);
    agregar_a_paquete(paquete, &direccion, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    enviar_paquete(paquete, ms->fd_ms);
    eliminar_paquete(paquete);
}

int min(int a, int b)
{
    return (a < b) ? a : b;
}

void enviar_write(t_ms_cliente *ms, int offset, void *data, int tamanio)
{
    t_paquete *paquete = crear_paquete(MS_WRITE);
    agregar_a_paquete(paquete, &offset, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, data, tamanio);
    enviar_paquete(paquete, ms->fd_ms);
    eliminar_paquete(paquete);
}
void mover_datos(int origen, int destino, int tamanio)
{
    while (tamanio > 0)
    {
        t_ms_cliente *ms_origen = buscar_ms(origen);
        t_ms_cliente *ms_destino = buscar_ms(destino);

        if (ms_origen == NULL || ms_destino == NULL)
        {
            log_error(
                mem_logger,
                "MS inexistente: origen=%d destino=%d",
                origen,
                destino);
            return;
        }

        int dir_origen =
            origen - ms_origen->dir_inicio;

        int dir_destino =
            destino - ms_destino->dir_inicio;

        int espacio_origen =
            ms_origen->tamanio - dir_origen;

        int espacio_destino =
            ms_destino->tamanio - dir_destino;

        int tam_copiar =
            min(
                tamanio,
                min(
                    espacio_origen,
                    espacio_destino));

        if (tam_copiar <= 0)
        {
            log_error(
                mem_logger,
                "tam_copiar inválido=%d, origen=%d destino=%d",
                tam_copiar,
                origen,
                destino);
            return;
        }

        /*
         * Obtener y preparar el request ANTES
         * de enviar MS_READ.
         */
        t_request *req_ms =
            buscar_request(
                ms_origen->ms_puerto);

        if (req_ms == NULL)
        {
            log_error(
                mem_logger,
                "No existe request para puerto %d",
                ms_origen->ms_puerto);
            return;
        }

        pthread_mutex_lock(&req_ms->lock);

        void *nuevo_buffer =
            realloc(
                req_ms->buffer,
                tam_copiar);

        if (nuevo_buffer == NULL)
        {
            pthread_mutex_unlock(
                &req_ms->lock);

            log_error(
                mem_logger,
                "No se pudo reservar buffer de %d bytes",
                tam_copiar);

            return;
        }

        req_ms->buffer = nuevo_buffer;
        req_ms->tamanio_buffer = tam_copiar;

        pthread_mutex_unlock(&req_ms->lock);

        pedir_read(
            ms_origen,
            dir_origen,
            tam_copiar);

        sem_wait(&req_ms->sem_fin);

        void *buffer =
            malloc(tam_copiar);

        if (buffer == NULL)
        {
            log_error(
                mem_logger,
                "No se pudo reservar buffer temporal");
            return;
        }

        pthread_mutex_lock(&req_ms->lock);

        if (
            req_ms->buffer == NULL ||
            req_ms->tamanio_buffer < tam_copiar)
        {
            pthread_mutex_unlock(
                &req_ms->lock);

            log_error(
                mem_logger,
                "Respuesta inválida: buffer=%p reservado=%d solicitado=%d",
                req_ms->buffer,
                req_ms->tamanio_buffer,
                tam_copiar);

            free(buffer);
            return;
        }

        memcpy(
            buffer,
            req_ms->buffer,
            tam_copiar);

        pthread_mutex_unlock(&req_ms->lock);

        enviar_write(
            ms_destino,
            dir_destino,
            buffer,
            tam_copiar);

        free(buffer);

        origen += tam_copiar;
        destino += tam_copiar;
        tamanio -= tam_copiar;
    }
}

void leer(int dir_fisica_global, int tamanio, void *buffer_destino)
{

    while (tamanio > 0)
    {

        t_ms_cliente *ms = buscar_ms(dir_fisica_global);

        int offset = dir_fisica_global - ms->dir_inicio;

        int espacio_en_ms = ms->tamanio - offset;

        int a_leer = min(tamanio, espacio_en_ms);

        // log_info(mem_logger, "pedi MSREAD");

        pedir_read(ms, offset, a_leer);

        t_request *req_ms = buscar_request(ms->ms_puerto);
        sem_wait(&req_ms->sem_fin);
        log_info(mem_logger, "- sem request");

        pthread_mutex_lock(&req_ms->lock);
        memcpy(buffer_destino, req_ms->buffer, a_leer);
        pthread_mutex_unlock(&req_ms->lock);

        // log_info(mem_logger, "llego sempost read request$$");

        // avanzar
        dir_fisica_global += a_leer;
        buffer_destino += a_leer;
        tamanio -= a_leer;
    }
}

void escribir(int dir_fisica_global, int tamanio, void *buffer)
{
    while (tamanio > 0)
    {
        t_ms_cliente *ms = buscar_ms(dir_fisica_global);

        int offset = dir_fisica_global - ms->dir_inicio;

        int espacio_en_ms = ms->tamanio - offset;

        int a_escribir = min(tamanio, espacio_en_ms);

        enviar_write(ms, offset, buffer, a_escribir);

        // avanzar
        dir_fisica_global += a_escribir;
        buffer += a_escribir;
        tamanio -= a_escribir;
    }
}

void registrar_request(t_request *req)
{
    pthread_mutex_lock(&mutex_requests);

    list_add(requests_en_curso, req);

    pthread_mutex_unlock(&mutex_requests);
}
t_request *buscar_request(int id)
{
    pthread_mutex_lock(&mutex_requests);

    for (int i = 0; i < list_size(requests_en_curso); i++)
    {
        t_request *req = list_get(requests_en_curso, i);

        if (req->id == id)
        {
            pthread_mutex_unlock(&mutex_requests);
            return req;
        }
    }

    pthread_mutex_unlock(&mutex_requests);
    return NULL;
}
void eliminar_request(int id)
{
    pthread_mutex_lock(&mutex_requests);

    for (int i = 0; i < list_size(requests_en_curso); i++)
    {
        t_request *req = list_get(requests_en_curso, i);

        if (req->id == id)
        {
            list_remove_and_destroy_element(requests_en_curso, i, free);
            break;
        }
    }

    pthread_mutex_unlock(&mutex_requests);
}

void enviar_swap(int nbloque, int tamanio, void *buffer)
{
    int a = 1;
    t_paquete *paquete = crear_paquete(SWAPW);
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, &nbloque, sizeof(int));
    agregar_a_paquete(paquete, buffer, tamanio);
    enviar_paquete(paquete, FD_SWAP);
    eliminar_paquete(paquete);
}
void leer_swap(int nbloque, int tam, void *buffer)
{
    t_paquete *paquete = crear_paquete(SWAPR);
    agregar_a_paquete(paquete, &nbloque, sizeof(int));
    enviar_paquete(paquete, FD_SWAP);
    eliminar_paquete(paquete);
    log_info(mem_logger, "pedi a swap un bloque %d", nbloque);

    t_request *req_swap = buscar_request(FD_SWAP);
    sem_wait(&req_swap->sem_fin);
    log_info(mem_logger, "pase sem request swap");

    pthread_mutex_lock(&req_swap->lock);
    memcpy(buffer, req_swap->buffer, tam);
    pthread_mutex_unlock(&req_swap->lock);

    log_info(mem_logger, "llego sempost read request swap");
}

void desuspender_proceso()
{
    log_info(mem_logger, "INIT TRHEAD DESPROC");
    while (EN_FUNCIONAMIENTO)
    {
        sem_wait(&sem_desuspender);
        if (EN_FUNCIONAMIENTO == false)
        {
            log_info(mem_logger, "closing TRHEAD DESPROC");
            return;
        }
        int pid = PID_DESUSPENDER;
        // log_info(mem_logger, "DESUSPENDO HILO PROC  %d",pid);
        pthread_mutex_lock(&mutex_lista_procesos_memoria);
        pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
        t_proceso *proc = buscar_proceso(lista_procesos_suspendidos, pid);

        if (!list_remove_element(lista_procesos_suspendidos, proc))
        {
            log_error(mem_logger, "PROCESO NO ESTABA EN LISTA DE SUSPENDIDOS");
            abort();
        }
        list_add(lista_procesos_memoria, proc);
        pthread_mutex_unlock(&mutex_lista_procesos_memoria);
        pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);
        log_info(mem_logger, "DESSUSPENDO seg %d", pid);
        pthread_mutex_lock(&mutex_lista_huecos);
        for (int i = 0; i < list_size(proc->tabla_segmento); i++)
        {
            t_segmento *seg = (t_segmento *)list_get(proc->tabla_segmento, i);
            t_bloque_swap *bloque = buscar_bloque_swap(pid, seg->numero_segmento, lista_bloques, &mutex_lista_bloques);
            desuspender_segmento(seg, bloque->nbloque, pid);
        }
        pthread_mutex_unlock(&mutex_lista_huecos);

        liberar_bloques_swap(pid, lista_bloques, &mutex_lista_bloques);
        t_paquete *paquete = crear_paquete(DESUSPENSION);
        agregar_a_paquete(paquete, &pid, sizeof(int));
        enviar_paquete(paquete, FD_KS);
        log_info(mem_logger, "Termine desuspencion de %d envie paquete de FIN SUSPENCION", pid);
    }
}
t_bloque_swap *ocupar_bloque(int pid, t_segmento *segmento)
{
    int cantidad_necesaria =
        (segmento->tamanio +
         BLOCK_SIZE - 1) /
        BLOCK_SIZE;

    pthread_mutex_lock(
        &mutex_lista_bloques);

    int consecutivos = 0;
    int inicio = -1;

    for (int i = 0; i < list_size(lista_bloques); i++)
    {
        t_bloque_swap *bloque = list_get(lista_bloques, i);

        if (bloque->pid == -1 && bloque->segmento == NULL)
        {
            if (consecutivos == 0)
            {
                inicio = i;
            }

            consecutivos++;

            if (consecutivos == cantidad_necesaria)
            {
                for (int j = inicio; j < inicio + cantidad_necesaria; j++)
                {
                    t_bloque_swap *reservado = list_get(lista_bloques, j);

                    reservado->pid = pid;
                    reservado->segmento = segmento;
                }

                t_bloque_swap *primero = list_get(lista_bloques, inicio);

                pthread_mutex_unlock(&mutex_lista_bloques);

                return primero;
            }
        }
        else
        {
            consecutivos = 0;
            inicio = -1;
        }
    }

    pthread_mutex_unlock(&mutex_lista_bloques);

    log_error(mem_logger, "No hay %d bloques consecutivos para PID %d segmento %d", cantidad_necesaria,
              pid,
              segmento->numero_segmento);

    return NULL;
}
void liberar_bloques_swap(int pid, t_list *lista_bloques, pthread_mutex_t *mutex)
{
    pthread_mutex_lock(mutex);
    for (int i = 0; i < list_size(lista_bloques); ++i)
    {
        t_bloque_swap *bloque = list_get(lista_bloques, i);
        if (bloque->pid == pid)
        {
            bloque->pid = -1;
            bloque->segmento = NULL;
            // list_remove(lista_bloques, i);
            // free(bloque);
            // i--;
        }
    }
    pthread_mutex_unlock(mutex);
}

t_bloque_swap *crear_bloque_swap(int pid, int numero_bloque, t_segmento *segmento)
{
    t_bloque_swap *bloque = malloc(sizeof(t_bloque_swap));
    bloque->nbloque = numero_bloque;
    bloque->segmento = segmento;
    bloque->pid = pid;
    return bloque;
}
t_bloque_swap *buscar_bloque_swap(int pid, int numero_segmento, t_list *lista, pthread_mutex_t *mutex)
{
    t_bloque_swap *primero = NULL;

    pthread_mutex_lock(mutex);

    for (int i = 0; i < list_size(lista); i++)
    {
        t_bloque_swap *bloque = list_get(lista, i);

        if (bloque->pid == pid && bloque->segmento != NULL && bloque->segmento->numero_segmento == numero_segmento)
        {
            if (primero == NULL || bloque->nbloque < primero->nbloque)
            {
                primero = bloque;
            }
        }
    }

    pthread_mutex_unlock(mutex);

    return primero;
}
void desuspender_segmento(t_segmento *seg, int nbloque, int pidc)
{

    t_hueco *hueco = buscar_hueco(seg->tamanio);
    if (!hueco)
    {
        if (hay_espacio_total(seg->tamanio))
        {
            pthread_mutex_unlock(&mutex_lista_huecos);
            avisar_compactacion();
            // pthread_mutex_unlock(&mutex_lista_huecos);
            // realizar_compactacion();
            pthread_mutex_lock(&mutex_compactacion);
            tamanioCompactacion = seg->tamanio;
            pidCompactacion = pidc;
            idSegmentoCompactacion = seg->numero_segmento;
            compactacion_por_suspencion = true;
            nbloqueGlobal = nbloque;
            pthread_mutex_unlock(&mutex_compactacion);
            log_info(mem_logger, "DesSUSPENDO hay compac");
            sem_wait(&sem_desuspender_compactacion);
            log_info(mem_logger, "DesSUSPENDO fin compac");
        }
        else
        {
            int a = pidc;
            log_info(mem_logger, "soy 1437");
            t_paquete *paquete = crear_paquete(ERROR_SEGMENTO);
            agregar_a_paquete(paquete, &a, sizeof(int));
            enviar_paquete(paquete, FD_KS);
            eliminar_paquete(paquete);
            // abort();  TODO
        }
    }
    else
    {
        realloc_segmento(seg, hueco->inicio);
        ajustar_hueco(hueco, seg->tamanio);

        void *buffer =malloc(seg->tamanio);

        if (buffer == NULL)
        {
            log_error(mem_logger,"No se pudo reservar buffer para desuspender");
            return;
        }

        int cantidad_bloques =(seg->tamanio +BLOCK_SIZE - 1) / BLOCK_SIZE;

        for (int i = 0;i < cantidad_bloques;i++)
        {
            void *buffer_bloque =malloc(BLOCK_SIZE);

            if (buffer_bloque == NULL)
            {
                free(buffer);
                return;
            }

            leer_swap(nbloque + i,BLOCK_SIZE,buffer_bloque);

            int offset = i * BLOCK_SIZE;

            int bytes_restantes =seg->tamanio - offset;

            int bytes_utiles =bytes_restantes < BLOCK_SIZE
                            ? bytes_restantes
                            : BLOCK_SIZE;

            memcpy((char *)buffer + offset,buffer_bloque,bytes_utiles);

            free(buffer_bloque);
        }
        log_info(mem_logger, "##Recibi de swap bloque %d de seg %d contenido %s", nbloque, seg->numero_segmento, buffer);
        escribir(seg->base, seg->tamanio, buffer);
        free(buffer);
    }
}

void suspender_proceso(int pid)
{
    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
    t_proceso *proc = buscar_proceso(lista_procesos_memoria, pid);

    if (!list_remove_element(lista_procesos_memoria, proc))
    {
        log_error(mem_logger, "PROCESO %d NO ESTABA EN LISTA DE MEMORIA", pid);
        abort();
    }
    list_add(lista_procesos_suspendidos, proc);
    pthread_mutex_lock(&mutex_lista_bloques);
    for (int i = 0; i < list_size(proc->tabla_segmento); i++)
    {
        t_segmento *seg = (t_segmento *)list_get(proc->tabla_segmento, i);
        t_bloque_swap *bloque = ocupar_bloque(pid, seg);
        if (bloque == NULL)
        {
            log_error(mem_logger, "No se pudo suspender PID %d segmento %d por falta de SWAP",
                      pid, seg->numero_segmento);
            return;
        }
        suspender_segmento(seg, bloque->nbloque);
    }
    pthread_mutex_unlock(&mutex_lista_bloques);
    mergear_huecos();
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);
}
void suspender_segmento(t_segmento *seg, int bloque_inicial)
{
    if (seg == NULL || seg->tamanio <= 0)
    {
        log_error(mem_logger, "Segmento invalido al suspender");
        return;
    }

    void *buffer = malloc(seg->tamanio);
    if (buffer == NULL)
    {
        log_error(
            mem_logger,
            "No se pudo reservar memoria para segmento de %d bytes",
            seg->tamanio);
        return;
    }

    /*
     * Primero copiás el contenido.
     * No marques el espacio como hueco antes de leerlo.
     */
    leer(seg->base, seg->tamanio, buffer);

    int cantidad_bloques =
        (seg->tamanio + BLOCK_SIZE - 1) / BLOCK_SIZE;

    for (int i = 0; i < cantidad_bloques; i++)
    {
        int offset = i * BLOCK_SIZE;

        int bytes_restantes = seg->tamanio - offset;

        int bytes_utiles = bytes_restantes < BLOCK_SIZE
                               ? bytes_restantes
                               : BLOCK_SIZE;

        void *buffer_bloque = calloc(1, BLOCK_SIZE);

        if (buffer_bloque == NULL)
        {
            log_error(mem_logger, "No se pudo crear buffer para SWAP");

            free(buffer);
            return;
        }

        memcpy(buffer_bloque, (char *)buffer + offset, bytes_utiles);

        enviar_swap(bloque_inicial + i, BLOCK_SIZE, buffer_bloque);

        free(buffer_bloque);
    }

    free(buffer);

    /*
     * Recién después de copiar/enviar el contenido deberías liberar
     * el espacio físico.
     */
    pthread_mutex_lock(&mutex_lista_huecos);

    t_hueco *nuevo = crear_hueco(seg->base, seg->tamanio);
    list_add(lista_huecos, nuevo);

    pthread_mutex_unlock(&mutex_lista_huecos);
}
