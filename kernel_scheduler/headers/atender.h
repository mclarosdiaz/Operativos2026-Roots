#ifndef ATENDER_H
#define ATENDER_H

#include "main.h"
#include "inicializar.h"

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
void aceptar_conexiones_cpu(int);
void aceptar_conexiones_io(int);
void* aceptar_conexiones(void*);
int id_io();
int deseralizar_int(t_paquete* );

#endif