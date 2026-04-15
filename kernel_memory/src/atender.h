#include "main.h"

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
    int ms_puerto;
    int tamanio;
    
} t_ms_cliente;

void notificar_cpu_memoria(int fd_cpu);
void manejar_CPU(int fd_cpu);
void manejar_memory_stick(int fd_ms);
void *atender_clientes(void *arg);
void *aceptar_conexiones(void *arg);