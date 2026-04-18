#include "../headers/algoritmos.h"

void FIFO(t_cpu* cpu){
    
    if(!cpu->esta_ocupada){
        //mutex cola ready
        t_proceso* proceso = queue_pop(cola_ready);
        
        mandar_proceso_a_cpu(proceso, cpu->fd_cpu);
        //mutex cola exec
        queue_push(cola_exec, proceso);
    }
    return;
}

void RR(t_cpu* cpu){

}

void mandar_proceso_a_cpu(t_proceso* proceso, t_cpu* cpu){
    t_paquete* paquete = crear_paquete(PROCESO);
    int pid = proceso->pid;
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete,cpu->fd_cpu);
    eliminar_paquete(paquete);

    cpu->esta_ocupada = true;
    proceso->estado = EXEC;
}