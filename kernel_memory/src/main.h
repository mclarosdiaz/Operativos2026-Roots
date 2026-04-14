#include <inicializador.h>
#include <atender.h>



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
