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

pthread_mutex_t mutex_memoria_total;
int MEMORIA_TOTAL;
int FD_KS;
int FD_SWAP;
void *buffer_lectura;

int tamanioCompactacion;
int pidCompactacion;
int idSegmentoCompactacion;

t_list *requests_en_curso;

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

    log_info(mem_logger, "CPU conectada fd=%d", fd_cpu);

    while (1)
    {
        t_paquete *paquete_in = recibir_paquete(fd_cpu);

        if (!paquete_in)
        {
            log_info(mem_logger, "CPU desconectada fd=%d", fd_cpu);
            break;
        }

        switch (paquete_in->cod_op)
        {
        case CONTEXTO:
        {
            int des = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &des, sizeof(int));
            log_info(mem_logger, "listsize{%d}", list_size(lista_procesos_memoria));
            // hay un error aca

            t_proceso *proceso = buscar_proceso(lista_procesos_memoria, pid);
            if (proceso == NULL)
            {
                log_warning(mem_logger, "Proceso no encontrado");
            }
            log_info(mem_logger, "Proceso{pid:%d, path:%s}", proceso->PID, proceso->path_archivo);

            log_info(mem_logger, "Enviando contexto de pid %d a  CPU", pid);

            t_paquete *paquete = crear_paquete(CONTEXTO);
            agregar_a_paquete(paquete, proceso->registros, sizeof(t_registrosProcesos));

            enviar_paquete(paquete, fd_cpu);
            eliminar_paquete(paquete);
            break;
        }
        case INSTRUCCION:
        {
            int des = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &des, sizeof(int));
            int pc = *(int *)extraer_paquete(paquete_in, &des, sizeof(int));
            char *aux_buff = devolver_instruccion(pid, pc);
            usleep(INSTRUCTION_DELAY);

            t_paquete *paquete = crear_paquete(INSTRUCCION);
            int longtud = strlen(aux_buff) + 1;
            agregar_a_paquete(paquete, &longtud, sizeof(int));
            agregar_a_paquete(paquete, aux_buff, longtud);

            enviar_paquete(paquete, fd_cpu);
            eliminar_paquete(paquete);
            log_info(mem_logger, "Enviando instruccion de pid %d a  CPU", pid);
            break;
        }
        case ACTUALIZAR_CONTEXTO:
        {
            int des = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &des, sizeof(int));
            t_registrosProcesos *regx = (t_registrosProcesos *)extraer_paquete(paquete_in, &des, sizeof(t_registrosProcesos));
            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            t_proceso *proc = buscar_proceso(lista_procesos_memoria, pid);
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);
            free(proc->registros);
            proc->registros = regx;
            break;
        }
        case TABLA_SEGMENTOS:
        {
            int des = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &des, sizeof(int));

            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            t_proceso *proc = buscar_proceso(lista_procesos_memoria, pid);
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);

            if (!proc)
            {
                log_error(mem_logger, "ERROR PROC NO ENCONTRADO");
                abort();
            }
            int cantidad_segmentos = list_size(proc->tabla_segmento);
            log_info(mem_logger, "cantidad de segmentos a mandar es %d", cantidad_segmentos);
            t_segmento *ts_s = malloc(sizeof(t_segmento) * cantidad_segmentos);
            log_warning(mem_logger, "empaquetando segmentos de %d", pid);
            for (int i = 0; i < cantidad_segmentos; i++)
            {
                t_segmento *seg = list_get(proc->tabla_segmento, i);
                if (seg == NULL)
                {
                    log_error(mem_logger, "seg  es NULL en i=%d", i);
                    abort();
                }
                ts_s[i] = *seg;
            }
            t_paquete *paquete = crear_paquete(TABLA_SEGMENTOS);
            agregar_a_paquete(paquete, &cantidad_segmentos, sizeof(int));
            agregar_a_paquete(paquete, ts_s, sizeof(t_segmento) * cantidad_segmentos);
            enviar_paquete(paquete, fd_cpu);
            eliminar_paquete(paquete);
            log_info(mem_logger, "Enviando tabla segmento de pid %d a  CPU", pid);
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

    log_info(mem_logger, "MS conectada fd=%d", fd_ms);

    while (1)
    {

        t_paquete *paquete_in = recibir_paquete(fd_ms);

        if (!paquete_in)
        {
            log_info(mem_logger, "MS desconectada fd=%d", fd_ms);
            break;
        }

        switch (paquete_in->cod_op)
        {
        case MEMORY_STICK_DATA:
        {
            log_info(mem_logger, "DATA INICIAL MS RECIBIDA");
            int desplazamiento = 0;
            int tam_mem = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int puerto_ms = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));

            ms->ms_puerto = puerto_ms;
            log_info(mem_logger, "puerto : %d", puerto_ms);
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
            log_info(mem_logger, "llego un MSREAD");

            t_request *req = buscar_request(ms->ms_puerto);
            int desplazamiento = 0;
            int leng = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            void *data = extraer_paquete(paquete_in, &desplazamiento, leng);
            
            log_info(mem_logger, "llego del MSREAD %s", data);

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
            sem_post(&req->sem_fin);
            log_info(mem_logger, "postee sem READ");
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
    log_info(mem_logger, "%s", mostrar_lista("Huecos Pre comp: ", lista_huecos, mostrar_hueco));

    // 2) ESPERAR OK DEL KS ???
    // case COMPACTACION_OK: {sem_post(&sem_compactacion);break;} //en el atender del KS
    // sem_wait(&sem_compactacion);

    // 3) LOCKS
    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_huecos);
    pthread_mutex_lock(&mutex_lista_ms);

    // lista de todos los segmentos de todos los procesos
    t_list *lista_todos_segmentos = list_create();

    for (int i = 0; i < list_size(lista_procesos_memoria); i++)
    {
        t_proceso *proc = list_get(lista_procesos_memoria, i);

        if (!proc)
            continue;

        for (int j = 0; j < list_size(proc->tabla_segmento); j++)
        {
            t_segmento *entrada_seg = list_get(proc->tabla_segmento, j);

            if (!entrada_seg)
                continue;

            list_add(lista_todos_segmentos, entrada_seg);
        }
    }

    // ORDENAR LISTA POR BASE
    list_sort(lista_todos_segmentos, ordenar_por_base);

    // COMPACTAR

    int proxima_base_libre = 0;

    for (int i = 0; i < list_size(lista_todos_segmentos); i++)
    {
        t_segmento *seg = list_get(lista_todos_segmentos, i);

        if (!seg)
            continue;

        // SI YA ESTA BIEN UBICADO
        if (seg->base == proxima_base_libre)
        {
            proxima_base_libre += seg->tamanio;
            continue;
        }
        // sino mover

        mover_datos(seg->base, proxima_base_libre, seg->tamanio);

        seg->base = proxima_base_libre;

        seg->limite = seg->base + seg->tamanio - 1;

        proxima_base_libre += seg->tamanio;
    }

    // RECONSTRUIR HUECOS

    list_clean_and_destroy_elements(lista_huecos, free);

    int espacio_libre = MEMORIA_TOTAL - proxima_base_libre;

    if (espacio_libre > 0)
    {
        add_nuevo_hueco(proxima_base_libre, espacio_libre);
    }

    usleep(COMPACTION_DELAY);
    // 9) UNLOCKS
    pthread_mutex_unlock(&mutex_lista_ms);
    pthread_mutex_unlock(&mutex_lista_huecos);
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    //--------------------------------------------------------
    // 10) AVISAR FIN ???
    //--------------------------------------------------------
    t_paquete *fin = crear_paquete(FIN_COMPACTACION);
    int a = 1;
    agregar_a_paquete(fin,&a,sizeof(int));
    enviar_paquete(fin, FD_KS);
    eliminar_paquete(fin);
    log_info(mem_logger, "## Listas de control");
    log_info(mem_logger, "%s", mostrar_lista("Huecos: ", lista_huecos, mostrar_hueco));
    // log_info(mem_logger,"%s", mostrar_lista("Segmentos: ",lista_todos_segmentos,mostrar_segmento));
    log_info(mem_logger, "%s", mostrar_lista("Procesos en memoria: ", lista_procesos_memoria, mostrar_proceso));
    log_info(mem_logger, "## Fin de compactacion");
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
    log_info(mem_logger, "KS conectada fd=%d", FD_KS);

    while (1)
    {
        t_paquete *paquete_in = recibir_paquete(FD_KS);

        if (!paquete_in)
        {
            log_info(mem_logger, "KS desconectada fd=%d", FD_KS);
            break;
        }

        switch (paquete_in->cod_op)
        {
        case NUEVO:
        {
            log_warning(mem_logger, "ME LLEGO NUEVO PROCESO");
            int desplazamiento = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int leng = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int)); // ya viene con +1
            char *proc_path = (char *)extraer_paquete(paquete_in, &desplazamiento, leng);
            log_warning(mem_logger, "El path del proc es %s", proc_path);
            t_proceso *proc = crear_proceso(pid, proc_path, leng); // if (!proc){/**/} // adentro crear proceso

            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            list_add(lista_procesos_memoria, proc);
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);

            free(proc_path);
            break;
        }
        case SUSPENSION:
        {
            int desplazamiento = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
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
            int pid = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            log_warning(mem_logger, "INICIO desSUSPENDO PROCESO %d", pid);

            desuspender_proceso(pid);

            t_paquete *paquete = crear_paquete(DESUSPENSION);
            agregar_a_paquete(paquete, &pid, sizeof(int));
            enviar_paquete(paquete, fd_ks);
            log_info(mem_logger, "envie paquete de desSUSPENDO");
            break;
        }
        case STDOUT_MEM:
        {
            int desplazamiento = 0;
            int tamanio = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int dir_fisica_global = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int pid = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            log_info(mem_logger, "##Leyendo tam: %d desde %d del proceso %d", tamanio, dir_fisica_global, pid);

            char *datos = malloc(tamanio);
            leer(dir_fisica_global, tamanio, datos);

            log_info(mem_logger, "##Datos Leidos: %s  ", datos);

            t_paquete *paquete = crear_paquete(STDOUT_MEM);
            agregar_a_paquete(paquete, &pid, sizeof(int));
            agregar_a_paquete(paquete, &tamanio, sizeof(int));
            // agregar_a_paquete(paquete,&dir_fisica_global, sizeof(int));
            agregar_a_paquete(paquete, datos, tamanio);
            enviar_paquete(paquete, fd_ks);
            log_info(mem_logger, "envie paquete de STDOUT_MEM");
            eliminar_paquete(paquete);
            break;
        }
        case STDIN_MEM:
        {
            int desplazamiento = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int dir_fisica_global = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int tamanio = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            void *datos = extraer_paquete(paquete_in, &desplazamiento, tamanio);

            log_info(mem_logger, "##Enviando datos desde %d hasta %d, proceso %d", dir_fisica_global, dir_fisica_global + tamanio, pid);

            escribir(dir_fisica_global, tamanio, datos);

            log_info(mem_logger, "##Datos Guardados: %s para pid %d", datos, pid);
            break;
        }
        case MEM_FREE:
        {
            int des = 0;
            int idSegemento = *(int *)extraer_paquete(paquete_in, &des, sizeof(int));
            int pid = *(int *)extraer_paquete(paquete_in, &des, sizeof(int));
            log_warning(mem_logger, "EL PID QUE ME LLEGO EN EL PAQUETE ES %d", pid);
            libera_segmento(pid, idSegemento, lista_procesos_memoria);
            break;
        }
        case FINALIZAR_PROCESO: // TERMINAR CASE
        {
            int des = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &des, sizeof(int));
            pthread_mutex_lock(&mutex_lista_procesos_memoria);
            t_proceso *proc = buscar_proceso(lista_procesos_memoria, pid);
            if (!proc)
            {
                log_error(mem_logger, "ERROR PROC %d NO ENCONTRADO",pid);
                abort();
            }
            for (int i = 0; i < list_size(proc->tabla_segmento); i++)
            {
                int id_seg = ((t_segmento *)list_get(proc->tabla_segmento, i))->numero_segmento;
                libera_segmento(pid, id_seg, lista_procesos_memoria);
            }
            pthread_mutex_unlock(&mutex_lista_procesos_memoria);

            log_info(mem_logger, "##finalizo proceso %d", pid);
            break;
        }
        case MEM_DISPONIBLE:
        {
            int desplazamiento = 0;
            int pid = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            log_info(mem_logger, "##Recibi MEMORIA DISPONIBLE");

            int result = hay_espacio_para_unswap(pid) ? 0 : 1;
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
            int idSegmento = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int tamanio = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            int pid = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));

            pthread_mutex_lock(&mutex_compactacion);
            tamanioCompactacion = tamanio;
            pidCompactacion = pid;
            idSegmentoCompactacion = idSegmento;
            pthread_mutex_unlock(&mutex_compactacion);
            // mutex hueco ?
            pthread_mutex_lock(&mutex_lista_huecos);
            t_hueco *hueco = buscar_hueco(tamanio);
            pthread_mutex_unlock(&mutex_lista_huecos);

            log_warning(mem_logger, "ME LLEGO NUEVO Segmento para p:%d", pid);

            if (!hueco)
            {
                if (hay_espacio_total(tamanio))
                {
                    // pthread_mutex_unlock(&mutex_lista_huecos);
                    // realizar_compactacion();
                    avisar_compactacion();

                    break;
                }
                else
                {
                    int a = 1;
                    t_paquete *paquete = crear_paquete(ERROR_SEGMENTO);
                    agregar_a_paquete(paquete, &a, sizeof(int));
                    enviar_paquete(paquete, fd_ks);
                    eliminar_paquete(paquete);
                    break;
                }
            }
            else
            {
                log_info(mem_logger, "Hueco elegido %s", mostrar_hueco(hueco));
                t_segmento *segmento = crear_segmento(hueco->inicio, tamanio);

                pthread_mutex_lock(&mutex_lista_huecos);
                ajustar_hueco(hueco, tamanio);
                pthread_mutex_unlock(&mutex_lista_huecos);
                log_warning(mem_logger, "proceso a buscar es %d ", pid);
                t_proceso *p = buscar_proceso(lista_procesos_memoria, pid);
                if (p == NULL)
                {
                    log_error(mem_logger, "P ES NULL EN 682");
                }
                add_segmento_a(p, segmento, idSegmento);

                break;
            }
        }
        case INICIAR_COMPACTACION:
        {
            log_info(mem_logger, "##Recibi INICIAR_COMPACTACION");
            pthread_mutex_lock(&mutex_compactacion);
            
            realizar_compactacion();
            
            log_warning(mem_logger, "Segunda asignacion Segmento para p:%d", pidCompactacion);
            log_info(mem_logger, "%s", mostrar_lista("Huecos: ", lista_huecos, mostrar_hueco));
            
            pthread_mutex_lock(&mutex_lista_huecos);
            t_hueco *hueco = buscar_hueco(tamanioCompactacion);
            pthread_mutex_unlock(&mutex_lista_huecos);


            if (!hueco)
            {
                pthread_mutex_unlock(&mutex_compactacion);
                t_paquete *paquete = crear_paquete(ERROR_SEGMENTO);
                int a = 1;
                agregar_a_paquete(paquete, &a, sizeof(int));
                enviar_paquete(paquete, fd_ks);
                eliminar_paquete(paquete);
                break;
            }

            log_info(mem_logger, "Hueco elegido %s", mostrar_hueco(hueco));
            t_segmento *segmento = crear_segmento(hueco->inicio, tamanioCompactacion);

            pthread_mutex_lock(&mutex_lista_huecos);
            ajustar_hueco(hueco, tamanioCompactacion);
            pthread_mutex_unlock(&mutex_lista_huecos);

            log_warning(mem_logger, "proceso a buscar es %d ", pidCompactacion);
            // if (compactacion_por_suspencion && pidCompactacion == -1){
            //     log_info(mem_logger, "Hueco elegido %s", mostrar_hueco(hueco));
            //     realloc_segmento(segmento, hueco->inicio);
                
            //     pthread_mutex_lock(&mutex_lista_huecos);
            //     ajustar_hueco(hueco, segmento->tamanio);
            //     pthread_mutex_unlock(&mutex_lista_huecos);
            // }
            // else 
            if(compactacion_por_suspencion == false && pidCompactacion != -1){
                t_proceso *p = buscar_proceso(lista_procesos_memoria, pidCompactacion);
                if (p == NULL)
                {
                    log_error(mem_logger, "P ES NULL EN 682");
                }
                add_segmento_a(p, segmento, idSegmentoCompactacion);
            }
            else{
                log_error(mem_logger, "compactacion_por_suspencion es false y pidCompactacion es -1");
                abort();
            }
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
    while (1)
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
            BLOCK_SIZE = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
            SWAP_SIZE = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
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
            int leng = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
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
    while (1)
    {
        int fd_cliente = accept(fd_servidor, NULL, NULL);
        log_info(mem_logger, "Cliente detectado con fd: %d", fd_cliente);
        if (fd_cliente == -1)
        {
            log_error(mem_logger, "Error en accept()");
            continue;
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
}

char *devolver_instruccion(int pid, int pc)
{

    t_proceso *proceso = buscar_proceso(lista_procesos_memoria, pid);
    if (!proceso)
    {
        log_error(mem_logger, "PID %d no encontrado", pid);
        return NULL;
    }
    char *pathDelArchivo = armar_path_completo("/home/utnso/tp-2026-1c-Roots/pruebas", proceso->path_archivo);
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

            free(buffer);
            fclose(f);

            log_info(mem_logger, "## PID: %d - Obtener instrucción: %d - %s", pid, pc, instruccion);

            return instruccion;
        }

        cont_linea++;
    }

    log_error(mem_logger, "PC %d fuera de rango para PID %d", pc, pid);
    // enviar o envio null

    free(buffer);
    fclose(f);

    return NULL;
}

t_ms_cliente *buscar_ms(int dir_fisica_global)
{
    for (int i = 0; i < list_size(lista_memory_stick); ++i)
    {
        t_ms_cliente *ms = list_get(lista_memory_stick, i);
        if (dir_fisica_global >= ms->dir_inicio &&
            dir_fisica_global < ms->dir_inicio + ms->tamanio)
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

        int dir_origen = origen - ms_origen->dir_inicio;
        int dir_destino = destino - ms_destino->dir_inicio;

        int espacio_origen = ms_origen->tamanio - dir_origen;
        int espacio_destino = ms_destino->tamanio - dir_destino;

        int tam_copiar = min(tamanio, min(espacio_origen, espacio_destino));

        log_info(mem_logger, "pedi MSREAD en la movida de datos");

        pedir_read(ms_origen, dir_origen, tam_copiar);

        void *buffer = malloc(tam_copiar);
        t_request *req_ms = buscar_request(ms_origen->ms_puerto);
        sem_wait(&req_ms->sem_fin);
        log_info(mem_logger, "pase sem request");

        pthread_mutex_lock(&req_ms->lock);
        memcpy(buffer, req_ms->buffer, tam_copiar);
        pthread_mutex_unlock(&req_ms->lock);

        log_info(mem_logger, "llego sempost read request$$");

        enviar_write(ms_destino, dir_destino, buffer, tam_copiar);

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

        log_info(mem_logger, "pedi MSREAD");

        pedir_read(ms, offset, a_leer);

        t_request *req_ms = buscar_request(ms->ms_puerto);
        sem_wait(&req_ms->sem_fin);
        log_info(mem_logger, "pase sem request");

        pthread_mutex_lock(&req_ms->lock);
        memcpy(buffer_destino, req_ms->buffer, a_leer);
        pthread_mutex_unlock(&req_ms->lock);

        log_info(mem_logger, "llego sempost read request$$");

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

void enviar_swap(int nbloque,int tamanio, void *buffer)
{
    int a = 1;
    t_paquete *paquete = crear_paquete(SWAPW);
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, &nbloque, sizeof(int));
    agregar_a_paquete(paquete, buffer, tamanio);
    enviar_paquete(paquete, FD_SWAP);
    eliminar_paquete(paquete);
}
void leer_swap(int nbloque, void *buffer)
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
    memcpy(buffer, req_swap->buffer, BLOCK_SIZE);
    pthread_mutex_unlock(&req_swap->lock);

    log_info(mem_logger, "llego sempost read request swap");
}

void desuspender_proceso(int pid)
{
    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
    t_proceso *proc = buscar_proceso(lista_procesos_suspendidos, pid);

    if (!list_remove_element(lista_procesos_suspendidos, proc))
        log_error(mem_logger, "PROCESO NO ESTABA EN LISTA DE SUSPENDIDOS");
    list_add(lista_procesos_memoria, proc);

    for (int i = 0; i < list_size(proc->tabla_segmento); i++)
    {
        t_segmento *seg = (t_segmento *)list_get(proc->tabla_segmento, i);
        t_bloque_swap *bloque = buscar_bloque_swap(pid, seg->numero_segmento, lista_bloques, mutex_lista_bloques);
        desuspender_segmento(seg, bloque->nbloque);
    }
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);

    liberar_bloques_swap(pid, lista_bloques);
}

t_bloque_swap *crear_bloque_swap(int pid, int numero_bloque, t_segmento *segmento)
{
    t_bloque_swap *bloque = malloc(sizeof(t_bloque_swap));
    bloque->nbloque = numero_bloque;
    bloque->segmento = segmento;
    bloque->pid = pid;
    return bloque;
}
t_bloque_swap *buscar_bloque_swap(int pid, int numero_segmento, t_list *lista_bloques, pthread_mutex_t mutex)
{
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < list_size(lista_bloques); i++)
    {
        t_bloque_swap *x = list_get(lista_bloques, i);
        if (x->pid == pid && x->segmento->numero_segmento == numero_segmento)
        {
            pthread_mutex_unlock(&mutex);
            return x;
        }
    }
    pthread_mutex_unlock(&mutex);
    return NULL;
}

void desuspender_segmento(t_segmento *seg, int nbloque)
{
    pthread_mutex_lock(&mutex_lista_huecos);
    t_hueco *hueco = buscar_hueco(seg->tamanio);
    pthread_mutex_unlock(&mutex_lista_huecos);

    if (!hueco)
    {
        if (hay_espacio_total(seg->tamanio))
        {
            avisar_compactacion();
            // pthread_mutex_unlock(&mutex_lista_huecos);
            // realizar_compactacion();
            // pthread_mutex_lock(&mutex_compactacion);
            // tamanioCompactacion = seg->tamanio;
            // pidCompactacion = -1;
            // idSegmentoCompactacion = seg->numero_segmento;
            // compactacion_por_suspencion = true;
            // realizar_compactacion_v2();
            // pthread_mutex_unlock(&mutex_compactacion);
        }
        else
        {
            int a = 1;
            t_paquete *paquete = crear_paquete(ERROR_SEGMENTO);
            agregar_a_paquete(paquete, &a, sizeof(int));
            enviar_paquete(paquete, FD_KS);
            eliminar_paquete(paquete);
            // abort();  TODO
        }
    }
    t_paquete *paquete = recibir_paquete(FD_KS);
    
    if (!paquete || paquete->cod_op != INICIAR_COMPACTACION)
    {
        log_error(mem_logger, "Error recibiendo INICIAR_COMPACTACION en suspencion");
        eliminar_paquete(paquete);
        abort();
    }
    
    void *buffer = malloc(seg->tamanio);
    leer_swap(nbloque, buffer);
    log_info(mem_logger, "##Recibi de swap bloque %d de seg %d contenido %s", nbloque, seg->numero_segmento,buffer);
    escribir(seg->base, seg->tamanio, buffer);
    free(buffer);
           
}

void suspender_proceso(int pid)
{
    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
    t_proceso *proc = buscar_proceso(lista_procesos_memoria, pid);

    if (!list_remove_element(lista_procesos_memoria, proc))
    {
        log_error(mem_logger, "PROCESO %d NO ESTABA EN LISTA DE MEMORIA",pid);
        abort();
    }
    list_add(lista_procesos_suspendidos, proc);

    for (int i = 0; i < list_size(proc->tabla_segmento); i++)
    {
        t_segmento *seg = (t_segmento *)list_get(proc->tabla_segmento, i);
        t_bloque_swap *bloque = crear_bloque_swap(pid, list_size(lista_bloques), seg);
        suspender_segmento(seg, bloque->nbloque);
        list_add(lista_bloques, bloque);
    }
    mergear_huecos();
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);
}
void suspender_segmento(t_segmento *seg,int nbloque)
{
    pthread_mutex_lock(&mutex_lista_huecos);
    t_hueco *nuevo = crear_hueco(seg->base, seg->tamanio);
    list_add(lista_huecos, nuevo);
    pthread_mutex_unlock(&mutex_lista_huecos);
    void *buffer = malloc(seg->tamanio);
    leer(seg->base, seg->tamanio, buffer);
    // TODO hay que dividir en bloques ???????
    /* if (seg->tamanio > BLOCK_SIZE){
        for(int i = 0;i<ceil(seg->tamanio/BLOCK_SIZE);++i){
            enviar_swap(BLOCK_SIZE, buffer);
            buffer+=BLOCK_SIZE
        }
        free(buffer);
    }
    */
    log_info(mem_logger, "##Enviando a swap bloque %d de tam %d contenido %s", nbloque, seg->tamanio,buffer);
    enviar_swap(nbloque,seg->tamanio, buffer);
    free(buffer);
}
void liberar_bloques_swap(int pid, t_list *lista_bloques)
{
    pthread_mutex_lock(&mutex_lista_bloques);
    for (int i = 0; i < list_size(lista_bloques); ++i)
    {
        t_bloque_swap *bloque = list_get(lista_bloques, i);
        if (bloque->pid == pid)
        {
            list_remove(lista_bloques, i);
            free(bloque);
            i--;
        }
    }
    // for (int i = 0; i < list_size(lista_bloques); ++i)
    // {
    //     //TODO()
    //     //hay que modificar el swap?
    //     //t_bloque_swap* bloque = list_get(lista_bloques,i);
    //     //bloque->numero_bloque = i;
    // }
    pthread_mutex_unlock(&mutex_lista_bloques);
}
void realizar_compactacion_v2()
{

    log_info(mem_logger, "## Inicio de compactacion");
    log_info(mem_logger, "%s", mostrar_lista("Huecos Pre comp: ", lista_huecos, mostrar_hueco));
    avisar_compactacion();
    // 2) ESPERAR OK DEL KS ???
    // case COMPACTACION_OK: {sem_post(&sem_compactacion);break;} //en el atender del KS
    // sem_wait(&sem_compactacion);

    // 3) LOCKS
    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_huecos);
    pthread_mutex_lock(&mutex_lista_ms);

    // lista de todos los segmentos de todos los procesos
    t_list *lista_todos_segmentos = list_create();

    for (int i = 0; i < list_size(lista_procesos_memoria); i++)
    {
        t_proceso *proc = list_get(lista_procesos_memoria, i);

        if (!proc)
            continue;

        for (int j = 0; j < list_size(proc->tabla_segmento); j++)
        {
            t_segmento *entrada_seg = list_get(proc->tabla_segmento, j);

            if (!entrada_seg)
                continue;

            list_add(lista_todos_segmentos, entrada_seg);
        }
    }

    // ORDENAR LISTA POR BASE
    list_sort(lista_todos_segmentos, ordenar_por_base);

    // COMPACTAR

    int proxima_base_libre = 0;

    for (int i = 0; i < list_size(lista_todos_segmentos); i++)
    {
        t_segmento *seg = list_get(lista_todos_segmentos, i);

        if (!seg)
            continue;

        // SI YA ESTA BIEN UBICADO
        if (seg->base == proxima_base_libre)
        {
            proxima_base_libre += seg->tamanio;
            continue;
        }
        // sino mover

        mover_datos(seg->base, proxima_base_libre, seg->tamanio);

        seg->base = proxima_base_libre;

        seg->limite = seg->base + seg->tamanio - 1;

        proxima_base_libre += seg->tamanio;
    }

    // RECONSTRUIR HUECOS

    list_clean_and_destroy_elements(lista_huecos, free);

    int espacio_libre = MEMORIA_TOTAL - proxima_base_libre;

    if (espacio_libre > 0)
    {
        add_nuevo_hueco(proxima_base_libre, espacio_libre);
    }

    usleep(COMPACTION_DELAY);
    // 9) UNLOCKS
    pthread_mutex_unlock(&mutex_lista_ms);
    pthread_mutex_unlock(&mutex_lista_huecos);
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    //--------------------------------------------------------
    // 10) AVISAR FIN ???
    //--------------------------------------------------------
    t_paquete *fin = crear_paquete(FIN_COMPACTACION);
    int a = 1;
    agregar_a_paquete(fin,&a,sizeof(int));
    enviar_paquete(fin, FD_KS);
    eliminar_paquete(fin);
    log_info(mem_logger, "## Listas de control");
    log_info(mem_logger, "%s", mostrar_lista("Huecos: ", lista_huecos, mostrar_hueco));
    // log_info(mem_logger,"%s", mostrar_lista("Segmentos: ",lista_todos_segmentos,mostrar_segmento));
    log_info(mem_logger, "%s", mostrar_lista("Procesos en memoria: ", lista_procesos_memoria, mostrar_proceso));
    log_info(mem_logger, "## Fin de compactacion");
    list_destroy(lista_todos_segmentos);
}