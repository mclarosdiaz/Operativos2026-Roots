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

