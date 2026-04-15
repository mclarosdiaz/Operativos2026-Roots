#include <inicializador.h>


typedef struct
{
    int fd_cliente;
    op_code tipo;
} t_cliente_args;

typedef struct
{
    int fd_cpu;
    int cpu_id;

} t_cpu_cliente;

typedef struct
{
    int fd_ms;
    int ms_id;
    int ms_puerto;
    int tamanio;
    
} t_ms_cliente;

extern t_list* lista_memory_stick;
extern t_list* lista_cpus;

void notificar_cpu_memoria(int fd_cpu){
    t_paquete* paquete = crear_paquete(CPU_MEMORIA_DATA);
    int cantidad = list_size(lista_memory_stick);
    agregar_a_paquete(paquete,&cantidad,sizeof(int));
    int* puertos_ms = malloc(sizeof(int)*cantidad);
    for (int i = 0; i < cantidad; i++)
    {
        t_ms_cliente* ms_aux = list_get(lista_memory_stick,i);
        puertos_ms[i] = atoi(ms_aux->ms_puerto);
    }
    
    agregar_a_paquete(paquete,puertos_ms,sizeof(int)*cantidad);
    enviar_paquete(paquete,fd_cpu);
    eliminar_paquete(paquete);
    free(puertos_ms);
}
void manejar_CPU(int fd_cpu){
    t_cpu_cliente* cpu = malloc(sizeof(t_cpu_cliente));
    cpu->fd = fd_cpu;

    cpu->cpu_id = -1; /revisar si manda cpu

    pthread_mutex_lock(&mutex_lista_cpus);
    list_add(lista_cpus, cpu);
    pthread_mutex_unlock(&mutex_lista_cpus);

    //no estoy seguro como seria con ms entrantes nuevos
    //pero talvez se pueda reutilizar la funcion
    notificar_cpu_memoria(fd_cpu);

    log_info(mem_logger, "CPU conectada fd=%d", fd_cpu);

    while (1)
    {
        t_paquete* paquete = recibir_paquete(fd_cpu);

        if (!paquete)
        {
            log_info(mem_logger, "CPU desconectada fd=%d", fd_cpu);
            break;
        }

        switch (paquete->cod_op)
        {
            case MENSAJE:
                log_info(mem_logger, "Mensaje de CPU");
                break;

            
            default:
                log_warning(mem_logger, "Op desconocida de CPU");
                break;
        }

        eliminar_paquete(paquete);
    }

    pthread_mutex_lock(&mutex_lista_cpus);
    list_remove_element(lista_cpus, cpu);
    pthread_mutex_unlock(&mutex_lista_cpus);

    free(cpu);
    close(fd_cpu);
}

void manejar_memory_stick(int fd_ms){
    t_ms_cliente* ms = malloc(sizeof(t_ms_cliente));
    ms->fd_ms = fd_ms;
    ms->ms_id = -1;


    log_info(mem_logger, "MS conectada fd=%d", fd_ms);

    while (1)
    {
        t_paquete* paquete = recibir_paquete(fd_ms);

        if (!paquete)
        {
            log_info(mem_logger, "MS desconectada fd=%d", fd_ms);
            break;
        }

        switch (paquete->cod_op)
        {
            case MEMORY_STICK_DATA:
            {
                log_info(mem_logger, "DATA INICIAL MS RECIBIDA");
                int desplazamiento = 0;
                int tam_mem =*(int*)extraer_paquete(paquete,&desplazamiento,sizeof(int));
                int puerto_ms =*(int*)extraer_paquete(paquete,&desplazamiento,sizeof(int));

                ms->ms_puerto = puerto_ms;
                ms->tamanio = tam_mem
                ;
                pthread_mutex_lock(&mutex_lista_ms);
                list_add(lista_memory_stick, ms);
                pthread_mutex_unlock(&mutex_lista_ms);
                break;
            }
            default:
                log_warning(mem_logger, "Op desconocida de MS");
                break;
        }

        eliminar_paquete(paquete);
    }

    pthread_mutex_lock(&mutex_lista_ms);
    bool efectivo = list_remove_element(lista_memory_stick, ms);
    pthread_mutex_unlock(&mutex_lista_ms);
    
    if(!efectivo){
        log_warning(mem_logger, "MS fd:%d removido no encontrado",fd_ms);
    }

    free(ms);
    close(fd_ms);
}

void *atender_clientes(void *arg)
{
    t_cliente_args *c_args = (t_cliente_args *)arg;
    int fd_cliente = c_args->fd_cliente;
    op_code tipo_cliente = c_args->tipo;
    free(arg);
    switch (tipo_cliente)
    {
        case CPU:
        {
            //TODO
            manejar_CPU(fd_cliente);
            break;
        }
        case MEMORY_STICK:
        {
            //TODO
            manejar_memory_stick(fd_cliente);
            break;
        }
        case KERNEL_SCHEDULER:
        {
            while (1)
            {
                usleep(1000);
            }
            
            //TODO
            //manejar_KERNEL_SCHEDULER(fd_cliente);
            break;
        }
        case SWAP:
        {
            while (1)
            {
                usleep(1000);
            }
            //TODO
            //manejar_SWAP(fd_cliente);
            break;
        }
        default:
        {
            log_error(mem_logger, "tipo de cliente desconocido");
            close(fd_cliente);
            return NULL;
        }
    }
    return NULL;
}
void *aceptar_conexiones(void *arg)
{

    int fd_servidor = *(int *)arg;
    free(arg);
    log_info(mem_logger, "Iniciando hilo aceptador con fd: %d", fd_servidor);
    while (1)
    {
        int fd_cliente = accept(fd_servidor, NULL, NULL);
        if (fd_cliente == -1)
        {
            log_error(mem_logger, "Error en accept()");
            continue;
        }
        t_paquete *paquete = recibir_paquete(fd_cliente);
        if (!paquete)
        {
            log_error(mem_logger, "Error recibiendo tipo de cliente");
            close(fd_cliente);
            continue;
        }
        t_cliente_args *c_args_aux = malloc(sizeof(t_cliente_args));
        c_args_aux->fd_cliente = fd_cliente;
        c_args_aux->tipo = paquete->cod_op;
        eliminar_paquete(paquete);

        pthread_t hilo_atendedor;
        pthread_create(&hilo_atendedor, NULL, atender_clientes, c_args_aux);
        pthread_detach(hilo_atendedor);
    }
}