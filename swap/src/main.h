#ifndef MAIN_H_
#define MAIN_H_

#include<utils/utils.h>

typedef struct {
    int fd_memoria;
}t_memoria;

extern pthread_t hilo_swap;

void iniciar_logger();
void iniciar_config(char*);
void iniciar_swap(char*);
void* atender_memoria(void*);

#endif 