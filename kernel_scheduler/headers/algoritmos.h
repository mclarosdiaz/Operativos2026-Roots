#ifndef ALGORITMOS_H
#define ALGORITMOS_H

#include "main.h"
#include "../headers/atender.h"


void FIFO(t_cpu*);
void RR(t_cpu*);
void CMN(t_cpu*);
void enviar_desalojo_fin_quantum(t_cpu* );
void enviar_desalojo_por_prioridad(t_cpu* );
void mandar_proceso_a_cpu(t_proceso*, t_cpu*);
void FIFO_CMN(t_cpu*, colas_multiNivel*);
void RR_CMN(t_cpu*, colas_multiNivel*);
long long tiempo_actual_ms(void);
bool proceso_esta_en_cola(t_queue *cola, t_proceso *proceso);

#endif