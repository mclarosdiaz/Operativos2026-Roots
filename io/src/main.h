#ifndef MAIN_H_
#define MAIN_H_

#include<utils/utils.h>

/* typedef struct{
    int fd_kernel;
}t_kernel; */

typedef enum {
    IO_SLEEP = 1,
    IO_STDIN = 2,
    IO_STDOUT = 3
}t_tipo;

extern pthread_t hilo_io;

void iniciar_logger();
void iniciar_config(char*);
void iniciar_io(char*);
t_tipo convertir_char_a_tipo (char*);
void* atender_kernel(void*);
#endif 