#include "main.h"

typedef struct
{
    int numero_segmento;
    t_segmento* segmento;
} t_entrada_segmento;


typedef struct{
    int inicio;
    int tamanio;
    int limite;
} t_hueco; 

typedef struct
{
    int base_global;
    int tamanio;
    int limite;
} t_segmento;

t_segmento* crear_segmento();
t_entrada_segmento* crear_entrada_segmento(int numero,t_segmento* segmento);
//void eliminar_segmento(); // liberar huecos de lista princpal

/*

int main(int argc, char const *argv[])
{
    //sin huecos debe haber espacio libre -> fifo
    //TODO


    //algoritmo bf con huecos > 0:
    t_segmento* segmento_nuevo;
    t_hueco* best_hueco = list_get(tabla_huecos, 0);
    for (int i = 1; i < list_size(tabla_huecos); ++i)
    {
        t_hueco* hueco_actual = list_get(tabla_huecos, i);
        if (segmento_nuevo->tamanio - best_hueco->tamanio > segmento_nuevo->tamanio - hueco_actual->tamanio)
        {
            best_hueco = hueco_actual;
        }
    }
    //enviar ? segmento
    if (!list_remove_element(tabla_huecos, best_hueco)){
        //ocurrio error en la removicion
        abort();
    } 
    free(best_hueco);


    //algoritmo wf con huecos > 0:
    t_hueco* worst_hueco = list_get(tabla_huecos, 0);
    for (int i = 1; i < list_size(tabla_huecos); ++i)
    {
        t_hueco* hueco_actual = list_get(tabla_huecos, i);
        if (segmento_nuevo->tamanio - worst_hueco->tamanio < segmento_nuevo->tamanio - hueco_actual->tamanio)
        {
            worst_hueco = hueco_actual;
        }
    }
    //enviar ? segmento
    if (!list_remove_element(tabla_huecos, worst_hueco)){
        //ocurrio error en la removicion
        abort();
    } 
    free(worst_hueco);
    printf("const char * _Nonnull, ...");
    return 0;
}



*/