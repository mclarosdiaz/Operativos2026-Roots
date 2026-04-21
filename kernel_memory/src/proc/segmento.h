#include "main.h"

typedef struct
{
    int numero_segmento;
    t_segmento* segmento;
} t_entrada_segmento;

typedef struct
{
    int base_global;
    int tamanio;
    int limite;
} t_segmento;

t_segmento* crear_segmento();
t_entrada_segmento* crear_entrada_segmento(int numero,t_segmento* segmento);
//void eliminar_segmento(); // liberar huecos de lista princpal