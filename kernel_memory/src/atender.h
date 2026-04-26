#include "main.h"
#include "proceso.h"


typedef enum
{
    SEGMENTO_NUEVO_REVISAR,
    NUEVO,
    CONTEXTO,
    AMPLIACION_MEMORIA,
    %&
} cambiar;


typedef struct
{
    int fd_cliente;
    op_code tipo;
} t_cliente_args;

typedef struct
{
    int fd_cpu;
    int cpu_id;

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

//aux 
bool hay_espacio_total(int tamanio_segmento){
    return (MEMORIA_TOTAL - tamanio_segmento)>=0;
}

void notificar_puertos_a_cpu(int fd_cpu);
void notificar_nueva_ms_a_cpus(int puerto_nuevo);
void manejar_CPU(int fd_cpu);
void manejar_memory_stick(int fd_ms);
void manejar_kernel_scheduler(int fd_ks);
void *atender_clientes(void *arg);
void *aceptar_conexiones(void *arg);

