#include "bloques.h"


t_bloque_swap* crear_bloque_swap(int pid, int numero_bloque, t_segmento* segmento){
    t_bloque_swap* bloque = malloc(sizeof(t_bloque_swap));
    bloque->numero_bloque = numero_bloque;
    bloque->segmento = segmento;
    bloque->pid = pid;
    return bloque;
}

void liberar_bloques_swap(int pid,t_list* lista_bloques){
    mutex_lock(&mutex_lista_bloques);
    for (int i = 0; i < list_size(lista_bloques); ++i)
    {
        t_bloque_swap* bloque = list_get(lista_bloques,i);
        if(bloque->pid == pid){
            list_remove(lista_bloques,bloque);
            free(bloque);
            i--;
        }
    }
    for (int i = 0; i < list_size(lista_bloques); ++i)
    {
        t_bloque_swap* bloque = list_get(lista_bloques,i);
        bloque->numero_bloque = i;
    }
    mutex_unlock(&mutex_lista_bloques);
}