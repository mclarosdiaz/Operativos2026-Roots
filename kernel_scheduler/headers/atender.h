#ifndef ATENDER_H
#define ATENDER_H

#include "main.h"

typedef enum {
    IO_SLEEP = 1,
    IO_STDIN = 2,
    IO_STDOUT = 3
}t_tipo_io;

typedef struct{
    int fd_cpu;
    int id;
    bool esta_ocupada;
    int procesoEjecutando;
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
    int pc;
    char* path_archivo;
    int prioridad;
}t_proceso;

void* atender_cpu(void*);
void* atender_io(void*);
void* atender_memory(void*);
void aceptar_conexiones_cpu(int);
void aceptar_conexiones_io(int);
void* aceptar_conexiones(void*);
int id_io();
void enviar_desalojo_total(t_paquete*, t_list*);
void finalizar_kernel();
void deserializar_path_y_prioridad(t_paquete*, int*, char**, int*);
t_proceso* crear_proceso(char*);


#endif