#include "proceso.h"

t_proceso* crear_proceso(int pid,char* archivo){
    t_proceso* proc = malloc(sizeof(t_proceso));
    if(!proc){
        log_error(mem_logger,"no ha memoria disponible para crear mallc proc");
        abort(); 
    }
    proc->PID = pid;
    
    proc->path_archivo = malloc(sizeof(char)*strlen(archivo)+1);
    if(!proc->path_archivo){
        log_error(mem_logger,"no ha memoria disponible para crear mallc procpath");
        abort(); 
    }
    strcpy(archivo,proc->path_archivo);

    proc->tabla_segmento = list_create();

    proc->registros = crear_registroProceso();

    return proc;
}

t_registrosProcesos* crear_registroProceso(){
    t_registrosProcesos* regx = malloc(sizeof(t_registrosProcesos));
    if(!regx){
        log_error(mem_logger,"no ha memoria disponible para crear mallc regx");
        abort(); 
    } 
    regx->ax  = 0;
    regx->bx  = 0;
    regx->cx  = 0;
    regx->dx  = 0;
    regx->eax  = 0;
    regx->ebx  = 0;
    regx->ecx  = 0;
    regx->edx  = 0;
    regx->SI  = 0;
    regx->DI  = 0;
    return regx;
}

void add_segmento_to(t_proceso* proceso,t_segmento* segmento){
    int numero_segmento = list_size(proceso->tabla_segmento);
    t_entrada_segmento* entrada = crear_entrada_segmento(numero_segmento,segmento)
    list_add(proceso->tabla_segmento,entrada);
}