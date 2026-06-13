#include "utils/utils.h"
#include "proceso.h"
#include <commons/collections/list.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

extern t_log* mem_logger;
extern t_list* lista_memory_stick;
extern t_list* lista_huecos;
extern t_list* lista_procesos_memoria;
extern int MEMORIA_TOTAL;
extern char* ALLOCATION_STRATEGY;

typedef struct {
    int pid;
    t_entrada_segmento* seg;
}t_entrada_proc;

typedef struct
{
    int id;
    int dir_inicio;
    int tamanio;
    //void* data;    
} ms_mock;
t_hueco* hueco_tiene_espacio(t_list* lista_huecos,int tamanio);
inline t_hueco* hueco_tiene_espacio(t_list* lista_huecos,int tamanio){
    for (int i = 0; i < list_size(lista_huecos); ++i)
    {
        t_hueco* h = (t_hueco*)list_get(lista_huecos,i);
        if (h->tamanio>=tamanio) return h;
    }
    abort();
    return NULL;
}
void _crear_ms_mocks(int tamanio);
inline void _crear_ms_mocks(int tamanio){
    ms_mock* ret = (ms_mock*)malloc(sizeof(ms_mock));
    ret->dir_inicio = MEMORIA_TOTAL;
    MEMORIA_TOTAL+=tamanio;
    ret->tamanio = tamanio;
    //ret->data = calloc(tamanio, 1);
  //  ret->data = malloc(tamanio);
//    memset(ret->data, 0, tamanio);
    ret->id = list_size(lista_memory_stick);
    list_add(lista_memory_stick,ret);
}
void inicializar_logs();
inline void inicializar_logs(){
    mem_logger = log_create("mem.log", "Memory_LOG", 1, LOG_LEVEL_INFO);
    if (mem_logger == NULL){
        printf("ERROR CON EL LOG DE memory");

    }
}

