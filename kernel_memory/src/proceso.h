#include "segmento.h"

typedef struct
{
    int PID;
    char* path_archivo;
    t_list* tabla_segmento; // Lista[t_segmento]
    t_registrosProcesos* registros;
} t_proceso;

//@brief crea la estructura del segmento genera un error
t_proceso* crear_proceso(int pid,char* archivo,int tam);
//@brief crea la estructura del segmento genera un error
t_registrosProcesos* crear_registroProceso();
//@warning free el proceso borra el objeto y todas sus atributos 
void eliminar_proceso(t_proceso* proceso);
//@brief añade una entrada a la tabla del proceso 
void add_segmento_a(t_proceso *proceso, t_segmento *segmento, int numero_segmento);

//@brief borra el segmento y la entrada y crea un hueco en su lugar 
void libera_segmento(int pid, int id_seg,t_list* lista_proc);
//@brief busca en la lista el proceso segun el pid 
t_proceso* buscar_proceso(t_list* lista_proc, int id_proc);
//@brief lista_proc => lista de procesos en memoria
bool proceso_esta_memoria(t_list* lista_proc, int id_proc);