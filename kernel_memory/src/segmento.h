#include "main.h"
#include <commons/collections/list.h>

//@brief limite = base+tamanio-1, por el 0 incluido
typedef struct
{
    int base;
    int tamanio;
    int limite;
} t_segmento;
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


//@brief crea la estructura del segmento genera un error
t_segmento* crear_segmento(int inicio,int tamanio);
//@brief crea la estructura del hueco o genera un error
t_hueco* crear_hueco(int dir_inicio,int tamanio);
//@brief crea la estructura de la entrada de tabla de segmento o genera un error
t_entrada_segmento* crear_entrada_segmento(int numero,t_segmento* segmento);

//@warning free la entrada segmento borra el objeto y todas sus atributos 
void eliminar_entrada_segmento(t_entrada_segmento* entrada);
//@brief añade un hueco a la lista global
void add_nuevo_hueco(int dir_inicio,int tamanio);

/**
	* @brief busca el mejor hueco si los hay segun el criterio_algoritmo()
	* @return el hueco o null, si es null se debe solicitar compactacion o error
*/
t_hueco* buscar_hueco(int tamanio_segmento_nuevo);
bool criterio_algoritmo(int tamanio_segmento_nuevo, t_hueco* best_hueco, t_hueco* hueco_actual);

/**
    * @brief la entrada del proc segun el n_sgmento
    * @return la entrada o null
*/
t_entrada_segmento* buscar_segmento(t_list* tabla_proc, int id_seg);
//@brief reduce el tamaño del hueco o lo elimina de la lista
void ajustar_hueco(t_hueco* hueco, int tamanio);
//@TODO
void mergear_huecos();
