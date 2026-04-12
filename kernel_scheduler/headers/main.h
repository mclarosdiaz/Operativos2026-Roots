#ifndef MAIN_H
#define MAIN_H

#include <commons/collections/list.h>
#include <commons/config.h>
#include <commons/log.h>
#include <stdlib.h>
#include <stdbool.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/socket.h> 

extern t_list* cpus_conectadas;
extern t_list* ios_conectadas;

extern int fd_server;
extern int fd_memoria;

extern t_log* kernel_log;

extern t_config* kenrel_config;

extern char* PUERTO_ESCUCHA;
extern char* IP_MEMORIA;
extern char* PUERTO_MEMORIA;
extern char* LOG_LEVEL;
extern char* PLANIFICATION_ALGORITHM;
extern char* QUEUES_ALGORITHMS;
extern int RR_QUANTUM;
extern bool QUEUE_PREEMPTION;
extern double SUSPENSION_TIMEOUT;

extern pthread_mutex_t mutex_lista_cpu;
extern pthread_mutex_t mutex_lista_io;
extern pthread_mutex_t mutex_id_io;
extern pthread_t hilo_aceptador;

#endif 