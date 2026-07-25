#include "main.h"
//#include "../tast/src/main.h"
#include <commons/collections/list.h>
#include <commons/log.h>
#include "proceso.h"

typedef struct
{
    int fd_cliente;
    op_code tipo;
} t_cliente_args;

//TODO;
// tamaño maximo de segmento lo tengo qeu controloar?
// si el proceso supera ese tamaño, no se puede crear?
// el tamaño de los segmentos no cambia no ? 
// el numero de los segmentos no cambia no ? 
typedef struct
{
    int nbloque;
    int pid;
    t_segmento* segmento;
} t_bloque_swap;
t_bloque_swap* crear_bloque_swap(int pid, int numero_bloque, t_segmento* segmento);
t_bloque_swap* ocupar_bloque(int pid, t_segmento* segmento);
t_bloque_swap* buscar_bloque_swap(int pid, int numero_segmento,t_list* lista_bloques,pthread_mutex_t mutex);

void suspender_proceso(int pid); 
void desuspender_segmento(t_segmento* seg,int nbloque,int pid);
void desuspender_proceso();
void suspender_segmento(t_segmento *seg,int nbloque);
void enviar_swap(int nbloque, int tamanio, void* buffer);
void leer_swap(int nbloque,int tam, void* buffer);
void liberar_bloques_swap(int pid,t_list* lista_bloques);
bool hay_espacio_para_unswap(int pid);
char* mostrar_lista(char* init, t_list* lista, char*(*elemento_printer)(void*));
char* mostrar_hueco(void* elem);
char* mostrar_segmento(void* elem);
char* mostrar_proceso(void* elem);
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
    int tamanio_buffer;
    sem_t sem_fin;
    pthread_mutex_t lock;
} t_request;
//aux 
void realizar_compactacion();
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
void escribir(int dir_fisica_global, int tamanio, void* buffer);
void leer(int dir_fisica_global, int tamanio, void* buffer_destino);
//es posible que si modifica el origen y destino al ser parte del segmento se modifiquen?????????????????????? nocreo per bueno dejo el cometnradiroisdnf{oafsn a{ẃrqgrjgfbañerjgbreg nagnjoeajrgjbrejbkerakbhg}}
void mover_datos(int origen, int destino, int tamanio);


void registrar_request(t_request *req);
t_request *buscar_request(int id);
void eliminar_request(int id);