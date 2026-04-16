#include "cpu.h"
int idCpu;
char** puertos;
int cantidad_puertos;
int cantidad_memorias = 0;
sem_t sem_puertos;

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
    int tipo = 1;
    if (send(fd_kernel_scheduler, &tipo, sizeof(int), 0) <= 0)
    {
        log_error(cpu_log, "Error al enviar tipo al kernel");
        exit(EXIT_FAILURE);
    }
    enviar_id();
    fd_kernel_memory=crear_conexion(IP_KERNEL_MEMORY,PUERTO_KERNEL_MEMORY);
    t_paquete* paquete=crear_paquete(CPU);
    int hola=1;
    agregar_a_paquete(paquete,&hola,sizeof(int));
    enviar_paquete(paquete,fd_kernel_memory);
    eliminar_paquete(paquete);
    log_info(cpu_log,"PASE CREAR CONEXION KERNEL MEMORY");
 

    pthread_create(&hilo_kernel_scheduler ,NULL, (void *)atender_kernel_scheduler, NULL);
    pthread_detach(hilo_kernel_scheduler);
    
    pthread_create(&hilo_kernel_memory ,NULL, (void *)atender_kernel_memory, NULL);
    pthread_detach(hilo_kernel_memory);
    log_info(cpu_log,"ESPERANDO QUE ME ACTIVEN EL SEMAFORO");
    sem_wait(&sem_puertos);
    log_info(cpu_log,"pase semaforo");
    conectar_memorias(IP_MEMORY_STICKS, puertos, cantidad_puertos);

    pause();
    return 0;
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
    cantidad_puertos=0;
    sem_init(&sem_puertos,0,0);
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

    IP_KERNEL_SCHEDULER = config_get_string_value(cpu_config, "IP_KERNEL_SCHEDULER");
    PUERTO_KERNEL_SCHEDULER = config_get_string_value(cpu_config, "PUERTO_KERNEL_SCHEDULER");
    IP_KERNEL_MEMORY = config_get_string_value(cpu_config, "IP_KERNEL_MEMORY");
    PUERTO_KERNEL_MEMORY = config_get_string_value(cpu_config, "PUERTO_KERNEL_MEMORY");
    IP_MEMORY_STICKS = config_get_string_value(cpu_config,"IP_MEMORY_STICKS");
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
    log_info(cpu_log,"cantidad del array es %d", cantidad);
    for(int i = 0; i < cantidad; i++)
    {
        int fd = crear_conexion(ip, puertos[i]);
        log_info(cpu_log, "Conectado a memoria %s:%s", ip, puertos[i]);
        if(fd == -1)
        {
            log_error(cpu_log, "No se pudo conectar a memoria en puerto %s", puertos[i]);
            continue;
        }

        fds_memorias[cantidad_memorias] = fd;
        int* fd_ptr = malloc(sizeof(int));
        *fd_ptr = fd;

        pthread_create(&hilos_memorias[cantidad_memorias], NULL, atender_memory_stick, fd_ptr);
        pthread_detach(hilos_memorias[cantidad_memorias]);


        

        cantidad_memorias++;
    }
}
void* atender_kernel_scheduler(void* arg)
{
    log_info(cpu_log,"## Conexión al Kernel_scheduler exitosa. IP: %d, Puerto: %d",atoi(IP_KERNEL_SCHEDULER),atoi(PUERTO_KERNEL_SCHEDULER));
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
    log_info(cpu_log,"## Conexión al Kernel_Memory exitosa. IP: %d, Puerto: %d",atoi(IP_KERNEL_MEMORY),atoi(PUERTO_KERNEL_MEMORY));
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
            case CPU_MEMORIA_DATA:
            {
                int* desplazamiento=0;
                int* puntero_a_int=extraer_paquete(paquete,&desplazamiento,sizeof(int));
                cantidad_puertos= *puntero_a_int;
                int puertoAux[cantidad_puertos];
                for(int i=0;i<cantidad_puertos;i++)
                {
                    int* puntero_aux=extraer_paquete(paquete,&desplazamiento,sizeof(int));
                    puertoAux[i]=*puntero_aux;
                }
                int_array_a_string_array(puertoAux,cantidad_puertos);
                sem_post(&sem_puertos);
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
void int_array_a_string_array(int* array, int cantidad) {
    puertos = malloc(sizeof(char*) * cantidad);

    for (int i = 0; i < cantidad; i++) {
        // Reservo espacio suficiente para un int como string
        // (hasta 11 chars para int + '\0')
        puertos[i] = malloc(12);

        sprintf(puertos[i], "%d", array[i]);
    }

}
void* atender_memory_stick(void* arg)
{
    int fd = *(int*) arg;
    free(arg);

    log_info(cpu_log,"ME CONECTE A MEMORY STICK CON FD: %d",fd);

    while(1)
    {
        t_paquete* paquete = recibir_paquete(fd);

        if(paquete == NULL)
        {
            log_error(cpu_log, "Memoria desconectada (fd=%d)", fd);
            close(fd);
            pthread_exit(NULL);
        }

        switch(paquete->cod_op)
        {
            case MENSAJE:
                break;

            case -1:
                log_error(cpu_log, "Desconexión de memoria (fd=%d)", fd);
                close(fd);
                pthread_exit(NULL);

            default:
                log_warning(cpu_log, "Operación desconocida de MEMORY");
                break;
        }

        eliminar_paquete(paquete);
    }
}