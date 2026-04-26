#include "main.h"

typedef struct
{
    int numero_segmento;
    t_segmento* segmento;
} t_entrada_segmento;


typedef struct{
    int inicio;
    int tamanio;
    int limite;
} t_hueco; 

typedef struct
{
    int base_global;
    int tamanio;
    int limite;
} t_segmento;

//@brief crea la estructura del segmento genera un error
t_segmento* crear_segmento(int inicio,int tamanio);
//@brief crea la estructura del hueco o genera un error
t_hueco* crear_hueco(int dir_inicio,int tamanio);
//@brief crea la estructura de la entrada de tabla de segmento o genera un error
t_entrada_segmento* crear_entrada_segmento(int numero,t_segmento* segmento);
//@brief borra el segmento y la entrada y crea un hueco en su lugar 
void libera_segmento(int pid,int n_segmento);
//@warning free la entrada segmento borra el objeto y todas sus atributos 
void eliminar_entrada_segmento(t_entrada_segmento* entrada);
//@brief añade un hueco a la lista global
void add_nuevo_hueco(int dir_inicio,int tamanio);

/**
	* @brief busca el mejor hueco si los hay segun el criterio_algoritmo()
	* @return el hueco o null, si es null se debe solicitar compactacion o error
*/
t_hueco* buscar_hueco(int tamanio_segmento_nuevo);
bool criterio_algoritmo(t_segmento* segmento_nuevo, t_hueco* best_hueco, t_hueco* hueco_actual);

//@brief añl
t_entrada_segmento* buscar_segmento(t_lista* tabla_proc, int id_seg);

//@TODO
void mergear_huecos();