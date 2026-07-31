#ifndef MAIN_H
#define MAIN_H

#include <utils/utils.h>
#include <stdbool.h>
#include "../headers/inicializar.h"

extern t_list* cpus_conectadas;
extern t_list* ios_conectadas;
extern t_list* lista_procesos;
extern t_list* mutex_creados;
extern t_list* lista_colasMulti;
extern t_list* procesos_exec;

extern t_queue* cola_new;
extern t_queue* cola_ready;
extern t_queue* cola_exec;
extern t_queue* cola_block;
extern t_queue* cola_suspBlock;
extern t_queue* cola_suspReady;

extern int fd_server;
extern int fd_memoria;
extern int memoria_disponible;
extern int prioridad;
extern int prioridadVieja;
extern int cpus;
extern int cpusDesalojadas;

extern bool compactacion;

extern char* archivo_config; 
//extern char* archivo_procesoInicial;
extern char* config;

extern t_log* kernel_log;

extern t_config* kernel_config;

extern char* PUERTO_ESCUCHA;
extern char* IP_MEMORIA;
extern char* PUERTO_MEMORIA;
extern char* LOG_LEVEL;
extern char* PLANIFICATION_ALGORITHM;
extern char** QUEUES_ALGORITHMS;
extern int RR_QUANTUM;
extern bool QUEUE_PREEMPTION;
extern double SUSPENSION_TIMEOUT;

extern pthread_mutex_t mutex_lista_cpu;
extern pthread_mutex_t mutex_lista_io;
extern pthread_mutex_t mutex_lista_proceso;
extern pthread_mutex_t mutex_id_io;
extern pthread_mutex_t mutex_pid;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_block;
extern pthread_mutex_t mutex_cola_new;
extern pthread_mutex_t mutex_lista_mutex;
extern pthread_mutex_t mutex_cola_exec;
extern pthread_mutex_t mutex_lista_colasMulti;
extern pthread_mutex_t mutex_procesos_exec;
extern pthread_mutex_t mutex_pedidos;
extern pthread_mutex_t mutex_cola_suspReady;
extern pthread_mutex_t mutex_cola_suspBlock;
extern pthread_mutex_t mutex_flag_cpus;

//extern sem_t sem_espacio_mem;
extern sem_t sem_new;
extern sem_t sem_ready;
extern sem_t esperando_respuesta;
//extern sem_t sem_desuspension;
extern sem_t sem_cola_block;
extern sem_t sem_cpu_libre;
extern sem_t sem_confirmacionMem;
/* extern sem_t espera_FQ; */

extern pthread_t hilo_aceptador;
extern pthread_t hilo_memoria;
extern pthread_t hilo_planiL;
extern pthread_t hilo_planiM;

#endif
