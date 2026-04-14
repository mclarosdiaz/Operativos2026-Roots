#include "cpu.h"
int idCpu;

int cantidad_memorias = 0;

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
    enviar_id();

    char* puertos[] = {"8001", "8002", "8003"};
    int cantidad = 3;//REEMPLAZAR CUANDO GONZA ME DIGA COMO MANDA EL ARRAY

    conectar_memorias(IP_MEMORY_STICKS, puertos, cantidad);

    log_info(cpu_log,"Empezando el ciclo de instruccion");
    ciclo_de_instruccion();

    return 0;
}
void ciclo_de_instruccion()
{
    fetch();
    decode_and_execute();
    check_interrupt();
}
void fetch(int PC)
{
    pedir_instruccion_a_kernel_memory(PC);
}
void pedir_instruccion_a_kernel_memory(int PC)
{
    t_paquete* paquete=crear_paquete(INSTRUCCION);
    agragar_a_paquete(paquete,&PC,sizeof(int));
    enviar_paquete(paquete,fd_kernel_memory);
    eliminar_paquete(paquete);
    log_info(cpu_log,"LE PEDI A MEMORIA LA INSTRUCCION DE PC %d",PC);
}
void decode_and_execute(char* instruccion,registrosProcesos* r)
{
    char *token = strtok(instruccion, " ");
    log_info(cpu_log, "## Query <%d>: FETCH - Program Counter: <%d> - <%s>", q->id, q->pc, token);
    if (token == NULL)
    {
        log_error(cpu_log, "NO se pudo separar la instruccion");
        exit(EXIT_FAILURE);
    }
    if (token=="NOOP")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
    else if(token=="SET")
    {
        char* primerOperador=strtok(NULL," ");
        char* segundoOperador=strtok(NULL," ");
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="MOV_IN")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="MOV_OUT")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="SUM")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="SUB")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="JNZ")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="COPY_MEM")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="MUTEX_CREATE")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="MUTEX_LOCK")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="MUTEX_UNLOCK")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="MEM_ALLOC")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="MEM_FREE")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="SLEEP")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="STDOUT")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="STDIN")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="INIT_PROC")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
     else if(token=="EXIT")
    {
        log_info(cpu_log,"## PID: %d - Ejecutando: %s ",r->PID,token);
    }
    else{
        log_error(cpu_log,"INSTRUCCION DESCONOCIDA");
     }



}
void enviar_id()
{
    t_paquete* paquete=crear_paquete(ID);
    agregar_a_paquete(paquete,&idCpu,sizeof(int));
    enviar_paquete(paquete,fd_kernel_scheduler);
    eliminar_paquete(paquete);
    log_info(cpu_log,"Envie ID a KERNEL SCHEDULER");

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
    //PUERTO_MEMORY_STICKS = config_get_int_value(cpu_config, "RETARDO_MEMORIA");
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
void conectar_memorias(char* ip, char** puertos, int cantidad)
{
    cantidad_memorias = 0;

    for(int i = 0; i < cantidad; i++)
    {
        int fd = crear_conexion(ip, puertos[i]);

        if(fd == -1)
        {
            log_error(cpu_log, "No se pudo conectar a memoria en puerto %s", puertos[i]);
            continue;
        }

        fds_memorias[cantidad_memorias] = fd;

        pthread_create(&hilos_memorias[cantidad_memorias], NULL, atender_memory_stick, &fds_memorias[cantidad_memorias]);
        pthread_detach(hilos_memorias[cantidad_memorias]);

        log_info(cpu_log, "Conectado a memoria %s:%s", ip, puertos[i]);

        cantidad_memorias++;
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
            log_error(cpu_log,"Se recibio un paquete vacio desde KERNEL MEMORY");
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
                log_error(cpu_log, "DESCONEXIÓN DE KERNEL MEMORY");
                control_key = 0;
                break;
            default:
                log_warning(cpu_log, "Operación desconocida de KERNEL MEMORY");
                break;
        }
        eliminar_paquete(paquete);
    }
    close(fd_kernel_memory);
}
void* atender_memory_stick(void* arg)
{
    int* fd_ptr = (int*) arg;
    int fd = *fd_ptr;

    while(1)
    {
        t_paquete* paquete = recibir_paquete(fd);

        if(paquete == NULL)
        {
            log_error(cpu_log, "Memoria desconectada (fd=%d)", fd);

            close(fd);
            *fd_ptr = -1;

            pthread_exit(NULL);
        }

        switch(paquete->cod_op)
        {
            case MENSAJE:
                break;

            case -1:
                log_error(cpu_log, "Desconexión de memoria (fd=%d)", fd);

                close(fd);
                *fd_ptr = -1;

                pthread_exit(NULL);

            default:
                log_warning(cpu_log, "Operación desconocida de MEMORY");
                break;
        }

        eliminar_paquete(paquete);
    }

    return NULL;
}