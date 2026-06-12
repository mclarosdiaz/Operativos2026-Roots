#include "main.h"
#include <commons/collections/list.h>
#include <commons/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

FILE *fptr;
t_log* mem_logger;
t_list* lista_memory_stick;
t_list* lista_huecos;
t_list* lista_procesos_memoria;
int MEMORIA_TOTAL;
void* MEMORIA_GLOBAL;
char* ALLOCATION_STRATEGY;
void* pedir_read(ms_mock* ms,int direccion,int tamanio){
    void* data = malloc(tamanio);
    memcpy(data,MEMORIA_GLOBAL+direccion, tamanio);
    return data;
}

void enviar_write(ms_mock* ms,int direccion,void* data,int tamanio){
    memcpy(MEMORIA_GLOBAL+direccion,data, tamanio);
}


void _call_crear_segmento(t_proceso* proc,int tamanio,char* data){
    t_hueco* h = hueco_tiene_espacio(lista_huecos,tamanio);
    add_segmento_a(proc,crear_segmento(h->inicio, tamanio));
    ms_mock* ms = buscar_ms(h->inicio);
    enviar_write(ms, h->inicio,data,tamanio);
    ajustar_hueco(h,tamanio);
}

void _call_crear_segmento_en_ms(t_proceso* proc,int inicio,int tamanio,char* data){
    add_segmento_a(proc,crear_segmento(inicio, tamanio));
    ms_mock* ms = buscar_ms(inicio);
    log_info(mem_logger,"##guardado en m:%d",ms->id);
    enviar_write(ms,inicio,data,tamanio);
}



bool ordenar_por_base(void* a, void* b)
{
    t_segmento* sa = (t_segmento*) a;
    t_segmento* sb = (t_segmento*) b;

    return sa->base < sb->base;
}
void solicitar_compactacion()
{
    log_info(mem_logger, "## Inicio de compactacion");

    //--------------------------------------------------------
    // 1) AVISAR KS
    //--------------------------------------------------------
    // t_paquete* paquete = crear_paquete(INICIAR_COMPACTACION);
    // enviar_paquete(paquete, FD_KS);
    // eliminar_paquete(paquete);
    //--------------------------------------------------------
    // 2) ESPERAR OK DEL KS
    //--------------------------------------------------------
    // t_paquete* respuesta = recibir_paquete(FD_KS);
    // if (!respuesta || respuesta->cod_op != COMPACTACION_OK)
    // {
    //     log_error(mem_logger, "Error esperando OK compactacion");

    //     if (respuesta)
    //         eliminar_paquete(respuesta);

    //     return;
    // }
    // eliminar_paquete(respuesta);
    //--------------------------------------------------------
    // 3) LOCKS
    //--------------------------------------------------------
    // pthread_mutex_lock(&mutex_lista_procesos_memoria);
    // pthread_mutex_lock(&mutex_lista_huecos);
    // pthread_mutex_lock(&mutex_lista_ms);

    //--------------------------------------------------------
    // 4) LISTA AUXILIAR DE SEGMENTOS
    //--------------------------------------------------------

    t_list* lista_segmentos = list_create();

    for (int i = 0; i < list_size(lista_procesos_memoria); i++)
    {
        t_proceso* proc = list_get(lista_procesos_memoria, i);

        if (!proc)
            continue;

        for (int j = 0; j < list_size(proc->tabla_segmento); j++)
        {
            t_entrada_proc* entrada_seg = list_get(proc->tabla_segmento, j);

            if (!entrada_seg)
                continue;

            list_add(lista_segmentos, entrada_seg->seg);
        }
    }

    //--------------------------------------------------------
    // 5) ORDENAR POR BASE
    //--------------------------------------------------------


    list_sort(lista_segmentos, ordenar_por_base);

    //--------------------------------------------------------
    // 6) COMPACTAR
    //--------------------------------------------------------

    int proxima_base_libre = 0;

    for (int i = 0; i < list_size(lista_segmentos); i++)
    {
        t_segmento* seg = list_get(lista_segmentos, i);

        if (!seg)
            continue;

        // SI YA ESTA BIEN UBICADO
        if (seg->base == proxima_base_libre)
        {
            proxima_base_libre += seg->tamanio;
            continue;
        }
        // sino mover

        mover_datos(seg->base,proxima_base_libre,seg->tamanio);

        seg->base = proxima_base_libre;

        seg->limite =
        seg->base + seg->tamanio - 1;

        proxima_base_libre += seg->tamanio;
    }

    // 7) RECONSTRUIR HUECOS

    list_clean_and_destroy_elements(lista_huecos,free);

    int espacio_libre = MEMORIA_TOTAL - proxima_base_libre;

    if (espacio_libre > 0)
    {
        add_nuevo_hueco(proxima_base_libre,espacio_libre);
    }

    //--------------------------------------------------------
    // 8) DELAY
    //--------------------------------------------------------
    // usleep((*COMPACTION_DELAY) * 1000);
    // //--------------------------------------------------------
    // // 9) UNLOCKS
    // //--------------------------------------------------------
    // pthread_mutex_unlock(&mutex_lista_ms);
    // pthread_mutex_unlock(&mutex_lista_huecos);
    // pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    //--------------------------------------------------------
    // 10) AVISAR FIN
    //--------------------------------------------------------
    // t_paquete* fin = crear_paquete(FIN_COMPACTACION);
    // enviar_paquete(fin, FD_KS);
    // eliminar_paquete(fin);

    log_info(mem_logger, "## Fin de compactacion");
    list_destroy(lista_segmentos);
}
char* mostrar_hueco(void* elem) {
    t_hueco* hueco = (t_hueco*)elem;
    char* result = malloc(100); 
    if (result) {
        sprintf(result, "Hueco{inicio:%d, tamanio:%d, limite:%d}\n", 
            hueco->inicio, hueco->tamanio, hueco->limite);
    }
    return result;
}

char* mostrar_segmento(void* elem) {
    t_entrada_proc* e = (t_entrada_proc*)elem;
    char* result = malloc(100); 
    if (result) {
        sprintf(result, "Segmento{pid:%d, n:%d, inicio:%d, tamanio:%d, limite:%d}\n", 
            e->pid,e->seg->numero_segmento,e->seg->segmento->base, e->seg->segmento->tamanio, e->seg->segmento->limite);
    }
    return result;
}
char* mostrar_mock(void* elem) {
    ms_mock* mock = (ms_mock*)elem;
    char* result = malloc(100); 
    if (result) {
        sprintf(result, "Ms{inicio:%d, size:%d",// \n contenido:%s}\n", 
            mock->dir_inicio,mock->tamanio);//, mock->data);
    }
    return result;
}
char* mostrar_lista(char* init, t_list* lista, char*(*elemento_printer)(void*)) {
    if (list_size(lista)==0)
    {
        return "lista vacia";
    }
    char* result = malloc(100); 
    sprintf(result,"%s\n", init);
    for (int i = 0; i < list_size(lista); ++i)
    {
        char* temp = elemento_printer(list_get(lista, i));
        strcat(result, temp);
        //free(temp);		
    }
    return result;
}
int espacio_huecos_clasico(t_list* lista_huecos){
    int acum = 0;
    for (int i = 0; i < list_size(lista_huecos); ++i)
    {
        t_hueco* h = list_get(lista_huecos,i);
        acum += h->tamanio;
    }
    return acum;
}

void _call_crear_proceso(int pid){
    list_add(lista_procesos_memoria, crear_proceso(pid, "nothing", strlen("nothing")));
}
void inicializar_kernel_memory(){
    inicializar_logs();
    
    lista_memory_stick    = list_create();
    lista_procesos_memoria = list_create();
    lista_huecos          = list_create();
    MEMORIA_TOTAL         = 0;

    MEMORIA_GLOBAL = calloc(300, 1);  // 3 MS de 100 bytes = 300 bytes total
    memset(MEMORIA_GLOBAL,0,300);

    _crear_ms_mocks(100);   // MS 0: dir   0..99
    _crear_ms_mocks(100);   // MS 1: dir 100..199
    _crear_ms_mocks(100);   // MS 2: dir 200..299

    _call_crear_proceso(0);
    _call_crear_proceso(1);
    _call_crear_proceso(2);

    add_nuevo_hueco(500, 50);
    add_nuevo_hueco(500, 50);
    add_nuevo_hueco(175, 50);

    _call_crear_segmento_en_ms(list_get(lista_procesos_memoria, 0),  0,  9, "me gusta ");
    _call_crear_segmento_en_ms(list_get(lista_procesos_memoria, 0), 55, 35, "la ");
    _call_crear_segmento_en_ms(list_get(lista_procesos_memoria, 0),200, 50, "pinga ");

    _call_crear_segmento_en_ms(list_get(lista_procesos_memoria, 1), 55, 45, "aguante ");
    _call_crear_segmento_en_ms(list_get(lista_procesos_memoria, 1),100, 50, "megaded");

    _call_crear_segmento_en_ms(list_get(lista_procesos_memoria, 2),255, 45, "viva peron ");

    solicitar_compactacion();

    log_info(mem_logger, "KERNEL MEMORY ON");
}
char* mostrar_segmentos_en_memoria(){
    t_list* lista_segmentos = list_create();

    for (int i = 0; i < list_size(lista_procesos_memoria); i++)
    {
        t_proceso* proc = list_get(lista_procesos_memoria, i);

        if (!proc)
            continue;

        for (int j = 0; j < list_size(proc->tabla_segmento); j++)
        {
            t_entrada_proc* aux = malloc(sizeof(t_entrada_proc)); 
            t_entrada_segmento* seg = list_get(proc->tabla_segmento, j);
            if (!aux)
            {
                abort();
            }
            if (!seg) continue;
            aux->pid=i;
            aux->seg =seg;

            list_add(lista_segmentos, aux);
        }
    }
    return mostrar_lista("Segmentos en memoria", lista_segmentos, mostrar_segmento);
}
void dump_memoria(const char* path) {
    FILE* f = fopen(path, "wb");
    if (!f) { perror("dump_memoria"); return; }

        fwrite(MEMORIA_GLOBAL, 1,300, f);  // solo ms->data, nada mas
    // for (int i = 0; i < list_size(lista_memory_stick); i++) {
    //     ms_mock* ms = list_get(lista_memory_stick, i);
    // }

    fclose(f);
}
// void leer_ms(ms_mock* ms) {
//     printf("MS %d [dir %d..%d]:\n", ms->id, ms->dir_inicio, ms->dir_inicio + ms->tamanio - 1);
//     for (int i = 0; i < ms->tamanio; i++) {
//         unsigned char b = ((unsigned char*)ms->data)[i];
//         if (b >= 32 && b < 127)
//             printf("%c", b);
//         else
//             printf(".");
//     }
//     printf("\n");
// }
int main(int argc, char const *argv[])
{
    inicializar_kernel_memory();
    printf("%s \n",mostrar_lista("mem: ",lista_memory_stick,mostrar_mock));
    printf("%s \n",mostrar_segmentos_en_memoria());
    dump_memoria("memoria.bin");
    // for (int i = 0; i < list_size(lista_memory_stick); ++i)
    // {
    //     leer_ms(list_get(lista_memory_stick,i));
    // }

    return 0;
}