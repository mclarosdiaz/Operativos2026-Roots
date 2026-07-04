#include "main.h"
#include <commons/collections/list.h>
#include "segmento.h"
#include <pthread.h>
#include <stdlib.h>

typedef struct
{
    int numero_bloque;
    int pid;
    t_segmento* segmento;
} t_bloque_swap;
t_bloque_swap* crear_bloque_swap(int pid, int numero_bloque, t_segmento* segmento);
void liberar_bloques_swap(int pid,t_list* lista_bloques);
t_bloque_swap* buscar_bloque_swap(t_list* lista_bloques, int pid, int numero_segmento);