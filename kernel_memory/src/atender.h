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
    int dir_inicio;
    int ms_puerto;
    int tamanio;    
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

t_ms_cliente* buscar_ms(int dir_fisica_global) {
    for (int i = 0; i < list_size(lista_memory_stick); ++i)
    {
        t_ms_cliente *ms = list_get(lista_memory_stick,i) ;
        if (dir_fisica_global >= ms->dir_inicio &&
            dir_fisica_global < ms->dir_inicio + ms->tamanio)
            return ms;
    }
    return NULL;
}
int min(int a, int b) {
    return (a < b) ? a : b;     
}


void* pedir_read(t_ms_cliente* ms,int direccion,int tamanio){
    t_paquete *paquete = crear_paquete(MS_READ);
    agregar_a_paquete(paquete, &direccion, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    enviar_paquete(paquete, ms->fd_ms);
    eliminar_paquete(paquete);
    t_paquete *paquete_in = recibir_paquete(ms->fd_ms);
    int desplazamiento = 0;
    int leng = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
    void* data = extraer_paquete(paquete_in, &desplazamiento,leng);
    eliminar_paquete(paquete_in);
    return data;
}

void enviar_write(t_ms_cliente* ms,int offset,void* data,int tamanio){
    t_paquete *paquete = crear_paquete(MS_WRITE);
    agregar_a_paquete(paquete, &offset, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, data, tamanio);
    enviar_paquete(paquete, ms->fd_ms);
    eliminar_paquete(paquete);
}

//es posible que si modifica el origen y destino al ser parte del segmento se modifiquen?????????????????????? nocreo per bueno dejo el cometnradiroisdnf{oafsn a{ẃrqgrjgfbañerjgbreg nagnjoeajrgjbrejbkerakbhg}}
void mover_datos(int origen, int destino, int tamanio){
    while (tamanio > 0) {
        t_ms_cliente* ms_origen = buscar_ms(origen);
        t_ms_cliente* ms_destino = buscar_ms(destino);


        int dir_origen = origen - ms_origen->dir_inicio;
        int dir_destino = destino - ms_destino->dir_inicio;


        int espacio_origen = ms_origen->tamanio - dir_origen;
        int espacio_destino = ms_destino->tamanio - dir_destino;


        int tam_copiar = min(tamanio, min(espacio_origen, espacio_destino));


        void* buffer = pedir_read(ms_origen, dir_origen, tam_copiar);
        enviar_write(ms_destino, dir_destino, buffer, tam_copiar);


        origen += tam_copiar;
        destino += tam_copiar;
        tamanio -= tam_copiar;
    }
}