#include "segmento.h"
#include <commons/collections/list.h>
#include <pthread.h>
#include <stdlib.h>
void destroy_segmento(t_segmento* seg){
    if (seg!=NULL) free(seg);
}
void destroy_hueco(t_hueco* seg){
    if (seg!=NULL) free(seg);
}
t_segmento *crear_segmento(int inicio, int tamanio)
{
    t_segmento *segmento = malloc(sizeof(t_segmento));
    if (!segmento)
    {
        log_error(mem_logger, "no ha memoria disponible para crear mallc t_segmento");
        abort();
    }
    segmento->base = inicio;
    segmento->tamanio = tamanio;
    segmento->limite = segmento->base + tamanio - 1;
    segmento->numero_segmento = -1;
    return segmento;
}
t_hueco *crear_hueco(int dir_inicio, int tamanio)
{
    // Crear hueco nuevo
    t_hueco *nuevo = malloc(sizeof(t_hueco));
    if (!nuevo)
    {
        log_error(mem_logger, "no ha memoria disponible para crear mallc t_hueco");
        abort();
    }
    nuevo->inicio = dir_inicio;
    nuevo->tamanio = tamanio;
    nuevo->limite = nuevo->inicio + nuevo->tamanio - 1;
    return nuevo;
}

void add_nuevo_hueco(int dir_inicio, int tamanio)
{
    t_hueco *hueco_nuevo = crear_hueco(dir_inicio, tamanio);
    list_add(lista_huecos, hueco_nuevo);
}
bool criterio_algoritmo(int tamanio_segmento_nuevo, t_hueco *best_hueco, t_hueco *hueco_actual)
{
    if (strcmp(ALLOCATION_STRATEGY, "BEST") == 0)
    {
        return (best_hueco->tamanio - tamanio_segmento_nuevo > hueco_actual->tamanio - tamanio_segmento_nuevo);
    }
    else if (strcmp(ALLOCATION_STRATEGY, "WORST") == 0)
    {
        return (best_hueco->tamanio - tamanio_segmento_nuevo < hueco_actual->tamanio - tamanio_segmento_nuevo);
    }
    abort();
    return false;
}
t_hueco *buscar_hueco(int tamanio_segmento_nuevo)
{
    t_hueco *best_hueco = NULL;
    for (int i = 0; i < list_size(lista_huecos); ++i)
    {
        t_hueco *hueco_actual = list_get(lista_huecos, i);
        if (hueco_actual->tamanio < tamanio_segmento_nuevo)
            continue;

        if (!best_hueco || criterio_algoritmo(tamanio_segmento_nuevo, best_hueco, hueco_actual)) // esto es funcion criterio
        {
            best_hueco = hueco_actual;
        }
    }
    return best_hueco;
}

t_segmento *buscar_segmento(t_list *tabla_proc, int id_seg)
{
    log_info(mem_logger, "voy a buscar el num de segmento %d en un tabla de tam %d", id_seg, list_size(tabla_proc));
    for (int i = 0; i < list_size(tabla_proc); i++)
    {
        t_segmento *e = list_get(tabla_proc, i);
        log_info(mem_logger, "el id de segmento actual es %d", e->numero_segmento);
        if (e->numero_segmento == id_seg)
        {
            log_warning(mem_logger, "LO ENCONTRE");
            return e;
        }
    }
    log_warning(mem_logger, "NO LO ENCONTRE A %d", id_seg);
    return NULL;
}

void realloc_segmento(t_segmento *segmento, int inicio)
{
    segmento->base = inicio;
    segmento->limite = inicio + segmento->tamanio - 1;
}

void ajustar_hueco(
    t_hueco *hueco,
    int tamanio
)
{
    /*
     * Requiere mutex_lista_huecos tomado.
     */

    if (hueco == NULL)
    {
        log_error(
            mem_logger,
            "ajustar_hueco recibio NULL"
        );
        return;
    }

    if (
        tamanio <= 0 ||
        tamanio > hueco->tamanio
    )
    {
        log_error(
            mem_logger,
            "Ajuste invalido: solicitado=%d disponible=%d",
            tamanio,
            hueco->tamanio
        );
        return;
    }

    hueco->inicio += tamanio;
    hueco->tamanio -= tamanio;

    if (hueco->tamanio == 0)
    {
        bool eliminado =
            list_remove_element(
                lista_huecos,
                hueco
            );

        if (!eliminado)
        {
            log_error(
                mem_logger,
                "El hueco no estaba dentro de lista_huecos"
            );

            return;
        }

        free(hueco);
        return;
    }

    hueco->limite =
        hueco->inicio +
        hueco->tamanio -
        1;
}

bool menor_inicio(void *a, void *b)
{
    return ((t_hueco *)a)->inicio < ((t_hueco *)b)->inicio;
}

void ordenar_lista_huecos(t_list *lista_huecos)
{
    // Esta función modifica la lista original in-place
    if (lista_huecos == NULL)
    {
        log_warning(mem_logger, "ESTOY VACIA LA LISTA DE HUECOS");
    }
    list_sort(lista_huecos, menor_inicio);
}

void mergear_huecos()
{
    ordenar_lista_huecos(lista_huecos);
    for (int i = 0; i < list_size(lista_huecos) - 1; i++)
    {
        t_hueco *h1 = list_get(lista_huecos, i);
        t_hueco *h2 = list_get(lista_huecos, i + 1);

        if (h1->limite + 1 == h2->inicio)
        {
            h1->tamanio += h2->tamanio;
            h1->limite = h2->limite; // ?*
            list_remove_element(lista_huecos, h2);
            free(h2);
            i--;
        }
    }
}
