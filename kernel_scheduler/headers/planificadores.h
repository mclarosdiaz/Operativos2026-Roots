#ifndef PLANIFICADORES_H
#define PLANIFICADORES_H

#include "main.h"
#include "../headers/algoritmos.h"
#include "../headers/atender.h"

void plani_largo();
void plani_corto();
void plani_medio();
void planificar_largo();
void planificar_corto();
void planificar_medio();
void enviar_proceso_a_memoria(t_proceso*);
void chequeo_suspension();
char *mostrar_proc(void *elem);
char *mostrar_lista(char *init, t_list *lista, char *(*elemento_printer)(void *));


#endif