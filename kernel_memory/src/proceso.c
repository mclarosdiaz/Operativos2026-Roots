#include "proceso.h"

t_proceso *crear_proceso(int pid, char *archivo, int tam)
{
    t_proceso *proc = malloc(sizeof(t_proceso));
    if (!proc)
    {
        log_error(mem_logger, "no ha memoria disponible para crear mallc proc");
        abort();
    }
    proc->PID = pid;

    proc->path_archivo = malloc(tam);
    if (!proc->path_archivo)
    {
        log_error(mem_logger, "no ha memoria disponible para crear mallc procpath");
        abort();
    }
    strcpy(proc->path_archivo, archivo);

    proc->tabla_segmento = list_create();

    proc->registros = crear_registroProceso();

    return proc;
}

t_proceso *buscar_proceso(t_list *lista_proc, int id_proc)
{
    for (int i = 0; i < list_size(lista_proc); i++)
    {
        t_proceso *e = list_get(lista_proc, i);
        if (e->PID == id_proc)
        {
            return e;
        }
    }
    return NULL;
}

void eliminar_proceso(t_proceso* proceso){
    if (!proceso)
    {
        return;
    }
    if(proceso->path_archivo!=NULL) free(proceso->path_archivo);
    if(proceso->registros!=NULL) free(proceso->registros);
    if(proceso->tabla_segmento!=NULL) list_destroy_and_destroy_elements(proceso->tabla_segmento,destroy_segmento);
    free(proceso);
}
bool proceso_esta_memoria(t_list* lista_proc, int id_proc)
{
    for (int i = 0; i < list_size(lista_proc); i++)
    {
        t_proceso *e = list_get(lista_proc, i);
        if (e->PID == id_proc)
        {
            return true;
        }
    }
    return false;
}

t_registrosProcesos *crear_registroProceso()
{
    t_registrosProcesos *regx = malloc(sizeof(t_registrosProcesos));
    if (!regx)
    {
        log_error(mem_logger, "no ha memoria disponible para crear mallc regx");
        abort();
    }
    regx->ax = 0;
    regx->bx = 0;
    regx->cx = 0;
    regx->dx = 0;
    regx->eax = 0;
    regx->ebx = 0;
    regx->ecx = 0;
    regx->edx = 0;
    regx->SI = 0;
    regx->DI = 0;
    regx->pc = 0;
    return regx;
}

void add_segmento_a(t_proceso *proceso, t_segmento *segmento, int numero_segmento)
{
    //int numero_segmento = list_size(proceso->tabla_segmento);
    //t_entrada_segmento *entrada = crear_entrada_segmento(numero_segmento, segmento);
    segmento->numero_segmento = numero_segmento;
    list_add(proceso->tabla_segmento, segmento);
}

void libera_segmento(int pid, int id_seg, t_list *lista_proc)
{
    pthread_mutex_lock(&mutex_lista_huecos);
    t_proceso *p = buscar_proceso(lista_proc, pid);
    log_info(mem_logger,"id de segmento a buscar es %d",id_seg);
    t_segmento *entrada = buscar_segmento(p->tabla_segmento, id_seg);
    if(entrada==NULL)
    {
        log_error(mem_logger,"LA ENTRADA ES NULL");
    }
    else if(entrada->base==NULL)
    {
        log_error(mem_logger,"LA BASE ES NULL");
    }
    else if(entrada->tamanio==NULL)
    {
        log_error(mem_logger,"EL TAM ES NULL");
    }
    // Crear hueco nuevo
    t_hueco *nuevo = crear_hueco(entrada->base, entrada->tamanio);

    list_add(lista_huecos, nuevo);

    // eliminar segmento
    list_remove_element(p->tabla_segmento, entrada);
    free(entrada);
    

    mergear_huecos();
    pthread_mutex_unlock(&mutex_lista_huecos);

}