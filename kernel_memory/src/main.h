#include "utils/utils.h"

extern int fd_server;
extern char *PUERTO_ESCUCHA;
extern char *LOG_LEVEL;
extern int SEGMENT_MAX_SIZE;
extern int COMPACTION_DELAY;
extern int INSTRUCTION_DELAY;
extern char *ALLOCATION_STRATEGY;
extern char *SCRIPTS_BASEPATH;
extern t_log *mem_logger;
extern t_log *logex;
extern t_config *mem_config;
extern void* buffer_lectura;
extern pthread_mutex_t mutex_buffer_lectura; 
extern int tamanioCompactacion;
extern int pidCompactacion;
extern int idSegmentoCompactacion;
extern bool compactacion_por_suspencion;
extern bool EN_FUNCIONAMIENTO;

extern int BLOCK_SIZE;
extern int SWAP_SIZE;
extern int MEMORIA_TOTAL;
extern pthread_mutex_t mutex_memoria_total; 
extern pthread_mutex_t mutex_compactacion; 

extern int FD_KS;
extern int FD_SWAP;

extern sem_t sem_desuspender;
extern sem_t sem_kill;
 
extern sem_t sem_desuspender_compactacion;

extern t_list* lista_procesos_memoria;
extern t_list* lista_huecos;
extern t_list* lista_memory_stick;
extern t_list* lista_cpus;
extern t_list* lista_bloques;//list[t_bloque_swap]
extern t_list* lista_procesos_suspendidos;//list[t_proceso]

extern pthread_mutex_t mutex_lista_procesos_memoria;
extern pthread_mutex_t mutex_lista_huecos;
extern pthread_mutex_t mutex_lista_cpus;
extern pthread_mutex_t mutex_lista_ms; 
extern pthread_mutex_t mutex_lista_procesos_suspendidos;
extern pthread_mutex_t mutex_lista_bloques;


extern t_list* requests_en_curso;

extern pthread_mutex_t mutex_requests;

extern sem_t sem_respuesta_kernel;
