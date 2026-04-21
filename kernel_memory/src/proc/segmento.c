#include "segmento.h"

t_segmento* crear_segmento(){
    t_segmento* segmento = malloc(sizeof(t_segmento));

    return segmento;
}
t_entrada_segmento* crear_entrada_segmento(int numero,t_segmento* segmento){
    t_entrada_segmento* e_segmento = malloc(sizeof(t_entrada_segmento));
    e_segmento->numero_segmento = numero;
    e_segmento->segmento = segmento;
    return e_segmento;
}

