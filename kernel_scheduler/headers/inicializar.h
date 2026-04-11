#ifndef INICIALIZAR_H
#define INICIALIZAR_H

#include <commons/log.h>
#include <commons/config.h>
#include <stdlib.h>

extern t_log* kernel_log;
extern t_config* kenrel_config;

extern char* PUERTO_ESCUCHA;
extern char* ALGORITMO_PLANIFICACION;
extern char* LOG_LEVEL;

void inicializar_logs();
void inicializar_configs(char* config);
void inicializar_kernel(char* config);

#endif 