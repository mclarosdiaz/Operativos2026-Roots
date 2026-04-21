#include "segmento.h"

typedef struct
{
    int PID;
    char* path_archivo;
    t_list* tabla_segmento; // Lista[t_entrada_segmento]
    t_registrosProcesos* registros;
} t_proceso;

t_proceso* crear_proceso(int pid,char* archivo);
t_registrosProcesos* crear_registroProceso();
void eliminar_proceso(t_proceso* proceso);
void add_segmento_to(t_proceso* proceso,t_segmento* segmento);