#include "../headers/algoritmos.h"

void FIFO(t_cpu* cpu){
    
    if(!queue_is_empty(cola_ready) && !cpu->esta_ocupada){
        //mutex cola ready
        t_proceso* proceso = queue_pop(cola_ready);
        
        mandar_proceso_a_cpu(proceso, cpu->fd_cpu);
        //mutex cola exec
        queue_push(cola_exec, proceso);
    }
    return;
}

void RR(t_cpu* cpu){
    if(cpu->esta_ocupada != false){
        double tiempo = difftime(time(NULL), cpu->tiempo_ejecutando);
        if(tiempo >= RR_QUANTUM){
            enviar_desalojo_fin_quantum(cpu);
            cpu->tiempo_ejecutando = 0;
            cpu->esta_ocupada = false;
            for(int j = 0; j < sizeof(lista_procesos); j++){
                t_proceso* proceso = list_get(lista_procesos, j);
                if(proceso->pid == cpu->procesoEjecutando){
                    //mutex cola_exec
                    sacar_proceso_por_pid(proceso->pid, cola_exec);
                    proceso->estado = READY;
                    //mutex cola ready
                    queue_push(proceso, cola_ready);
                }
            }
        }
    }else if(!queue_is_empty(cola_ready)){
        //mutex cola ready
        t_proceso* proceso = queue_pop(cola_ready);

        mandar_proceso_a_cpu(proceso, cpu->fd_cpu);
        //mutex cola exec
        queue_push(proceso, cola_exec);
    }
}


void mandar_proceso_a_cpu(t_proceso* proceso, t_cpu* cpu){
    t_paquete* paquete = crear_paquete(PROCESO);
    int pid = proceso->pid;
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete,cpu->fd_cpu);
    eliminar_paquete(paquete);

    cpu->tiempo_ejecutando = time(NULL);
    cpu->esta_ocupada = true;
    proceso->estado = EXEC;
    cpu->procesoEjecutando = proceso->pid;
}

void enviar_desalojo_fin_quantum(t_cpu* cpu){
    t_paquete* paquete = crear_paquete(FIN_QUANTUM);
    int valor =1;
    agregar_a_paquete(paquete, &valor, sizeof(int));
    enviar_paquete(paquete, cpu->fd_cpu);
    eliminar_paquete(paquete);
}