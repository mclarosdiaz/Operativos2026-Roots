#include "../headers/planificadores.h"
#include "../headers/atender.h"

void plani_largo(){
    if(!queue_is_empty){
    //mutex cola new
    int proceso = queue_pop(cola_new);
    //mutex cola ready
    queue_push(proceso, cola_ready);
    }
}

void plani_corto(){

}