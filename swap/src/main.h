#ifndef MAIN_H_
#define MAIN_H_

#include<utils/utils.h>

extern t_log* swap_log;
extern t_config* swap_config;
extern int fd_memoria;
extern char* LOG_LEVEL;
extern char* SWAP_FILE_PATH;
extern int SWAP_FILE_SIZE;
extern int BLOCK_SIZE;
extern char* IP_MEMORIA;
extern char* PUERTO_MEMORIA;

extern pthread_mutex_t mutex_swap;

void iniciar_logger();
void iniciar_config(char*);
void iniciar_swap(char*);
void* atender_memoria(void*);
bool escribir_bloque(int numero_bloque,const void* contenido,int tamanio);
void* leer_bloque(int numero_bloque);

#endif