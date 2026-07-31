#include <main.h>

int fd_kernel_memory;
t_log *mem_stick_log;
t_config *mem_stick_confg;

char *IP_MS;
char *IP_KERNEL_MEMORY;
char *PUERTO_MEMORY;
int MEMORY_DELAY;
char *LOG_LEVEL;

pthread_t hilo_kernel_memory;
pthread_t hilo_conectar_cpu;

void *memoria_usuario;
uint32_t tamanio_memoria_usuario;

pthread_mutex_t mutex_memoria_usuario =
    PTHREAD_MUTEX_INITIALIZER;

void inicializar_configs();
void inicializar_logs();
void inicializar_memory_stick();
void *atender_kernel_memory();
void *atender_cpu(void *arg);
bool rango_valido_memory_stick(int offset_ms, int size);
bool escribir_memory_stick(int offset_ms, void *datos, int size);
void *leer_memory_stick(int offset_ms, int size);
void procesar_my_write(t_paquete *paquete, int fd_cpu);
void procesar_ms_read(t_paquete *paquete, int fd_cpu);
void procesar_kernel_ms_write(t_paquete *paquete);
void procesar_kernel_ms_read(t_paquete *paquete);
void finalizar_memory_stick(void);

int main(int argc, char *argv[])
{
    if (argc != 3)
    {
        fprintf(stderr, "Uso: ./bin/memory_stick [Archivo Config] [Tamaño]\n");
        exit(EXIT_FAILURE);
    }

    char *archivo_config = argv[1];
    char *config = armar_path_completo("/home/utnso/so-deploy/so-deploy/tp-2026-1c-Roots/memory_stick/config", archivo_config);
    int tam_memoria = atoi(argv[2]);

    inicializar_memory_stick(config);

    free(config);

    tamanio_memoria_usuario = (uint32_t)tam_memoria;

    memoria_usuario = malloc(tamanio_memoria_usuario);

    if (memoria_usuario == NULL)
    {
        log_error(mem_stick_log, "No se pudo reservar memoria del Memory Stick");
        exit(EXIT_FAILURE);
    }
    memset(memoria_usuario, 0, tamanio_memoria_usuario);

    fd_kernel_memory = crear_conexion(IP_KERNEL_MEMORY, PUERTO_MEMORY);
    t_paquete *paquete = crear_paquete(MEMORY_STICK);
    int hola = 1;
    agregar_a_paquete(paquete, &hola, sizeof(int));
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);

    int fd_servidor = iniciar_servidor_dinamico();
    int puerto_real = obtener_puerto_asignado(fd_servidor);

    t_paquete *paquete_2 = crear_paquete(MEMORY_STICK_DATA);
    agregar_a_paquete(paquete_2, &tam_memoria, sizeof(int));
    agregar_a_paquete(paquete_2, &puerto_real, sizeof(int));
    enviar_paquete(paquete_2, fd_kernel_memory);
    eliminar_paquete(paquete_2);

    log_info(mem_stick_log, "Mande ident a Kernel_mem my puerto es %d", puerto_real);

    pthread_create(&hilo_kernel_memory, NULL, (void *)atender_kernel_memory, NULL);
    pthread_detach(hilo_kernel_memory);
    log_warning(mem_stick_log, "SOY 54");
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

        if (pthread_create(&hilo_conectar_cpu, NULL,atender_cpu, fd_ptr) != 0){
        free(fd_ptr);
        close(fd_cliente);
        }else{
         pthread_detach(hilo_conectar_cpu);
        }
    }
    close(fd_servidor);
    config_destroy(mem_stick_confg);
    log_destroy(mem_stick_log);
    printf("El SO asignó el puerto: %d\n", puerto_real);
    return 0;
}

void *atender_cpu(void *arg)
{
    int fd_cpu = *(int *)arg;
    free(arg);
    log_info(mem_stick_log, "Iniciando hilo aceptador con fd: %d", fd_cpu);
    // log_info(mem_stick_log, "## Conexión al cpu exitosa.");
    bool control_key = 1;
    while (control_key)
    {
        t_paquete *paquete = recibir_paquete(fd_cpu);
        log_info(mem_stick_log, "hola recibi paqute");
        if (paquete == NULL)
        {
            log_warning(mem_stick_log,
                        "CPU desconectada. FD: %d", fd_cpu);
            break;
        }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
        case ID:
        {
            int des = 0;

            int *id_ptr =extraer_paquete(paquete,&des,sizeof(int));
            int id = *id_ptr;
            free(id_ptr);

            log_info(
                mem_stick_log,
                "## CPU %d Conectada",
                id);

            break;
        }
        case MY_WRITE:
        {
            procesar_my_write(paquete, fd_cpu);
            break;
        }
        case MOVE_OUT:
        {
            procesar_my_write(paquete, fd_cpu);
            break;
        }
        case MOVE_IN:
        {
            procesar_ms_read(paquete, fd_cpu);
            break;
        }
        default:
        {
            log_warning(mem_stick_log, "Operación desconocida de CPU X %d", cod_op);

            enviar_ms_error(fd_cpu, -1);
            break;
        }
        }

        eliminar_paquete(paquete);
    }
    close(fd_cpu);
    return NULL;
}
void *atender_kernel_memory()
{
    log_info(mem_stick_log, "## Conectado a Kernel Memory");
    bool control_key = 1;
    while (control_key)
    {
        t_paquete *paquete = recibir_paquete(fd_kernel_memory);
        log_info(mem_stick_log, "hola recibi paqute");
    if (paquete == NULL)
     {
       log_error(
        mem_stick_log,
        "Se recibio un paquete vacio desde Kernel Memory");

        finalizar_memory_stick();
       return NULL;
      }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
        case MS_WRITE:
        {
            log_info(mem_stick_log, "estoy en MS_write");
            procesar_kernel_ms_write(paquete);
            break;
        }
        case MS_READ:
        {
            log_info(mem_stick_log, "estoy en MS_READ");
            procesar_kernel_ms_read(paquete);
            break;
        }
        default:
            log_warning(
                mem_stick_log,
                "Operación desconocida de KERNEL");
            break;
        }
        eliminar_paquete(paquete);
    }
    close(fd_kernel_memory);
    return NULL;
}

void inicializar_memory_stick(char *confg_path)
{
    inicializar_configs(confg_path);
    inicializar_logs();

    log_info(mem_stick_log, "MEMORY stick ON");
}
void inicializar_configs(char *path)
{
    mem_stick_confg = config_create(path);
    if (mem_stick_confg == NULL)
    {
        printf("ERROR con el memory.config");
        abort();
    }

    IP_MS = config_get_string_value(mem_stick_confg, "IP_MS");
    MEMORY_DELAY = config_get_int_value(mem_stick_confg, "MEMORY_DELAY");
    LOG_LEVEL = config_get_string_value(mem_stick_confg, "LOG_LEVEL");
    PUERTO_MEMORY = config_get_string_value(mem_stick_confg, "PUERTO_MEMORY");
    IP_KERNEL_MEMORY = config_get_string_value(mem_stick_confg, "IP_KERNEL_MEMORY");

    
}
void inicializar_logs()
{
    mem_stick_log = log_create("MS.log", "Memory_Stick", 1, LOG_LEVEL_INFO);
    if (mem_stick_log == NULL)
    {
        printf("ERROR con el memory.log");
        abort();
    }
    
}
bool rango_valido_memory_stick(int offset_ms, int size)
{
    if (offset_ms < 0 || size <= 0)
    {
        return false;
    }

    return (uint32_t)(offset_ms + size) <= tamanio_memoria_usuario;
}
bool escribir_memory_stick(int offset_ms, void *datos, int size)
{
    if (!rango_valido_memory_stick(offset_ms, size))
    {
        log_error(mem_stick_log, "Escritura fuera de rango. Offset: %d Size: %d", offset_ms, size);
        return false;
    }

    usleep(MEMORY_DELAY * 1000);

    pthread_mutex_lock(&mutex_memoria_usuario);

    memcpy(
        (char *)memoria_usuario + offset_ms,
        datos,
        size);

    pthread_mutex_unlock(&mutex_memoria_usuario);

    log_info(mem_stick_log, "## Escritura de %d bytes", size);

    return true;
}
void *leer_memory_stick(int offset_ms, int size)
{
    if (!rango_valido_memory_stick(offset_ms, size))
    {
        log_error(mem_stick_log, "Lectura fuera de rango. Offset: %d Size: %d", offset_ms, size);
        return NULL;
    }

    usleep(MEMORY_DELAY * 1000);

    void *datos_leidos = malloc(size);

    if (datos_leidos == NULL)
    {
        log_error(mem_stick_log, "No se pudo reservar buffer de lectura");
        return NULL;
    }

    pthread_mutex_lock(&mutex_memoria_usuario);

    memcpy(
        datos_leidos,
        (char *)memoria_usuario + offset_ms,
        size);

    pthread_mutex_unlock(&mutex_memoria_usuario);

    log_info(mem_stick_log, "## Lectura de %d bytes", size);    

    return datos_leidos;
}
void procesar_my_write(t_paquete *paquete, int fd_cpu)
{
    int desplazamiento = 0;

    int *id_req_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int id_req = *id_req_ptr;
    free(id_req_ptr);
    log_info(mem_stick_log, "id req es %d", id_req);

    int *offset_ms_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int offset_ms = *offset_ms_ptr;
    free(offset_ms_ptr);
    log_info(mem_stick_log, "offsetms es %d", offset_ms);

    int *size_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int size = *size_ptr;
    free(size_ptr);
    log_info(mem_stick_log, "size es %d", size);

    void *datos = paquete->buffer->stream + desplazamiento;

    bool ok = escribir_memory_stick(offset_ms, datos, size);

    if (ok)
    {
        // enviar_ms_ok(fd_cpu, id_req);
        t_paquete *paqueteEnvio = crear_paquete(MOVE_OUT);
        agregar_a_paquete(paqueteEnvio, &id_req, sizeof(int));
        enviar_paquete(paqueteEnvio, fd_cpu);
        eliminar_paquete(paqueteEnvio);
    }
    else
    {
        log_error(mem_stick_log, "QUE ONDA CON VOS 300");
        enviar_ms_error(fd_cpu, id_req);
    }
}
void procesar_ms_read(t_paquete *paquete, int fd_cpu)
{
    int desplazamiento = 0;

    int *id_req_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int id_req = *id_req_ptr;
    free(id_req_ptr);

    int *offset_logico_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int offset_logico = *offset_logico_ptr;
    free(offset_logico_ptr);

    int *offset_ms_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int offset_ms = *offset_ms_ptr;
    free(offset_ms_ptr);

    int *size_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int size = *size_ptr;
    free(size_ptr);

    void *datos = leer_memory_stick(offset_ms, size);

    if (datos == NULL)
    {
        log_error(mem_stick_log, "QUE ONDA CON VOS 327");
        enviar_ms_error(fd_cpu, id_req);
    }
    else
    {
        enviar_ms_read_response(fd_cpu, id_req, offset_logico, datos, size);
        free(datos);
    }
}
void procesar_kernel_ms_write(t_paquete *paquete)
{
    int desplazamiento = 0;

    int *offset_ptr =
        extraer_paquete(paquete, &desplazamiento, sizeof(int));

    int offset = *offset_ptr;
    free(offset_ptr);

    int *size_ptr =
        extraer_paquete(paquete, &desplazamiento, sizeof(int));

    int size = *size_ptr;
    free(size_ptr);

    void *datos =
        paquete->buffer->stream + desplazamiento;

    escribir_memory_stick(
        offset,
        datos,
        size);
}
void procesar_kernel_ms_read(t_paquete *paquete)
{
    int desplazamiento = 0;

    int *offset_ptr =
        extraer_paquete(paquete, &desplazamiento, sizeof(int));

    int offset = *offset_ptr;
    free(offset_ptr);

    int *size_ptr =
        extraer_paquete(paquete, &desplazamiento, sizeof(int));

    int size = *size_ptr;
    free(size_ptr);

    void *datos =
        leer_memory_stick(offset, size);

    if (datos == NULL)
        return;

    t_paquete *respuesta =
        crear_paquete(MS_READ);

    agregar_a_paquete(respuesta, &size, sizeof(int));
    agregar_a_paquete(respuesta, datos, size);

    enviar_paquete(
        respuesta,
        fd_kernel_memory);

    eliminar_paquete(respuesta);

    log_info(mem_stick_log, "envie paquete MSREAD");
    free(datos);
}

void finalizar_memory_stick(void)
{
    log_warning(
        mem_stick_log,
        "Finalizando Memory Stick");

    if (fd_kernel_memory >= 0)
    {
        close(fd_kernel_memory);
        fd_kernel_memory = -1;
    }

    pthread_mutex_lock(&mutex_memoria_usuario);

    if (memoria_usuario != NULL)
    {
        free(memoria_usuario);
        memoria_usuario = NULL;
        tamanio_memoria_usuario = 0;
    }

    pthread_mutex_unlock(&mutex_memoria_usuario);

    if (mem_stick_confg != NULL)
    {
        config_destroy(mem_stick_confg);
        mem_stick_confg = NULL;
    }

    if (mem_stick_log != NULL)
    {
        log_info(
            mem_stick_log,
            "Memory Stick finalizada correctamente");

        log_destroy(mem_stick_log);
        mem_stick_log = NULL;
    }

    exit(EXIT_SUCCESS);
}
