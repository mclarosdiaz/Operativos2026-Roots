#include "main.h"
#include "proceso.h"
#include "segmento.h"
#include "main.h"
#include <commons/collections/list.h>

typedef struct
{
    int base;
    int tamanio;
    int limite;
} t_segmento;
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


//@brief crea la estructura del segmento genera un error
t_segmento* crear_segmento(int inicio,int tamanio);
//@brief crea la estructura del hueco o genera un error
t_hueco* crear_hueco(int dir_inicio,int tamanio);
//@brief crea la estructura de la entrada de tabla de segmento o genera un error
t_entrada_segmento* crear_entrada_segmento(int numero,t_segmento* segmento);

//@warning free la entrada segmento borra el objeto y todas sus atributos 
void eliminar_entrada_segmento(t_entrada_segmento* entrada);
//@brief añade un hueco a la lista global
void add_nuevo_hueco(int dir_inicio,int tamanio);

/**
    * @brief busca el mejor hueco si los hay segun el criterio_algoritmo()
    * @return el hueco o null, si es null se debe solicitar compactacion o error
*/
t_hueco* buscar_hueco(int tamanio_segmento_nuevo);
bool criterio_algoritmo(int tamanio_segmento_nuevo, t_hueco* best_hueco, t_hueco* hueco_actual);

/**
    * @brief la entrada del proc segun el n_sgmento
    * @return la entrada o null
*/
t_entrada_segmento* buscar_segmento(t_list* tabla_proc, int id_seg);
//@brief reduce el tamaño del hueco o lo elimina de la lista
void ajustar_hueco(t_hueco* hueco, int tamanio);
//@TODO
void mergear_huecos();
typedef struct
{
    int PID;
    char* path_archivo;
    t_list* tabla_segmento; // Lista[t_entrada_segmento]
    t_registrosProcesos* registros;
} t_proceso;

//@brief crea la estructura del segmento genera un error
t_proceso* crear_proceso(int pid,char* archivo,int tam);
//@brief crea la estructura del segmento genera un error
t_registrosProcesos* crear_registroProceso();
//@warning free el proceso borra el objeto y todas sus atributos 
void eliminar_proceso(t_proceso* proceso);
//@brief añade una entrada a la tabla del proceso 
void add_segmento_a(t_proceso* proceso,t_segmento* segmento);

//@brief borra el segmento y la entrada y crea un hueco en su lugar 
void libera_segmento(int pid, int id_seg,t_list* lista_proc);
//@brief busca en la lista el proceso segun el pid 
t_proceso* buscar_proceso(t_list* lista_proc, int id_proc);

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
    int dir_inicio;
    int ms_puerto;
    int tamanio;    
} t_ms_cliente;

//aux 
void solicitar_compactacion();
void notificar_mss_a_cpu(int fd_cpu);
void notificar_nueva_ms_a_cpus(int puerto_nuevo);
void notificar_segmentomax_a_cpu(int fd_cpu);
void manejar_CPU(int fd_cpu);
void manejar_memory_stick(int fd_ms);
void manejar_kernel_scheduler(int fd_ks);
void *atender_clientes(void *arg);
void *aceptar_conexiones(void *arg);

char* devolver_instruccion(int pid, int pc);