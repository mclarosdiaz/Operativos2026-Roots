#include "utils/utils.h"

extern int fd_server;

extern char *PUERTO_ESCUCHA;
extern char *LOG_LEVEL;
extern int SEGMENT_MAX_SIZE;
extern int *COMPACTION_DELAY;
extern int *INSTRUCTION_DELAY;
extern char *ALLOCATION_STRATEGY;
extern char *SCRIPTS_BASEPATH;
extern t_log *mem_logger;
extern t_log *logex;
extern t_config *mem_config;

extern void* buffer_lectura;
extern pthread_mutex_t mutex_buffer_lectura; 

extern int MEMORIA_TOTAL;
extern pthread_mutex_t mutex_memoria_total; 

extern int FD_KS;
extern int FD_SWAP;

extern t_list* lista_procesos_memoria;
extern t_list* lista_huecos;
extern t_list* lista_memory_stick;
extern t_list* lista_cpus;

extern pthread_mutex_t mutex_lista_procesos_memoria;
extern pthread_mutex_t mutex_lista_huecos;
extern pthread_mutex_t mutex_lista_cpus;
extern pthread_mutex_t mutex_lista_ms; 

typedef struct {
    int id;
    void* buffer;
    sem_t sem_fin;
    pthread_mutex_t lock;
} t_request;

extern t_list* requests_en_curso;
extern pthread_mutex_t mutex_id;
extern pthread_mutex_t mutex_requests;
extern int next_request_id;