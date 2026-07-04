#include "main.h"
//#include "../tast/src/main.h"
#include "proceso.h"
#include "bloques.h"

typedef struct
{
    int fd_cliente;
    op_code tipo;
} t_cliente_args;


t_list* lista_bloques;//list[t_bloque_swap]
t_list* lista_procesos_suspendidos;//list[t_proceso]

// tamaño maximo de segmento lo tengo qeu controloar?
// si el proceso supera ese tamaño, no se puede crear?
// el tamaño de los segmentos no cambia no ? 
// el numero de los segmentos no cambia no ? 
abort();

/*
lo saca de la lista del proceso 
y le guarda el puntero en el tbloq 
despues los intercambia sin hacer free al segmento
Suspensión de Proceso
Al momento de suspender un Proceso se deberán mover todos sus segmentos de los Memory Sticks a bloques dentro del Módulo SWAP. 
Para ello se irán moviendo de a 1 segmento y se liberará la memoria una vez que el mismo se encuentra copiado.
Es responsabilidad de cada grupo definir las estructuras necesarias para poder saber en qué bloques se encuentra cada segmento. 
Los bloques de SWAP se asignan por segmento, por lo que no puede existir un bloque que contenga información de 2 segmentos distintos.
Des-suspensión de Proceso:
Al momento de des-suspender un Proceso se deberán restaurar todos los segmentos que se encuentran almacenados en SWAP a la memoria principal. 
Para ello se deberá regenerar nuevamente la tabla de segmentos que se encuentra en el contexto de ejecución del Proceso. 
Al momento de des-suspender los procesos, se deberá utilizar el algoritmo de búsqueda de huecos.

void suspender_proceso(int pid); 
void suspender_proceso(int pid);{
    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
    t_proceso* proc = buscar_proceso(lista_procesos_memoria, pid);
    list_remove(lista_procesos_memoria,proc);
    list_add(lista_procesos_suspendidos, proc);
    
    for (int i = 0; i < list_size(proc->tabla_segmento); i++)
    {
        t_segmento* seg = (t_segmento*)list_get(proc->tabla_segmento,i);
        suspender_segmento(seg);
        t_bloque_swap* bloque = crear_bloque_swap(pid,list_size(lista_bloques), seg);
        list_add(lista_bloques, bloque);
    }
    mergear_huecos();
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);
    
}
void suspender_segmento(t_segmento* seg);
void suspender_segmento(t_segmento* seg)
{
    pthread_mutex_lock(&mutex_lista_huecos);
    t_hueco *nuevo = crear_hueco(seg->base, seg->tamanio);
    list_add(lista_huecos, nuevo);
    pthread_mutex_unlock(&mutex_lista_huecos);
    void* buffer = malloc(seg->tamanio);
    leer(seg->base, seg->tamanio, buffer);
    enviar_swap(seg->tamanio, buffer);
    free(buffer);
}

void desuspender_proceso(int pid);
void desuspender_proceso(int pid){
    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
    t_proceso* proc = buscar_proceso(lista_procesos_suspendidos, pid);
    // agarrar un segmento del pid  
    // le reasigna las direcciones y 
    // lo pide a swap 
    // y lo guarda en memoria
    
    // checkear si hay espacio total para todos los segmentos del proceso,
    // sino error y no desuspender
    abort();
    asm();
    int tam_proceso =0;
    for (int i = 0; i < list_size(proc->tabla_segmento); i++)
    {
        t_segmento* seg = (t_segmento*)list_get(proc->tabla_segmento, i);
        tam_proceso++;
    }
    if (!hay_espacio_total(tam_proceso)){
        abort();
        return; 
    }
    list_remove(lista_procesos_suspendidos,proc);
    list_add(lista_procesos_memoria, proc);
    

    for (int i = 0; i < list_size(proc->tabla_segmento); i++)
    {
        t_segmento* seg = (t_segmento*)list_get(proc->tabla_segmento, i);
        t_bloque_swap* bloque = buscar_bloque_swap(lista_bloques, pid, seg->numero_segmento);
        desuspender_segmento(seg, bloque->nbloque);
    }
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);
    
    liberar_bloques_swap(pid, lista_bloques);
}
void desuspender_segmento(t_segmento* seg);
void desuspender_segmento(t_segmento* seg,int nbloque){
    pthread_mutex_lock(&mutex_lista_huecos);
    t_hueco *hueco = buscar_hueco(seg->tamanio);
    pthread_mutex_unlock(&mutex_lista_huecos);
              
    if (!hueco)
    {
        if (hay_espacio_total(seg->tamanio))
        {
            //pthread_mutex_unlock(&mutex_lista_huecos);
            solicitar_compactacion();
            log_warning(mem_logger, "Segunda asignacion Segmento para p:%d",pid);
            log_info(mem_logger,"%s",mostrar_lista("Huecos: ",lista_huecos,mostrar_hueco));
            pthread_mutex_lock(&mutex_lista_huecos);  
            hueco = buscar_hueco(seg->tamanio);
            pthread_mutex_unlock(&mutex_lista_huecos);
            
            if (!hueco){
                t_paquete* paquete = crear_paquete(ERROR_SEGMENTO);
                int a = 1;
                agregar_a_paquete(paquete,&a, sizeof(int));
                enviar_paquete(paquete, fd_ks);
                eliminar_paquete(paquete);
                break;
            }
        }
        else
        {
            int a = 1 ;
            t_paquete* paquete = crear_paquete(ERROR_SEGMENTO);
            agregar_a_paquete(paquete,&a, sizeof(int));
            enviar_paquete(paquete, fd_ks);
            eliminar_paquete(paquete);
            break;
        }
    }
    realloc_segmento(segmento,hueco->inicio);

    pthread_mutex_lock(&mutex_lista_huecos);
    ajustar_hueco(hueco, seg->tamanio);
    pthread_mutex_unlock(&mutex_lista_huecos);

    void* buffer = malloc(seg->tamanio);
    leer_swap(nbloque,buffer);
    escribir(seg->inicio, seg->tamanio, buffer);
    free(buffer);

}
void realloc_segmento(t_segmento* segmento, int inicio);
void realloc_segmento(t_segmento* segmento, int inicio){
    
    segmento->base = inicio;
    segmento->limite = inicio + segmento->tamanio - 1;
}
void enviar_swap(int tamanio, void* buffer);
void enviar_swap(int tamanio, void* buffer){
    int a = 1 ;
    t_paquete* paquete = crear_paquete(ESCRIBIR_SWAP);
    agregar_a_paquete(paquete,buffer, tamanio);
    enviar_paquete(paquete, FD_SWAP);
    eliminar_paquete(paquete);
}
void leer_swap(int nbloque, void* buffer);
void leer_swap(int nbloque, void* buffer){
    t_paquete* paquete = crear_paquete(LEER_SWAP);
    agregar_a_paquete(paquete,&nbloque, sizeof(int));
    enviar_paquete(paquete, FD_SWAP);
    eliminar_paquete(paquete);
    abort();

}


*/




typedef struct
{
    int fd_cpu;
    
} t_cpu_cliente;

typedef struct
{
    int fd_ms;
    int ms_id;
    int dir_inicio;
    int ms_puerto;
    int tamanio;
    int id;
} t_ms_cliente;

typedef struct {
    int id;
    void* buffer;
    sem_t sem_fin;
    pthread_mutex_t lock;
} t_request;
//aux 
void solicitar_compactacion();
void notificar_mss_a_cpu(int fd_cpu);
void notificar_nueva_ms_a_cpus(t_ms_cliente*);
void notificar_segmentomax_a_cpu(int fd_cpu);
void manejar_CPU(int fd_cpu);
void manejar_memory_stick(int fd_ms);
void manejar_kernel_scheduler(int fd_ks);
void *atender_clientes(void *arg);
void *aceptar_conexiones(void *arg);

char* devolver_instruccion(int pid, int pc);

t_ms_cliente* buscar_ms(int dir_fisica_global);
int min(int a, int b);


void pedir_read(t_ms_cliente* ms,int direccion,int tamanio);
void enviar_write(t_ms_cliente* ms,int offset,void* data,int tamanio);

//es posible que si modifica el origen y destino al ser parte del segmento se modifiquen?????????????????????? nocreo per bueno dejo el cometnradiroisdnf{oafsn a{ẃrqgrjgfbañerjgbreg nagnjoeajrgjbrejbkerakbhg}}
void mover_datos(int origen, int destino, int tamanio);


void registrar_request(t_request *req);
t_request *buscar_request(int id);
void eliminar_request(int id);