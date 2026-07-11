#ifndef ATENDER_H
#define ATENDER_H

#include "main.h"

typedef enum {
    IO_SLEEP = 1,
    IO_STDIN = 2,
    IO_STDOUT = 3
}t_tipo_io;

typedef enum {
    NEW = 1,
    READY = 2,
    EXEC = 3,
    BLOCK = 4,
    SUSP_BLOCK = 5,
    SUSP_RAEDY = 6,
    EXIT_E = 7
}t_estado;

typedef struct{
    int fd_cpu;
    int id;
    bool esta_ocupada;
    int procesoEjecutando;
    long long tiempo_ejecutando;
    sem_t desalojo_mutex;
    sem_t espera_FQ;
    pthread_mutex_t mutex;
    bool activa;
}t_cpu;

typedef struct{
    int tamanio;
    int dir_log;
    int pid;
}t_pedido;

typedef struct{
    int fd_io;
    int id;
    bool libre;
    t_tipo_io tipo;
    t_list* pedidos;
}t_io;

typedef struct{
    int fd_mem;
}t_memory;

typedef struct{
    int pid;
    char* path_archivo;
    int prioridad;
    t_estado estado;
    long long tiempo_block;
    long long tiempo_suspReady;
}t_proceso;

typedef struct {
    bool ocupado;
    int pid_duenio;
    char* nombre;
    t_queue* cola_espera;
    bool herenciaDePrioridades;
    int prioridadViejaProceso;
}t_mutex;

typedef struct{
    int prioridad;
    char* algoritmo;
    t_queue* cola;
    pthread_mutex_t mutex;
} colas_multiNivel;



void* atender_cpu(void*);
void* atender_io(void*);
void* atender_memory(void*);
void aceptar_conexiones_cpu(int);
void aceptar_conexiones_io(int);
void* aceptar_conexiones(void*);
int id_io();
void enviar_desalojo_total(t_paquete*, t_list*);
void finalizar_kernel();
int asignar_pid();
void deserializar_path_y_prioridad(t_paquete*, int*, char**, int*);
t_proceso* crear_proceso(char*);
void destruir_proceso(void*);
void finalizar_proceso(t_proceso*, char* );
t_proceso* sacar_proceso_por_pid(int, t_queue*);
char* deserializar_char(t_paquete*, int*);
void deserializar_stdin(t_paquete *, int *, int *, int *);
void deserializar_stdout(t_paquete *, int *, int *, int *, int *);
void mandar_desalojo_por_ausencia_mutex(t_cpu*);
void mandar_tamanio_a_io(t_proceso *, int , int, int );
void enviar_stdin_a_memoria(t_paquete*, t_pedido*);
void mandar_info_mem( int, int, int , int);
void enviar_stdout_a_io(t_paquete*, t_io*);
void enviar_sigo_a_cpu(t_cpu* conexion);
void push_ordenado_por_prioridad(t_queue*, t_proceso*);
bool existe_proceso_en_cola(t_queue* , int );
void aviso_mem_desuspension(int , int );
void aviso_mem_suspension(int , int );
long long tiempo_actual_pb();
void consultar_por_memoria(int pid, int fd);
void recorrer_cola_susReady(t_queue *cola);
static void liberar_cpu(t_cpu *conexion);

/* typedef struct{
    int pid;
    char* path_archivo;
    int prioridad;
    t_estado estado;
    long long tiempo_block;
    long long tiempo_suspReady;
}t_proceso;* */


#endif