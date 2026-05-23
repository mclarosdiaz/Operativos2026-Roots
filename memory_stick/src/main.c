#include <main.h>

int fd_kernel_memory;
t_log* mem_stick_log;
t_config* mem_stick_confg;

char* IP_MS;
char* IP_KERNEL_MEMORY;
char* PUERTO_MEMORY;
int MEMORY_DELAY;
char* LOG_LEVEL;

pthread_t hilo_kernel_memory;
pthread_t hilo_conectar_cpu;

void inicializar_configs();
void inicializar_logs();
void inicializar_memory_stick();
void* atender_kernel_memory();
void* atender_cpu(void *arg);

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: ./bin/memory_stick [Archivo Config] [Tamaño]\n");
        exit(EXIT_FAILURE);
    }
    
    char *archivo_config = argv[1];
    char *config = armar_path_completo("/home/utnso/tp-2026-1c-Roots/memory_stick/config", archivo_config);
    int tam_memoria = atoi(argv[2]);

    inicializar_memory_stick(config);

    fd_kernel_memory = crear_conexion(IP_KERNEL_MEMORY,PUERTO_MEMORY);
    t_paquete* paquete= crear_paquete(MEMORY_STICK); 
    int hola=1;
    agregar_a_paquete(paquete,&hola,sizeof(int));
    enviar_paquete(paquete,fd_kernel_memory);
    eliminar_paquete(paquete); 

    int fd_servidor = iniciar_servidor_dinamico();
    int puerto_real = obtener_puerto_asignado(fd_servidor);

    t_paquete* paquete_2 = crear_paquete(MEMORY_STICK_DATA);
    agregar_a_paquete(paquete_2, &tam_memoria, sizeof(int));   
    agregar_a_paquete(paquete_2, &puerto_real, sizeof(int));   
    enviar_paquete(paquete_2,fd_kernel_memory);
    eliminar_paquete(paquete_2); 

    log_info(mem_stick_log, "Mande ident a Kernel_mem");

    pthread_create(&hilo_kernel_memory, NULL, (void *)atender_kernel_memory, NULL);
    pthread_detach(hilo_kernel_memory);
    log_warning(mem_stick_log,"SOY 54");
    while (1)
    {
        int fd_cliente = accept(fd_servidor, NULL, NULL);
        if (fd_cliente == -1)
        {
            log_error(mem_stick_log, "Error en accept()");
            continue;
        }
        int *fd_ptr = malloc(sizeof(int));
        *fd_ptr = fd_cliente;
    
        pthread_create(&hilo_conectar_cpu, NULL, (void *)atender_cpu, fd_ptr);
        pthread_join(hilo_conectar_cpu, NULL);
    }
    

    printf("El SO asignó el puerto: %d\n", puerto_real);
    return 0;
    
}
void* atender_cpu(void *arg){
    int fd_cpu = *(int *)arg;
    free(arg);
    log_info(mem_stick_log, "Iniciando hilo aceptador con fd: %d", fd_cpu);
    log_info(mem_stick_log,"## Conexión al cpu exitosa.");
    bool control_key = 1;
    while (control_key)
    {   
        t_paquete* paquete=recibir_paquete(fd_cpu);
        log_info(mem_stick_log,"hola recibi paqute");
        if (paquete == NULL){
            log_error(mem_stick_log,"Se recibio un paquete vacio desde CPU X");
            abort();
        }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
            case PAQUETE:
            { 
                break;
            }
            default:
                log_warning(mem_stick_log, "Operación desconocida de CPU X %d",cod_op);
                break;
        }
    }
    close(fd_cpu);
}
void* atender_kernel_memory(){
    log_info(mem_stick_log,"## Conexión al Kernel Memory exitosa. IP: %d, Puerto: %d",atoi(IP_KERNEL_MEMORY),atoi(PUERTO_MEMORY));
    bool control_key = 1;
    while (control_key)
    {   
        t_paquete* paquete=recibir_paquete(fd_kernel_memory);
        log_info(mem_stick_log,"hola recibi paqute");
        if (paquete == NULL){
            log_error(mem_stick_log,"Se recibio un paquete vacio desde KERNEL");
            abort();
        }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
            case PAQUETE:
            { 
                break;
            }
            default:
                log_warning(mem_stick_log, "Operación desconocida de KERNEL");
                break;
        }
    }
    close(fd_kernel_memory);
}

void inicializar_memory_stick(char* confg_path){
    inicializar_configs(confg_path);
    inicializar_logs();
    
    log_info(mem_stick_log,"MEMORY stick ON");
}
void inicializar_configs(char* path){
    mem_stick_confg = config_create(path);
    if (mem_stick_confg  == NULL){
        printf("ERROR con el memory.config");
        abort();
    }

    IP_MS = config_get_string_value(mem_stick_confg,"IP_MS");
    MEMORY_DELAY = config_get_int_value(mem_stick_confg,"MEMORY_DELAY");
    LOG_LEVEL = config_get_string_value(mem_stick_confg,"LOG_LEVEL");
    PUERTO_MEMORY = config_get_string_value(mem_stick_confg,"PUERTO_MEMORY");
    IP_KERNEL_MEMORY = config_get_string_value(mem_stick_confg,"IP_KERNEL_MEMORY");
    
}
void inicializar_logs(){
    mem_stick_log = log_create("MS.log","Memory_Stick",1,LOG_LEVEL_INFO);
    if (mem_stick_log  == NULL){
        printf("ERROR con el memory.log");
        abort();
    }
}