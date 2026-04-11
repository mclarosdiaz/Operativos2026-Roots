#ifndef ATENDER_H
#define ATENDER_H

#include <stdbool.h>

typedef struct{
    int fd_cpu;
    int id;
    bool esta_ocupada;
    int procesoEjecutando;
}t_cpu;

typedef struct{
    int fd_io;
    int id;
}t_io;

void* atender_cpu(void*);
void* atender_io(void*);
void* aceptar_conexiones_cpu(void*);
void* aceptar_conexiones_io(void*);

#endif