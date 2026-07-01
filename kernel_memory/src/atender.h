#include "main.h"
//#include "../tast/src/main.h"
#include "proceso.h"


typedef struct
{
    int fd_cliente;
    op_code tipo;
} t_cliente_args;

typedef struct
{
    int numero_bloque;
    int pid;
    t_segmento* segmento;
} t_bloque_swap;
t_list* lista_bloques;//list[t_bloque_swap]
t_list* lista_procesos_suspendidos;//list[t_proceso]

//guardar_segmento(t_segmento)
/*lo saca de la lista del proceso 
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
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);
    
    for (int i = 0; i < list_size(proc->tabla_segmento); i++)
    {
        t_segmento* seg = (t_segmento*)list_get(proc->tabla_segmento,i);
        suspender_segmento(seg);
        t_bloque_swap* bloque = crear_bloque_swap(pid,list_size(lista_bloques), seg);
        list_add(lista_bloques, bloque);
    }
    mergear_huecos();
    
}
t_bloque_swap* crear_bloque_swap(int pid, int numero_bloque, t_segmento* segmento);
t_bloque_swap* crear_bloque_swap(int pid, int numero_bloque, t_segmento* segmento){
    t_bloque_swap* bloque = malloc(sizeof(t_bloque_swap));
    bloque->numero_bloque = numero_bloque;
    bloque->segmento = segmento;
    bloque->pid = pid;
    return bloque;
}
void suspender_segmento(t_segmento* seg);
void suspender_segmento(t_segmento* seg)
{
    pthread_mutex_lock(&mutex_lista_huecos);
    t_hueco *nuevo = crear_hueco(seg->base, seg->tamanio);
    list_add(lista_huecos, nuevo);
    pthread_mutex_unlock(&mutex_lista_huecos);
}

void desuspender_proceso(int pid);
void desuspender_proceso(int pid){
    pthread_mutex_lock(&mutex_lista_procesos_memoria);
    pthread_mutex_lock(&mutex_lista_procesos_suspendidos);
    t_proceso* proc = buscar_proceso(lista_procesos_suspendidos, pid);
    list_remove(lista_procesos_suspendidos,proc);
    list_add(lista_procesos_memoria, proc);
    pthread_mutex_unlock(&mutex_lista_procesos_memoria);
    pthread_mutex_unlock(&mutex_lista_procesos_suspendidos);
    
}

*/


typedef struct
{
    int fd_cliente;
    op_code tipo;
} t_cliente_args;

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