#include "bloques.h"


t_bloque_swap* crear_bloque_swap(int pid, int numero_bloque, t_segmento* segmento){
    t_bloque_swap* bloque = malloc(sizeof(t_bloque_swap));
    bloque->numero_bloque = numero_bloque;
    bloque->segmento = segmento;
    bloque->pid = pid;
    return bloque;
}

