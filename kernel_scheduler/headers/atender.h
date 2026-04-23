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
    time_t tiempo_ejecutando;
}t_cpu;

typedef struct{
    int fd_io;
    int id;
    t_tipo_io tipo;
}t_io;

typedef struct{
    int fd_mem;
}t_memory;

typedef struct{
    int pid;
    char* path_archivo;
    int prioridad;
    t_estado estado;
}t_proceso;

typedef struct {
    bool ocupado;
    int pid_duenio;
    char* nombre;
    t_queue* cola_espera;
}t_mutex;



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


#endif