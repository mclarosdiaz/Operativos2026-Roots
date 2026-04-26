#include "segmento.h"

t_segmento* crear_segmento(int inicio,int tamanio){
    t_segmento* segmento = malloc(sizeof(t_segmento));
    if(!segmento){
        log_error(mem_logger,"no ha memoria disponible para crear mallc t_segmento");
        abort(); 
    }
    segmento->base_global = inicio;
    segmento->tamanio = tamanio;
    segmento->limite = seg->base_global + tamanio;
    return segmento;
}
t_hueco* crear_hueco(int dir_inicio,int tamanio){
    // Crear hueco nuevo
    t_hueco* nuevo = malloc(sizeof(t_hueco));
    if(!nuevo){
        log_error(mem_logger,"no ha memoria disponible para crear mallc t_hueco");
        abort(); 
    }
    nuevo->inicio = dir_inicio;
    nuevo->tamanio = nuevo->segmento->tamanio;
    nuevo->limite = nuevo->inicio + nuevo->tamanio;
    return nuevo;
}
t_entrada_segmento* crear_entrada_segmento(int numero,t_segmento* segmento){
    t_entrada_segmento* e_segmento = malloc(sizeof(t_entrada_segmento));
    if(!e_segmento){
        log_error(mem_logger,"no ha memoria disponible para crear mallc t_entrada_segmento");
        abort(); 
    }
    e_segmento->numero_segmento = numero;
    e_segmento->segmento = segmento;
    return e_segmento;
}
void add_nuevo_hueco(int dir_inicio,int tamanio){
    t_hueco* hueco_nuevo = crear_hueco(dir_inicio,tamanio);
    pthread_mutex_lock(&mutex_lista_huecos);
    list_add(lista_huecos,hueco_nuevo);
    pthread_mutex_unlock(&mutex_lista_huecos);
}
bool criterio_algoritmo(int tamanio_segmento_nuevo, t_hueco* best_hueco, t_hueco* hueco_actual){
    if (strcmp(ALLOCATION_STRATEGY, "BEST")){
        return ( best_hueco->tamanio - tamanio_segmento_nuevo > hueco_actual->tamanio - tamanio_segmento_nuevo);
    }
    else if (strcmp(ALLOCATION_STRATEGY, "WORST")){
        return ( best_hueco->tamanio - tamanio_segmento_nuevo < hueco_actual->tamanio - tamanio_segmento_nuevo);
    }
}
t_hueco* buscar_hueco(int tamanio_segmento_nuevo){
    t_hueco* best_hueco = NULL;
    for (int i = 0; i < list_size(tabla_huecos); ++i)
    {
        t_hueco* hueco_actual = list_get(tabla_huecos, i);
        if (hueco_actual->tamanio < tamanio_segmento_nuevo) continue;

        if (!best_hueco || criterio_algoritmo(tamanio_segmento_nuevo,best_hueco,hueco_actual)) //esto es funcion criterio
        {
            best_hueco = hueco_actual;
        }
    }
    return best_hueco;
}
void libera_segmento(int pid, int id_seg) {
    t_proceso* p = buscar_proceso(pid);

    t_entrada_segmento* entrada = buscar_segmento(p->tabla, id_seg);

    // Crear hueco nuevo
    t_hueco* nuevo = crear_hueco(entrada->segmento->base_global,entrada->segmento->tamanio);

    pthread_mutex_lock(&mutex_lista_huecos)
    list_add(lista_huecos, nuevo);
    pthread_mutex_unlock(&mutex_lista_huecos)

    // eliminar segmento
    list_remove_element(p->tabla_segmento, entrada);
    free(entrada->segmento);
    free(entrada);

    mergear_huecos();
}
t_entrada_segmento* buscar_segmento(t_lista* tabla_proc, int id_seg){
    for (int i = 0; i <list_size(tabla_proc); i++)
    {
        t_entrada_segmento* e = list_get(tabla_proc,i);
        if(e->numero_segmento == id_seg){
            return e;
        }
    }
    return NULL;
}