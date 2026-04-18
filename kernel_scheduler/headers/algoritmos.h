#ifndef ALGORITMOS_H
#define ALGORITMOS_H

#include "main.h"
#include "../headers/atender.h"

void FIFO(t_cpu*);
void RR(t_cpu*);
bool hay_memoria(t_proceso*);
void mandar_proceso_a_cpu(t_proceso*, t_cpu*);

#endif