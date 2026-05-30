#include "main.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

FILE *fptr;
void* pedir_read(ms_mock* ms,int direccion,int tamanio){
    void* data = malloc(sizeof(tamanio));
    memcpy(data, ms->data+direccion, tamanio);
    return data;
}

void enviar_write(ms_mock* ms,int direccion,void* data,int tamanio){
    memcpy(ms->data+direccion,data, tamanio);
}

ms_mock* buscar_ms(int dir_fisica_global) {
    for (int i = 0; i < list_size(lista_memory_stick); ++i)
    {
        ms_mock *ms = list_get(lista_memory_stick,i) ;
        if (dir_fisica_global >= ms->dir_inicio &&
            dir_fisica_global < ms->dir_inicio + ms->tamanio)
            return ms;
    }
    return NULL;
}

void _call_crear_segmento(t_proceso* proc,int tamanio,char* data){
    t_hueco* h = hueco_tiene_espacio(lista_huecos,tamanio);
    add_segmento_a(proc,crear_segmento(h->inicio, tamanio));
    ms_mock* ms = buscar_ms(h->inicio);
    enviar_write(ms, h->inicio,data,tamanio);
    ajustar_hueco(h,tamanio);
}


int min(int a, int b) {
    return (a < b) ? a : b;     
}

void mover_datos(int origen, int destino, int tamanio){
    while (tamanio > 0) {
        ms_mock* ms_origen = buscar_ms(origen);
        ms_mock* ms_destino = buscar_ms(destino);


        int offset_origen = origen - ms_origen->dir_inicio;
        int offset_destino = destino - ms_destino->dir_inicio;


        int espacio_origen = ms_origen->tamanio - offset_origen;
        int espacio_destino = ms_destino->tamanio - offset_destino;


        int tam_copiar = min(tamanio, min(espacio_origen, espacio_destino));


        void* buffer = pedir_read(ms_origen, offset_origen, tam_copiar);
        enviar_write(ms_destino, offset_destino, buffer, tam_copiar);


        origen += tam_copiar;
        destino += tam_copiar;
        tamanio -= tam_copiar;
    }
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
            t_segmento* seg = list_get(proc->tabla_segmento, j);

            if (!seg)
                continue;

            list_add(lista_segmentos, seg);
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

        //----------------------------------------------------
        // SI YA ESTA BIEN UBICADO
        //----------------------------------------------------

        if (seg->base == proxima_base_libre)
        {
            proxima_base_libre += seg->tamanio;
            continue;
        }

        //----------------------------------------------------
        // MOVER DATOS
        //----------------------------------------------------

        mover_datos(
            seg->base,
            proxima_base_libre,
            seg->tamanio
        );

        //----------------------------------------------------
        // ACTUALIZAR BASE
        //----------------------------------------------------

        seg->base = proxima_base_libre;

        seg->limite =
            seg->base + seg->tamanio - 1;

        //----------------------------------------------------
        // AVANZAR
        //----------------------------------------------------

        proxima_base_libre += seg->tamanio;
    }

    //--------------------------------------------------------
    // 7) RECONSTRUIR HUECOS
    //--------------------------------------------------------

    list_clean_and_destroy_elements(
        lista_huecos,
        free
    );

    int espacio_libre =
        MEMORIA_TOTAL - proxima_base_libre;

    if (espacio_libre > 0)
    {
        add_nuevo_hueco(
            proxima_base_libre,
            espacio_libre
        );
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
    t_segmento* segmento = (t_segmento*)elem;
    char* result = malloc(100); 
    if (result) {
        sprintf(result, "Segmento{inicio:%d, tamanio:%d, limite:%d}\n", 
                segmento->base, segmento->tamanio, segmento->limite);
    }
    return result;
}
char* mostrar_mock(void* elem) {
    ms_mock* mock = (ms_mock*)elem;
    char* result = malloc(100); 
    if (result) {
        sprintf(result, "Ms{inicio:%d, \n contenido:%s}\n", 
                mock->dir_inicio, mock->data);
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

void inicializar_kernel_memory(){
    inicializar_logs();
    
    lista_memory_stick= list_create();
    lista_procesos_memoria = list_create();
    lista_huecos = list_create();
    

    add_nuevo_hueco(0,100);

    MEMORIA_TOTAL = 0;

    log_info(mem_logger,"KERNEL MEMORY ON");
}
int main(int argc, char const *argv[])
{
    inicializar_kernel_memory()

    return 0;
}