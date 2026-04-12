#include "cpu.h"
int idCpu;

int main(int argc, char* argv[]) {
    inicializar_logs();
    if(argc < 3)
    {
        log_error(cpu_log,"NO se pasaron los parametros suficientes");
        exit(EXIT_FAILURE);
    }

    char* archivo_config=argv[1];
    char* config=armar_path_completo("/home/utnso/tp-2026-1c-Roots/cpu/src/",archivo_config);
    idCpu=atoi(argv[2]);
    inicializar_cpu(config);

    fd_kernel_scheduler=crear_conexion(IP_KERNEL_SCHEDULER,PUERTO_KERNEL_SCHEDULER);
    fd_kernel_memory=crear_conexion(IP_KERNEL_MEMORY,PUERTO_KERNEL_MEMORY);
    fd_memory_sticks=crear_conexion(IP_MEMORY_STICKS,PUERTO_MEMORY_STICKS);

    pthread_create(&hilo_kernel_scheduler ,NULL, (void *)atender_kernel_scheduler, NULL);
    pthread_detach(hilo_kernel_scheduler);
    pthread_create(&hilo_kernel_memory ,NULL, (void *)atender_kernel_memory, NULL);
    pthread_detach(hilo_kernel_memory);
    pthread_create(&hilo_memory_sticks ,NULL, (void *)atender_memory_sticks, NULL);
    pthread_detach(hilo_memory_sticks);

    return 0;
}
void inicializar_cpu(char* config)
{
    inicializar_config(config);
    log_info(cpu_log,"CPU INICIALIZADO CORRECTAMENTE");
}
void inicializar_config(char* config)
{
    cpu_config = config_create(config);
    if (cpu_config == NULL)
    {
        log_error(cpu_log, "ERROR con el cpu.config");
        exit(EXIT_FAILURE);
    }

    IP_KERNEL_SCHEDULER = config_get_string_value(cpu_config, "IP_MASTER");
    PUERTO_KERNEL_SCHEDULER = config_get_string_value(cpu_config, "PUERTO_MASTER");
    IP_KERNEL_MEMORY = config_get_string_value(cpu_config, "IP_STORAGE");
    PUERTO_KERNEL_MEMORY = config_get_string_value(cpu_config, "PUERTO_STORAGE");
    IP_MEMORY_STICKS = config_get_int_value(cpu_config, "TAM_MEMORIA");
    PUERTO_MEMORY_STICKS = config_get_int_value(cpu_config, "RETARDO_MEMORIA");
    LOG_LEVEL = config_get_string_value(cpu_config,"LOG_LEVEL");
}
void inicializar_logs()
{
    cpu_log = log_create("cpu.log", "CPU_LOG", 1, LOG_LEVEL_INFO);
    if (cpu_log == NULL)
    {
        log_error(cpu_log, "ERROR CON EL LOG DE CPU");
        exit(EXIT_FAILURE);
    }
}
void* atender_kernel_scheduler(void* arg)
{
   //log_info(cpu_log,"## Conexión al Master exitosa. IP: %d, Puerto: %d",atoi(IP_KERNEL_SCHEDULER),atoi(PUERTO_KERNEL_SCHEDULER);
    bool control_key = 1;
    while (control_key)
    {   
        t_paquete* paquete=recibir_paquete(fd_kernel_scheduler);
        
        if (paquete == NULL){
            log_error(cpu_log,"Se recibio un paquete vacio desde KERNEL SCHEDULER");
            exit(EXIT_FAILURE);
        }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
            case MENSAJE:
            { 
                
                break;
            }
            case -1:
                log_error(cpu_log, "DESCONEXIÓN DE KERNEL SCHEDULER");
                control_key = 0;
                break;
            default:
                log_warning(cpu_log, "Operación desconocida de KERNEL SCHEDULER");
                break;
        }
        eliminar_paquete(paquete);
    }
    close(fd_kernel_scheduler);
}
void* atender_kernel_memory(void* arg)
{
    //log_info(cpu_log,"## Conexión al Master exitosa. IP: %d, Puerto: %d",atoi(IP_KERNEL_MEMORY),atoi(PUERTO_KERNEL_MEMORY);
    bool control_key = 1;
    while (control_key)
    {   
        t_paquete* paquete=recibir_paquete(fd_kernel_memory);
        
        if (paquete == NULL){
            log_error(cpu_log,"Se recibio un paquete vacio desde KERNEL SCHEDULER");
            exit(EXIT_FAILURE);
        }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
            case MENSAJE:
            { 
                
                break;
            }
            case -1:
                log_error(cpu_log, "DESCONEXIÓN DE KERNEL SCHEDULER");
                control_key = 0;
                break;
            default:
                log_warning(cpu_log, "Operación desconocida de KERNEL SCHEDULER");
                break;
        }
        eliminar_paquete(paquete);
    }
    close(fd_kernel_memory);
}
void* atender_memory_sticks(void* arg)
{
    //log_info(cpu_log,"## Conexión al Master exitosa. IP: %d, Puerto: %d",atoi(IP_MEMORY_STICKS),atoi(PUERTO_MEMORY_STICKS);
    bool control_key = 1;
    while (control_key)
    {   
        t_paquete* paquete=recibir_paquete(fd_memory_sticks);
        
        if (paquete == NULL){
            log_error(cpu_log,"Se recibio un paquete vacio desde KERNEL SCHEDULER");
            exit(EXIT_FAILURE);
        }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
            case MENSAJE:
            { 
                
                break;
            }
            case -1:
                log_error(cpu_log, "DESCONEXIÓN DE KERNEL SCHEDULER");
                control_key = 0;
                break;
            default:
                log_warning(cpu_log, "Operación desconocida de KERNEL SCHEDULER");
                break;
        }
        eliminar_paquete(paquete);
    }
    close(fd_memory_sticks);
}