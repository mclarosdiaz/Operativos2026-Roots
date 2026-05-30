#include "utils/utils.h"
#include "proceso.h"
#include <commons/collections/list.h>
#include <stdlib.h>
#include <sys/socket.h>

extern t_log* mem_logger;
extern t_list* lista_memory_stick;
extern t_list* lista_huecos;
extern t_list* lista_procesos_memoria;
extern int MEMORIA_TOTAL;
extern char* ALLOCATION_STRATEGY;


typedef struct
{
    int dir_inicio;
    int tamanio;
    void* data;    
} ms_mock;
bool _hueco_tiene_espacio(void*tam,void *elem){
        return ((t_hueco*)elem)->tamanio>=*(int*)tam;
}
inline void kernel_call_crear_segmento(t_proceso* proc,int tamanio){
    list_find(lista_huecos,_hueco_tiene_espacio(tamanio))
}


inline ms_mock* crear_ms_mocks(int dir_inicio,int tamanio){
    ms_mock* ret = (ms_mock*)malloc(sizeof(ms_mock));
    ret->dir_inicio = dir_inicio;
    ret->tamanio = tamanio;
    ret->data = malloc(sizeof(tamanio));
    return ret;
}



inline void inicializar_logs(){
    mem_logger = log_create("mem.log", "Memory_LOG", 1, LOG_LEVEL_INFO);



    if (mem_logger == NULL){
        printf("ERROR CON EL LOG DE memory");
        abort();
    }
}

inline void inicializar_kernel_memory(){
    inicializar_logs();
    
    lista_memory_stick= list_create();
    lista_procesos_memoria = list_create();
    lista_huecos = list_create();

    list_add(lista_huecos, crear_hueco(1, 9));
    list_add(lista_huecos, crear_hueco(10, 10));
    list_add(lista_huecos, crear_hueco(100, 10));
    list_add(lista_huecos, crear_hueco(60, 10));
    list_add(lista_huecos, crear_hueco(20, 10));

    MEMORIA_TOTAL = 0;

    log_info(mem_logger,"KERNEL MEMORY ON");
}