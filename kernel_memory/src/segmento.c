#include "segmento.h"
#include <commons/collections/list.h>
#include <pthread.h>
#include <stdlib.h>

t_segmento* crear_segmento(int inicio,int tamanio){
    t_segmento* segmento = malloc(sizeof(t_segmento));
    if(!segmento){
        log_error(mem_logger,"no ha memoria disponible para crear mallc t_segmento");
        abort(); 
    }
    segmento->base = inicio;
    segmento->tamanio = tamanio;
    segmento->limite = segmento->base + tamanio;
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
    nuevo->tamanio =tamanio;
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
    abort();
    return false;
}
t_hueco* buscar_hueco(int tamanio_segmento_nuevo){
    t_hueco* best_hueco = NULL;
    for (int i = 0; i < list_size(lista_huecos); ++i)
    {
        t_hueco* hueco_actual = list_get(lista_huecos, i);
        if (hueco_actual->tamanio < tamanio_segmento_nuevo) continue;

        if (!best_hueco || criterio_algoritmo(tamanio_segmento_nuevo,best_hueco,hueco_actual)) //esto es funcion criterio
        {
            best_hueco = hueco_actual;
        }
    }
    return best_hueco;
}

t_entrada_segmento* buscar_segmento(t_list* tabla_proc, int id_seg){
    for (int i = 0; i <list_size(tabla_proc); i++)
    {
        t_entrada_segmento* e = list_get(tabla_proc,i);
        if(e->numero_segmento == id_seg){
            return e;
        }
    }
    return NULL;
}

void ajustar_hueco(t_hueco* hueco, int tamanio){
    hueco->inicio += tamanio;
    hueco->tamanio -= tamanio;
    hueco->limite = hueco->inicio + hueco->tamanio;
    if (hueco->tamanio == 0)
    {
        pthread_mutex_lock(&mutex_lista_huecos);
        list_remove_element(lista_huecos, hueco);
        pthread_mutex_unlock(&mutex_lista_huecos);
        free(hueco);
    }
}

bool menor_inicio(void* a, void* b) {
    return ((t_hueco*)a)->inicio < ((t_hueco*)b)->inicio;
}

void ordenar_lista_huecos(t_list* lista_huecos) {
    // Esta función modifica la lista original in-place
    pthread_mutex_lock(&mutex_lista_huecos);
    if (lista_huecos==NULL)
    {
        log_warning(mem_logger,"ESTOY VACIA LA LISTA DE HUECOS");
    }
    list_sort(lista_huecos, menor_inicio);
    pthread_mutex_unlock(&mutex_lista_huecos);
}

void mergear_huecos(){
    ordenar_lista_huecos(lista_huecos);
    pthread_mutex_lock(&mutex_lista_huecos);
    for (int i = 0; i < list_size(lista_huecos)-1; i++)
    {
        t_hueco* h1 = list_get(lista_huecos, i);
        t_hueco* h2 = list_get(lista_huecos, i+1);

        if (h1->limite == h2->inicio)
        {
            h1->tamanio += h2->tamanio;
            h1->limite = h2->limite; // ?*
            list_remove_element(lista_huecos,h2);
            free(h2);
            i--;
        }
    }
    pthread_mutex_unlock(&mutex_lista_huecos);
}

