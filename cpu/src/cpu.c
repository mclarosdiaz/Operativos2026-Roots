#include "cpu.h"
int idCpu;
char **puertos;
int cantidad_puertos;
int cantidad_memorias = 0;
int PC;
int PID;
bool huboInterrupcion;
bool enSyscall;
t_registrosProcesos *r;
char *instruccion_recibida;
int anteriorPid;
int tamMaxSegmento;
int valorLeidoEnMoveIn;
int tipoInterrupcion; // BSOD =1, FIN_QUANTUM=2, MUTEX_OCUPADO=3
int next_request_id = 1;
t_tabla_segmentos *tablaDeSegmentos;
int contador;
bool compactacion;
bool tabla_desactualizada;
int pid_en_syscall;
pthread_mutex_t mutex_estado_cpu;
bool cpu_activa;

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        fprintf(stderr, "Uso: %s <archivo_config> <id_cpu>\n", argv[0]);
        return EXIT_FAILURE;
    }

    idCpu = atoi(argv[2]);

    char *config = armar_path_completo("/home/utnso/so-deploy/tp-2026-1c-Roots/cpu/src/", argv[1]);

    inicializar_logs();
    inicializar_cpu(config);

    free(config);

    fd_kernel_scheduler = crear_conexion(IP_KERNEL_SCHEDULER, PUERTO_KERNEL_SCHEDULER);

    if (fd_kernel_scheduler == -1)
    {
        log_error(cpu_log, "No se pudo conectar al Kernel Scheduler");
        finalizar_cpu();
        return EXIT_FAILURE;
    }

    int tipo = 1;

    if (send(fd_kernel_scheduler, &tipo, sizeof(int), 0) <= 0)
    {
        log_error(cpu_log, "No se pudo enviar el tipo de conexión al Kernel Scheduler");
        close(fd_kernel_scheduler);
        finalizar_cpu();
        return EXIT_FAILURE;
    }

    fd_kernel_memory = crear_conexion(IP_KERNEL_MEMORY, PUERTO_KERNEL_MEMORY);

    if (fd_kernel_memory == -1)
    {
        log_error(cpu_log, "No se pudo conectar a Kernel Memory");
        shutdown(fd_kernel_scheduler, SHUT_RDWR);
        close(fd_kernel_scheduler);
        finalizar_cpu();
        return EXIT_FAILURE;
    }

    t_paquete *paquete = crear_paquete(CPU);

    if (paquete == NULL)
    {
        log_error(cpu_log, "No se pudo crear el paquete de identificación para Kernel Memory");
        shutdown(fd_kernel_scheduler, SHUT_RDWR);
        shutdown(fd_kernel_memory, SHUT_RDWR);
        close(fd_kernel_scheduler);
        close(fd_kernel_memory);
        finalizar_cpu();
        return EXIT_FAILURE;
    }

    int identificador_modulo = 1;

    agregar_a_paquete(paquete, &identificador_modulo, sizeof(int));
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);

    enviar_id();

    bool hilo_scheduler_creado = false;
    bool hilo_memory_creado = false;

    if (pthread_create(&hilo_kernel_scheduler, NULL, atender_kernel_scheduler, NULL) != 0)
    {
        log_error(cpu_log, "No se pudo crear el hilo de Kernel Scheduler");
        shutdown(fd_kernel_scheduler, SHUT_RDWR);
        shutdown(fd_kernel_memory, SHUT_RDWR);
        close(fd_kernel_scheduler);
        close(fd_kernel_memory);
        finalizar_cpu();
        return EXIT_FAILURE;
    }

    hilo_scheduler_creado = true;

    if (pthread_create(&hilo_kernel_memory, NULL, atender_kernel_memory, NULL) != 0)
    {
        log_error(cpu_log, "No se pudo crear el hilo de Kernel Memory");

        pthread_mutex_lock(&mutex_estado_cpu);
        cpu_activa = false;
        pthread_mutex_unlock(&mutex_estado_cpu);

        shutdown(fd_kernel_scheduler, SHUT_RDWR);
        shutdown(fd_kernel_memory, SHUT_RDWR);

        pthread_join(hilo_kernel_scheduler, NULL);

        close(fd_kernel_scheduler);
        close(fd_kernel_memory);

        finalizar_cpu();
        return EXIT_FAILURE;
    }

    hilo_memory_creado = true;

    sem_wait(&sem_puertos);

    pthread_mutex_lock(&mutex_estado_cpu);
    bool sigue_activa = cpu_activa;
    pthread_mutex_unlock(&mutex_estado_cpu);

    if (sigue_activa)
        sem_wait(&sem_tam_max_segmento);

    pthread_mutex_lock(&mutex_estado_cpu);
    sigue_activa = cpu_activa;
    pthread_mutex_unlock(&mutex_estado_cpu);

    if (sigue_activa)
        conectar_memorias(IP_MEMORY_STICKS, puertos, cantidad_puertos);

    while (1)
    {
        pthread_mutex_lock(&mutex_estado_cpu);
        sigue_activa = cpu_activa;
        pthread_mutex_unlock(&mutex_estado_cpu);

        if (!sigue_activa)
            break;

        sem_wait(&sem_interrupcion);

        pthread_mutex_lock(&mutex_estado_cpu);
        sigue_activa = cpu_activa;
        int pid_actual = PID;
        pthread_mutex_unlock(&mutex_estado_cpu);

        if (!sigue_activa)
            break;

        if (pid_actual == -1)
        {
            log_warning(cpu_log, "sem_interrupcion activado sin un PID asignado");
            continue;
        }

        if (!pedir_contexto(pid_actual))
            continue;

        pthread_mutex_lock(&mutex_estado_cpu);
        sigue_activa = cpu_activa;
        bool mismo_proceso = PID == pid_actual;
        pthread_mutex_unlock(&mutex_estado_cpu);

        if (!sigue_activa || !mismo_proceso)
            continue;

        actualizarTablaDeSegmentos();

        while (1)
        {
            pthread_mutex_lock(&mutex_estado_cpu);
            sigue_activa = cpu_activa;
            bool sigue_el_mismo_pid = PID == pid_actual;
            pthread_mutex_unlock(&mutex_estado_cpu);

            if (!sigue_activa || !sigue_el_mismo_pid)
                break;

            ciclo_de_instruccion();
        }
    }

    shutdown(fd_kernel_scheduler, SHUT_RDWR);
    shutdown(fd_kernel_memory, SHUT_RDWR);

    if (hilo_scheduler_creado)
        pthread_join(hilo_kernel_scheduler, NULL);

    if (hilo_memory_creado)
        pthread_join(hilo_kernel_memory, NULL);

    close(fd_kernel_scheduler);
    close(fd_kernel_memory);

    finalizar_cpu();

    return EXIT_SUCCESS;
}
bool pedir_contexto(int pid_solicitado)
{
    t_paquete *paquete = crear_paquete(CONTEXTO);

    if (paquete == NULL)
    {
        log_error(cpu_log, "No se pudo crear el paquete CONTEXTO");
        return false;
    }

    agregar_a_paquete(paquete, &pid_solicitado, sizeof(int));
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);

    log_info(cpu_log, "PEDI CONTEXTO PARA PID %d", pid_solicitado);

    sem_wait(&sem_contexto);

    pthread_mutex_lock(&mutex_estado_cpu);

    bool contexto_valido =
        cpu_activa &&
        PID == pid_solicitado;

    if (contexto_valido)
        anteriorPid = pid_solicitado;

    pthread_mutex_unlock(&mutex_estado_cpu);

    return contexto_valido;
}
void enviar_id()
{
    t_paquete *paquete = crear_paquete(ID);
    agregar_a_paquete(paquete, &idCpu, sizeof(int));
    enviar_paquete(paquete, fd_kernel_scheduler);
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);
    // log_info(cpu_log, "Envie ID a KERNEL SCHEDULER %d", fd_kernel_scheduler);
}
void inicializar_cpu(char *config)
{
    contador = 0;
    inicializar_config(config);
    lista_ms = list_create();
    requests_en_curso = list_create();
    tablaDeSegmentos = malloc(sizeof(t_tabla_segmentos));
    tablaDeSegmentos->cantidad_segmentos = 0;
    tablaDeSegmentos->segmentos = NULL;
    cantidad_puertos = 0;
    huboInterrupcion = false;
    enSyscall = false;
    tabla_desactualizada = false;
    cpu_activa = true;
    cantidad_memorias = 0;
    pid_en_syscall = -1;
    PC = -1;
    PID = -1;
    anteriorPid = -1;
    tamMaxSegmento = -1;
    tipoInterrupcion = -1;
    r = malloc(sizeof(t_registrosProcesos));
    r->pc = 0;
    r->ax = 0;
    r->bx = 0;
    r->cx = 0;
    r->dx = 0;
    r->eax = 0;
    r->ebx = 0;
    r->ecx = 0;
    r->edx = 0;
    r->DI = 0;
    r->SI = 0;
    instruccion_recibida = NULL;
    sem_init(&sem_puertos, 0, 0);
    sem_init(&sem_interrupcion, 0, 0);
    sem_init(&sem_contexto, 0, 0);
    sem_init(&sem_instruccion, 0, 0);
    sem_init(&sem_sigo, 0, 0);
    sem_init(&sem_tam_max_segmento, 0, 0);
    sem_init(&sem_pedido_lectura, 0, 0);
    sem_init(&sem_tabla, 0, 0);
    pthread_mutex_init(&mutex_requests, NULL);
    pthread_mutex_init(&mutex_id, NULL);
    pthread_mutex_init(&mutex_estado_cpu, NULL);
    log_info(cpu_log, "CPU INICIALIZADO CORRECTAMENTE");
}
void inicializar_config(char *config)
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
    IP_MEMORY_STICKS = config_get_string_value(cpu_config, "IP_MEMORY_STICKS");
    LOG_LEVEL = config_get_string_value(cpu_config, "LOG_LEVEL");
}
void inicializar_logs(void)
{
    char nombre_archivo[64];
    char nombre_programa[64];

    snprintf(nombre_archivo, sizeof(nombre_archivo), "cpu_%d.log", idCpu);

    snprintf(nombre_programa, sizeof(nombre_programa), "CPU_%d", idCpu);

    cpu_log = log_create(nombre_archivo, nombre_programa, true, LOG_LEVEL_INFO);
}
void conectar_memorias(char *ip, char **puertos, int cantidad)
{
    // cantidad_memorias = 0;
    // log_info(cpu_log, "cantidad del array es %d", cantidad);
    for (int i = 0; i < cantidad; i++)
    {
        int fd = crear_conexion(ip, puertos[i]);
        log_info(cpu_log, "Conectado a memoria %s:%s", ip, puertos[i]);
        if (fd == -1)
        {
            log_error(cpu_log, "No se pudo conectar a memoria en puerto %s", puertos[i]);
            continue;
        }
        t_paquete *paquete = crear_paquete(ID);
        agregar_a_paquete(paquete, &idCpu, sizeof(int));
        enviar_paquete(paquete, fd);
        eliminar_paquete(paquete);
        fds_memorias[cantidad_memorias] = fd;
        // fds_memorias[cantidad_memorias].id = cantidad_memorias;
        int *fd_ptr = malloc(sizeof(int));
        *fd_ptr = fd;

        pthread_create(&hilos_memorias[cantidad_memorias], NULL, atender_memory_stick, fd_ptr);
        pthread_detach(hilos_memorias[cantidad_memorias]);

        cantidad_memorias++;
    }
}
void *atender_kernel_scheduler(void *arg)
{
    log_info(cpu_log, "## Conexión al Kernel_scheduler exitosa. IP: %d, Puerto: %d", atoi(IP_KERNEL_SCHEDULER), atoi(PUERTO_KERNEL_SCHEDULER));
    bool control_key = 1;
    while (control_key)
    {
        t_paquete *paquete = recibir_paquete(fd_kernel_scheduler);

        if (paquete == NULL)
        {
            pthread_mutex_lock(&mutex_estado_cpu);
            bool cierre_normal = !cpu_activa;
            cpu_activa = false;
            pthread_mutex_unlock(&mutex_estado_cpu);

            if (!cierre_normal)
                log_error(cpu_log, "Kernel Scheduler se desconectó inesperadamente");

            sem_post(&sem_interrupcion);
            break;
        }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
        case BSOD:
        {
            log_error(cpu_log, "Recibi BSOD desde Kernel Scheduler");

            pthread_mutex_lock(&mutex_estado_cpu);

            if (PID == -1)
            {
                cpu_activa = false;
            }
            else
            {
                huboInterrupcion = true;
                tipoInterrupcion = 1;
            }

            pthread_mutex_unlock(&mutex_estado_cpu);

            sem_post(&sem_interrupcion);
            sem_post(&sem_instruccion);
            sem_post(&sem_contexto);
            sem_post(&sem_tabla);

            cancelar_requests_por_desconexion();

            break;
        }
        case FIN_QUANTUM:
        {
            pthread_mutex_lock(&mutex_estado_cpu);

            if (enSyscall || PID == -1)
            {
                pthread_mutex_unlock(&mutex_estado_cpu);

                log_warning(
                    cpu_log,
                    "Ignoro FIN_QUANTUM porque el proceso ya dejo la CPU");

                break;
            }

            huboInterrupcion = true;
            tipoInterrupcion = 2;

            pthread_mutex_unlock(&mutex_estado_cpu);

            break;
        }
        case MUTEX_OCUPADO:
        {
            // log_info(cpu_log, "LLEGO UNA INTERRUPCION");
            pthread_mutex_lock(&mutex_estado_cpu);

            if (PID != -1 && !enSyscall)
            {
                huboInterrupcion = true;
                tipoInterrupcion = 3;
            }

            pthread_mutex_unlock(&mutex_estado_cpu);
            break;
        }
        case PROCESO:
        {
            int desplazamiento = 0;

            int *pidAux = extraer_paquete(
                paquete,
                &desplazamiento,
                sizeof(int));

            int nuevo_pid = *pidAux;
            free(pidAux);

            pthread_mutex_lock(&mutex_estado_cpu);

            if (PID != -1)
            {
                log_error(
                    cpu_log,
                    "Kernel despacho PID %d, pero CPU seguia gestionando PID %d",
                    nuevo_pid,
                    PID);

                pthread_mutex_unlock(&mutex_estado_cpu);
                break;
            }

            PID = nuevo_pid;
            enSyscall = false;
            pid_en_syscall = -1;

            pthread_mutex_unlock(&mutex_estado_cpu);

            log_info(cpu_log, "Me llego un PID %d", nuevo_pid);

            sem_post(&sem_interrupcion);
            break;
        }
        case SIGO:
        {
            // log_info(cpu_log, "kernel me envio si sigo o no");
            sem_post(&sem_sigo);
            break;
        }
        case INICIAR_COMPACTACION:
        {

            // log_info(cpu_log, "LLEGO UN INICIAR COMPACTACION");
            tabla_desactualizada = true;
            pthread_mutex_lock(&mutex_estado_cpu);
            if (PID == -1 || enSyscall)
            {

                t_paquete *respuesta = crear_paquete(INICIAR_COMPACTACION);
                agregar_a_paquete(respuesta, &pid_en_syscall, sizeof(int));
                enviar_paquete(respuesta, fd_kernel_scheduler);
                eliminar_paquete(respuesta);
                huboInterrupcion = false;
                pthread_mutex_unlock(&mutex_estado_cpu);
                break;
            }
            else
            {
                huboInterrupcion = true;
                tipoInterrupcion = 4; // BSOD =1, FIN_QUANTUM=2, MUTEX_OCUPADO=3
                pthread_mutex_unlock(&mutex_estado_cpu);
            }

            break;
        }
        case DESALOJO:
        {
            log_info(cpu_log, "Me llego desalojo");
            pthread_mutex_lock(&mutex_estado_cpu);
            if (PID == -1 || enSyscall)
            {
                t_paquete *respuesta = crear_paquete(DESALOJO);
                agregar_a_paquete(respuesta, &pid_en_syscall, sizeof(int));
                enviar_paquete(respuesta, fd_kernel_scheduler);
                eliminar_paquete(respuesta);
                huboInterrupcion = false;
                pthread_mutex_unlock(&mutex_estado_cpu);
                break;
            }
            else
            {
                huboInterrupcion = true;
                tipoInterrupcion = 5;
                pthread_mutex_unlock(&mutex_estado_cpu);
            }
            break;
        }
        case -1:
        {
            log_error(cpu_log, "DESCONEXIÓN DE KERNEL SCHEDULER");
            control_key = 0;
            break;
        }
        default:
            log_warning(cpu_log, "Operación desconocida de KERNEL SCHEDULER %d", cod_op);
            break;
        }
        eliminar_paquete(paquete);
    }
    close(fd_kernel_scheduler);
    return NULL;
}
void *atender_kernel_memory(void *arg)
{
    log_info(cpu_log, "## Conexión al Kernel_Memory exitosa. IP: %d, Puerto: %d", atoi(IP_KERNEL_MEMORY), atoi(PUERTO_KERNEL_MEMORY));
    bool control_key = 1;
    while (control_key)
    {
        t_paquete *paquete = recibir_paquete(fd_kernel_memory);

        if (paquete == NULL)
        {
            pthread_mutex_lock(&mutex_estado_cpu);
            bool cierre_normal = !cpu_activa;
            pthread_mutex_unlock(&mutex_estado_cpu);

            if (!cierre_normal)
                log_error(cpu_log, "Kernel Memory se desconectó inesperadamente");

            break;
        }
        int cod_op = paquete->cod_op;
        switch (cod_op)
        {
        case CPU_MEMORIA_DATA:
        {
            log_warning(cpu_log, "ME LLEGARON PUERTOS");
            int desplazamiento = 0;

            int *puntero_a_int = extraer_paquete(paquete, &desplazamiento, sizeof(int));
            cantidad_puertos = *puntero_a_int;
            free(puntero_a_int);

            t_ms_cliente *ms_aux = extraer_paquete(paquete, &desplazamiento, sizeof(t_ms_cliente) * cantidad_puertos);

            int *puertoAux = malloc(sizeof(int) * cantidad_puertos);

            for (int i = 0; i < cantidad_puertos; i++)
            {
                t_ms_cliente *nuevo = malloc(sizeof(t_ms_cliente));
                *nuevo = ms_aux[i];

                nuevo->id = i;
                list_add(lista_ms, nuevo);

                puertoAux[i] = nuevo->ms_puerto;
            }
            list_sort(lista_ms, ordenar_ms_por_inicio);
            int_array_a_string_array(puertoAux, cantidad_puertos);

            free(puertoAux);
            free(ms_aux);

            sem_post(&sem_puertos);
            break;
        }
        case CPU_NUEVA_MS:
        {
            log_info(cpu_log, "recibi nueva memory stick");

            int desplazamiento = 0;

            t_ms_cliente *ms = extraer_paquete(paquete, &desplazamiento, sizeof(t_ms_cliente));

            t_ms_cliente *nueva = malloc(sizeof(t_ms_cliente));
            *nueva = *ms;
            free(ms);

            nueva->id = cantidad_memorias;
            list_add(lista_ms, nueva);

            char **puertosAux = malloc(sizeof(char *));
            puertosAux[0] = malloc(12);

            sprintf(puertosAux[0], "%d", nueva->ms_puerto);

            conectar_memorias(IP_MEMORY_STICKS, puertosAux, 1);
            free(puertosAux[0]);
            free(puertosAux);
            list_sort(lista_ms, ordenar_ms_por_inicio);
            // posible memory leak
            break;
        }
        case TAM_MAX_SEG:
        {

            // log_info(cpu_log, "Recibi el tam maximo del segmento");
            int desplazamiento = 0;
            int *puntero_a_int = extraer_paquete(paquete, &desplazamiento, sizeof(int));
            tamMaxSegmento = *puntero_a_int;
            free(puntero_a_int);
            // log_warning(cpu_log, "tam max de segmento es %d", tamMaxSegmento);
            sem_post(&sem_tam_max_segmento);
            break;
        }
        case CONTEXTO:
        {
            int desplazamiento = 0;

            t_registrosProcesos *contexto_recibido =
                extraer_paquete(
                    paquete,
                    &desplazamiento,
                    sizeof(t_registrosProcesos));

            *r = *contexto_recibido;

            free(contexto_recibido);

            PC = r->pc;

            sem_post(&sem_contexto);
            break;
        }
        case INSTRUCCION:
        {
            // log_info(cpu_log, "recibi instruccion");
            int des = 0;
            int *tam_ptr = extraer_paquete(paquete, &des, sizeof(int));
            int tam = *tam_ptr;
            free(tam_ptr);
            instruccion_recibida = extraer_paquete(paquete, &des, tam);
            log_info(cpu_log, "lo que recibi fue %s", instruccion_recibida);
            sem_post(&sem_instruccion);
            break;
        }
        case TABLA_SEGMENTOS:
        {
            int des = 0;

            int *cantidad_ptr = extraer_paquete(
                paquete,
                &des,
                sizeof(int));

            if (cantidad_ptr == NULL)
            {
                log_error(cpu_log, "No se pudo extraer la cantidad de segmentos");
                break;
            }

            int cantidad = *cantidad_ptr;
            free(cantidad_ptr);

            if (cantidad < 0)
            {
                log_error(
                    cpu_log,
                    "Cantidad de segmentos inválida: %d",
                    cantidad);
                break;
            }

            t_segmento *segmentos_recibidos = NULL;

            if (cantidad > 0)
            {
                segmentos_recibidos = extraer_paquete(
                    paquete,
                    &des,
                    sizeof(t_segmento) * cantidad);

                if (segmentos_recibidos == NULL)
                {
                    log_error(
                        cpu_log,
                        "No se pudieron extraer %d segmentos",
                        cantidad);
                    break;
                }
            }

            free(tablaDeSegmentos->segmentos);

            tablaDeSegmentos->cantidad_segmentos = cantidad;
            tablaDeSegmentos->segmentos = segmentos_recibidos;

            sem_post(&sem_tabla);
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
    return NULL;
}
void int_array_a_string_array(int *array, int cantidad)
{
    puertos = malloc(sizeof(char *) * cantidad);

    for (int i = 0; i < cantidad; i++)
    {
        // Reservo espacio suficiente para un int como string
        // (hasta 11 chars para int + '\0')
        puertos[i] = malloc(12);

        sprintf(puertos[i], "%d", array[i]);
    }
}
void *atender_memory_stick(void *arg)
{
    int fd = *(int *)arg;
    free(arg);

    log_info(cpu_log, "ME CONECTE A MEMORY STICK CON FD: %d", fd);

    while (1)
    {
        t_paquete *paquete = recibir_paquete(fd);

        if (paquete == NULL)
        {
            log_error(cpu_log, "Memoria desconectada (fd=%d) ", fd);
            close(fd);
            pthread_exit(NULL);
        }

        switch (paquete->cod_op)
        {
        case MOVE_IN:
        {
            int des = 0;

            int *id_req_ptr =
                extraer_paquete(
                    paquete,
                    &des,
                    sizeof(int));

            int id_req = *id_req_ptr;
            free(id_req_ptr);

            int *offset_ptr =
                extraer_paquete(
                    paquete,
                    &des,
                    sizeof(int));

            int offset = *offset_ptr;
            free(offset_ptr);

            int *size_ptr =
                extraer_paquete(
                    paquete,
                    &des,
                    sizeof(int));

            int size = *size_ptr;
            free(size_ptr);

            void *data =
                extraer_paquete(
                    paquete,
                    &des,
                    size);

            t_request *req = buscar_request(id_req);

            pthread_mutex_lock(&req->lock);

            memcpy((char *)req->buffer + offset, data, size);

            req->pendientes--;
            bool finalizado = req->pendientes == 0;

            pthread_mutex_unlock(&req->lock);

            if (finalizado)
                sem_post(&req->sem_fin);

            free(data);
            break;
        }
        case MOVE_OUT:
        {
            int des = 0;

            int *id_req_ptr =
                extraer_paquete(
                    paquete,
                    &des,
                    sizeof(int));

            int id_req = *id_req_ptr;
            free(id_req_ptr);

            t_request *req = buscar_request(id_req);

            pthread_mutex_lock(&req->lock);

            req->pendientes--;
            bool finalizado = req->pendientes == 0;

            pthread_mutex_unlock(&req->lock);

            if (finalizado)
                sem_post(&req->sem_fin);

            break;
        }
        case MS_OK:
        {
            log_info(cpu_log, "MS me confirmo que ya termino");
            break;
        }
        case -1:
        {
            log_error(cpu_log, "Desconexión de memoria (fd=%d)", fd);
            close(fd);
            pthread_exit(NULL);
            break;
        }
        default:
            log_warning(cpu_log, "Operación desconocida de MEMORY %d", paquete->cod_op);
            break;
        }

        eliminar_paquete(paquete);
    }
}
void ciclo_de_instruccion(void)
{
    char *instruccion = fetch();

    if (instruccion == NULL)
    {
        check_interrupt();
        return;
    }

    decode(instruccion);

    free(instruccion);
    instruccion_recibida = NULL;

    pthread_mutex_lock(&mutex_estado_cpu);
    bool proceso_sigue_en_cpu = PID != -1;
    pthread_mutex_unlock(&mutex_estado_cpu);

    if (proceso_sigue_en_cpu)
        check_interrupt();
}
void check_interrupt()
{
    pthread_mutex_lock(&mutex_estado_cpu);

    if (!huboInterrupcion)
    {
        pthread_mutex_unlock(&mutex_estado_cpu);
        return;
    }

    log_info(cpu_log, "## Interrupcion recibida");

    int pid_desalojado = PID;
    int interrupcion_atendida = tipoInterrupcion;

    anteriorPid = pid_desalojado;
    PID = -1;

    huboInterrupcion = false;
    tipoInterrupcion = -1;

    pthread_mutex_unlock(&mutex_estado_cpu);

    t_paquete *paquete = NULL;

    switch (interrupcion_atendida)
    {
    case 1:
        paquete = crear_paquete(BSOD);
        break;

    case 2:
        paquete = crear_paquete(FIN_QUANTUM);
        break;

    case 3:
        paquete = crear_paquete(MUTEX_OCUPADO);
        break;

    case 4:
        paquete = crear_paquete(INICIAR_COMPACTACION);
        break;

    case 5:
        paquete = crear_paquete(DESALOJO);
        break;

    default:
        log_error(
            cpu_log,
            "Tipo de interrupcion invalido: %d",
            interrupcion_atendida);
        return;
    }

    r->pc = PC;

    t_paquete *paqueteMemory =
        crear_paquete(ACTUALIZAR_CONTEXTO);

    agregar_a_paquete(
        paqueteMemory,
        &pid_desalojado,
        sizeof(int));

    agregar_a_paquete(
        paqueteMemory,
        r,
        sizeof(t_registrosProcesos));

    enviar_paquete(
        paqueteMemory,
        fd_kernel_memory);

    eliminar_paquete(paqueteMemory);

    agregar_a_paquete(
        paquete,
        &pid_desalojado,
        sizeof(int));

    enviar_paquete(
        paquete,
        fd_kernel_scheduler);

    eliminar_paquete(paquete);

    if (interrupcion_atendida == 1)
    {
        pthread_mutex_lock(&mutex_estado_cpu);
        cpu_activa = false;
        pthread_mutex_unlock(&mutex_estado_cpu);
        return;
    }

    // sem_wait(&sem_interrupcion);
}
char *fetch(void)
{
    log_info(cpu_log, "## PID: %d - FETCH - Program Counter: %d", PID, PC);

    pedir_instruccion_a_kernel_memory();
    sem_wait(&sem_instruccion);

    pthread_mutex_lock(&mutex_estado_cpu);
    bool activa = cpu_activa;
    bool bsod_pendiente = huboInterrupcion && tipoInterrupcion == 1;
    pthread_mutex_unlock(&mutex_estado_cpu);

    if (!activa || bsod_pendiente)
        return NULL;

    if (instruccion_recibida == NULL)
    {
        log_error(cpu_log, "Kernel Memory despertó el FETCH sin enviar una instrucción");
        return NULL;
    }

    return instruccion_recibida;
}
void pedir_instruccion_a_kernel_memory()
{
    // log_warning(cpu_log, "soy pc %d", PC);
    t_paquete *paquete = crear_paquete(INSTRUCCION);
    agregar_a_paquete(paquete, &PID, sizeof(int));
    agregar_a_paquete(paquete, &PC, sizeof(int));
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);
    log_info(cpu_log, "LE PEDI A MEMORIA LA INSTRUCCION DE PC %d para PID %d", PC, PID);
}
void decode(char *instruccion)
{
    char *token = strtok(instruccion, " ");

    if (token == NULL)
    {
        log_error(cpu_log, "NO se pudo separar la instruccion");
        exit(EXIT_FAILURE);
    }
    if (strcmp(token, "NOOP") == 0)
    {
        log_info(cpu_log, "## PID: %d - Ejecutando: %s ", PID, token);
        PC++;
    }
    else if (strcmp(token, "SET") == 0)
    {
        char *primerOperador = strtok(NULL, " ");
        char *segundoOperador = strtok(NULL, " ");
        execute_set(primerOperador, segundoOperador);
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s %s", PID, token, primerOperador, segundoOperador);
        RegistroEsPc(primerOperador);
    }
    else if (strcmp(token, "MOV_IN") == 0)
    {
        if (tabla_desactualizada)
        {
            actualizarTablaDeSegmentos();
            tabla_desactualizada = false;
        }

        char *registroDatos = strtok(NULL, " ");

        if (!execute_move_in(registroDatos))
            return;

        log_info(cpu_log, "## PID: %d - Ejecutando: MOV_IN - %s", PID, registroDatos);
        RegistroEsPc(registroDatos);
    }
    else if (strcmp(token, "MOV_OUT") == 0)
    {
        if (tabla_desactualizada)
        {
            actualizarTablaDeSegmentos();
            tabla_desactualizada = false;
        }
        char *registroDatos = strtok(NULL, " ");
        if (!execute_move_out(registroDatos))
        {
            return;
        }
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s", PID, token, registroDatos);

        RegistroEsPc(registroDatos);
    }
    else if (strcmp(token, "SUM") == 0)
    {
        char *primerOperador = strtok(NULL, " ");
        char *segundoOperador = strtok(NULL, " ");
        execute_sum(primerOperador, segundoOperador);
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s %s", PID, token, primerOperador, segundoOperador);
        RegistroEsPc(primerOperador);
    }
    else if (strcmp(token, "SUB") == 0)
    {
        char *primerOperador = strtok(NULL, " ");
        char *segundoOperador = strtok(NULL, " ");
        execute_sub(primerOperador, segundoOperador);
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s %s", PID, token, primerOperador, segundoOperador);

        RegistroEsPc(primerOperador);
    }
    else if (strcmp(token, "JNZ") == 0)
    {
        char *primerOperador = strtok(NULL, " ");
        char *instruccionAEjecutar = strtok(NULL, " ");
        execute_jnz(primerOperador, instruccionAEjecutar);
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s %s", PID, token, primerOperador, instruccionAEjecutar);
        // free(primerOperador);
        // free(instruccionAEjecutar);
    }
    else if (strcmp(token, "COPY_MEM") == 0)
    {
        if (tabla_desactualizada)
        {
            actualizarTablaDeSegmentos();
            tabla_desactualizada = false;
        }
        char *registroTamanio = strtok(NULL, " ");
        if (!execute_copy_mem(registroTamanio))
            return;

        log_info(cpu_log, "## PID: %d - Ejecutando: COPY_MEM - %s", PID, registroTamanio);
        // free(registroTamanio);
        PC++;
    }
    else if (strcmp(token, "MUTEX_CREATE") == 0)
    {
        char *nombre = strtok(NULL, " ");
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s", PID, token, nombre);
        PC++;
        preparar_bloqueo_syscall();
        syscall_mutex_create(nombre);
        // esperar_nuevo_proceso();
        //  free(nombre);
        //  meBloqueo();
    }
    else if (strcmp(token, "MUTEX_LOCK") == 0)
    {
        char *nombre = strtok(NULL, " ");
        PC++;
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s", PID, token, nombre);
        preparar_bloqueo_syscall();
        syscall_mutex_lock(nombre);

        // esperar_nuevo_proceso();
        // free(nombre);

        // meBloqueo();
    }
    else if (strcmp(token, "MUTEX_UNLOCK") == 0)
    {
        char *nombre = strtok(NULL, " ");
        PC++;
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s ", PID, token, nombre);
        preparar_bloqueo_syscall();
        syscall_mutex_unlock(nombre);
        // esperar_nuevo_proceso();
        // free(nombre);
    }
    else if (strcmp(token, "MEM_ALLOC") == 0)
    {
        char *idSegmento = strtok(NULL, " ");
        char *tam = strtok(NULL, " ");
        PC++;
        tabla_desactualizada = true;
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s %s", PID, token, idSegmento, tam);
        preparar_bloqueo_syscall();
        syscall_mem_alloc(idSegmento, tam);
        // esperar_nuevo_proceso();
        // free(idSegmento);
        // free(tam);

        // actualizarTablaDeSegmentos();
    }
    else if (strcmp(token, "MEM_FREE") == 0)
    {
        char *idSegmento = strtok(NULL, " ");
        PC++;
        tabla_desactualizada = true;
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s ", PID, token, idSegmento);
        preparar_bloqueo_syscall();
        syscall_mem_free(idSegmento);
        // esperar_nuevo_proceso();

        // free(idSegmento);

        // actualizarTablaDeSegmentos();
    }
    else if (strcmp(token, "SLEEP") == 0)
    {
        char *tiempo = strtok(NULL, " ");
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s", PID, token, tiempo);
        PC++;
        preparar_bloqueo_syscall();
        syscall_sleep(tiempo);
        // esperar_nuevo_proceso();

        // free(tiempo);
    }
    else if (strcmp(token, "STDOUT") == 0)
    {
        char *registroDireccionLogica = strtok(NULL, " ");
        char *registroTam = strtok(NULL, " ");
        PC++;
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s %s", PID, token, registroDireccionLogica, registroTam);
        preparar_bloqueo_syscall();
        syscall_stdout(registroDireccionLogica, registroTam);
        // esperar_nuevo_proceso();
    }
    else if (strcmp(token, "STDIN") == 0)
    {
        char *registroDireccionLogica = strtok(NULL, " ");
        char *registroTam = strtok(NULL, " ");
        PC++;
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s %s", PID, token, registroDireccionLogica, registroTam);
        preparar_bloqueo_syscall();
        syscall_stdin(registroDireccionLogica, registroTam);
        // esperar_nuevo_proceso();
    }
    else if (strcmp(token, "INIT_PROC") == 0)
    {
        char *archivoInstrucciones = strtok(NULL, " ");
        char *prioridad = strtok(NULL, " ");
        PC++;
        log_info(cpu_log, "## PID: %d - Ejecutando: %s - %s %s", PID, token, archivoInstrucciones, prioridad);
        preparar_bloqueo_syscall();
        syscall_init_proc(archivoInstrucciones, prioridad);
        // esperar_nuevo_proceso();
    }
    else if (strcmp(token, "EXIT") == 0)
    {
        pthread_mutex_lock(&mutex_estado_cpu);

        int pid_finalizado = PID;

        anteriorPid = pid_finalizado;
        PID = -1;
        enSyscall = false;
        huboInterrupcion = false;
        tipoInterrupcion = -1;

        pthread_mutex_unlock(&mutex_estado_cpu);

        t_paquete *paquete = crear_paquete(EXIT);

        agregar_a_paquete(paquete, &pid_finalizado, sizeof(int));

        log_info(cpu_log, "## PID: %d - Ejecutando: %s fd:%d", pid_finalizado, token, fd_kernel_scheduler);

        enviar_paquete(paquete, fd_kernel_scheduler);

        eliminar_paquete(paquete);

        return;
    }
    else
    {
        log_error(cpu_log, "INSTRUCCION DESCONOCIDA %s", token);
    }
    // free(token);
}
void execute_set(char *primeroOperador, char *segundoOperador)
{
    int valor = atoi(segundoOperador);

    int es8bits = 1;
    void *reg = obtener_registro(r, primeroOperador, &es8bits);

    if (reg != NULL)
    {
        if (es8bits)
        {
            *(uint8_t *)reg = (uint8_t)valor;
            // log_info(cpu_log,"el valor en reg es %d",*(uint8_t *)reg);
        }
        else
        {
            *(uint32_t *)reg = (uint32_t)valor;
            // log_info(cpu_log,"el valor en reg es %d",*(uint32_t *)reg);
        }
    }
}
void execute_sum(char *primerOperador, char *segundoOperador)
{
    int destino_es8 = 0;
    int origen_es8 = 0;

    void *destino = obtener_registro(r, primerOperador, &destino_es8);
    void *origen = obtener_registro(r, segundoOperador, &origen_es8);

    if (!destino || !origen)
        return; // o loggear error si querés

    // Leer valor del primer operando
    uint32_t valor = 0;

    if (origen_es8)
        valor = *(uint8_t *)origen;
    else
        valor = *(uint32_t *)origen;

    // Sumar al segundo operando
    if (destino_es8)
        *(uint8_t *)destino += (uint8_t)valor;
    else
        *(uint32_t *)destino += valor;
}
void execute_sub(char *primerOperador, char *segundoOperador)
{
    int es8bits_1 = 0;
    void *reg1 = obtener_registro(r, primerOperador, &es8bits_1);

    int es8bits_2 = 0;
    void *reg2 = obtener_registro(r, segundoOperador, &es8bits_2);

    if (reg1 == NULL || reg2 == NULL)
        return;

    // Leer el valor del segundo operando
    uint32_t valor = es8bits_2 ? (uint32_t)(*(uint8_t *)reg2)
                               : *(uint32_t *)reg2;

    // Restar al primer operando
    if (es8bits_1)
        *(uint8_t *)reg1 -= (uint8_t)valor;
    else
        *(uint32_t *)reg1 -= valor;
}
void execute_jnz(char *registro, char *instruccion)
{
    int es8bits = 0;
    void *reg = obtener_registro(r, registro, &es8bits);

    if (reg == NULL)
    {
        log_error(cpu_log, "Registro inválido en JNZ: %s", registro);
        return;
    }

    uint32_t valor_registro =
        es8bits
            ? *(uint8_t *)reg
            : *(uint32_t *)reg;

    if (valor_registro != 0)
        PC = atoi(instruccion);
    else
        PC++;
}

void syscall_mutex_create(char *nombre)
{
    t_paquete *paquete = crear_paquete(MUTEX_CREATE);
    int tam = strlen(nombre) + 1;
    agregar_a_paquete(paquete, &tam, sizeof(int));
    agregar_a_paquete(paquete, nombre, tam);
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}
void syscall_mutex_lock(char *nombre)
{
    t_paquete *paquete = crear_paquete(MUTEX_LOCK);
    int tam = strlen(nombre) + 1;
    agregar_a_paquete(paquete, &tam, sizeof(int));
    agregar_a_paquete(paquete, nombre, tam);
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}
void syscall_mutex_unlock(char *nombre)
{
    t_paquete *paquete = crear_paquete(MUTEX_UNLOCK);
    int tam = strlen(nombre) + 1;
    agregar_a_paquete(paquete, &tam, sizeof(int));
    agregar_a_paquete(paquete, nombre, tam);
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}
void syscall_mem_alloc(char *idSegemento, char *tam)
{
    t_paquete *paquete = crear_paquete(MEM_ALLOC);
    int intIdSegmento = atoi(idSegemento);
    int intTam = atoi(tam);
    agregar_a_paquete(paquete, &intIdSegmento, sizeof(int));
    agregar_a_paquete(paquete, &intTam, sizeof(int));
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}
void syscall_mem_free(char *idSegmento)
{
    t_paquete *paquete = crear_paquete(MEM_FREE);
    int intIdSegmento = atoi(idSegmento);
    agregar_a_paquete(paquete, &intIdSegmento, sizeof(int));
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}
void syscall_sleep(char *tiempo)
{
    t_paquete *paquete = crear_paquete(SLEEP);
    int intTiempo = atoi(tiempo);
    agregar_a_paquete(paquete, &intTiempo, sizeof(int));
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}
void syscall_stdout(char *registroDirLogica, char *registroTam)
{
    t_paquete *paquete = crear_paquete(STDOUT);
    bool es8bits = true;
    void *reg1 = obtener_registro(r, registroDirLogica, &es8bits);
    agregar_a_paquete(paquete, &es8bits, sizeof(bool));
    if (es8bits)
    {
        uint8_t valorReg = *(uint8_t *)reg1;
        agregar_a_paquete(paquete, &valorReg, sizeof(uint8_t));
    }
    else
    {
        uint32_t valorReg = *(uint32_t *)reg1;
        agregar_a_paquete(paquete, &valorReg, sizeof(uint32_t));
    }
    es8bits = true;
    void *reg2 = obtener_registro(r, registroTam, &es8bits);
    agregar_a_paquete(paquete, &es8bits, sizeof(bool));
    if (es8bits)
    {
        uint8_t valorReg = *(uint8_t *)reg2;
        agregar_a_paquete(paquete, &valorReg, sizeof(uint8_t));
    }
    else
    {
        uint32_t valorReg = *(uint32_t *)reg2;
        agregar_a_paquete(paquete, &valorReg, sizeof(uint32_t));
    }
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}
void syscall_stdin(char *registroDirLogica, char *registroTam)
{
    t_paquete *paquete = crear_paquete(STDIN);
    bool es8bits = true;
    void *reg1 = obtener_registro(r, registroDirLogica, &es8bits);
    agregar_a_paquete(paquete, &es8bits, sizeof(bool));
    if (es8bits)
    {
        uint8_t valorReg = *(uint8_t *)reg1;
        agregar_a_paquete(paquete, &valorReg, sizeof(uint8_t));
    }
    else
    {
        uint32_t valorReg = *(uint32_t *)reg1;
        agregar_a_paquete(paquete, &valorReg, sizeof(uint32_t));
    }
    es8bits = true;
    void *reg2 = obtener_registro(r, registroTam, &es8bits);
    agregar_a_paquete(paquete, &es8bits, sizeof(bool));
    if (es8bits)
    {
        uint8_t valorReg = *(uint8_t *)reg2;
        agregar_a_paquete(paquete, &valorReg, sizeof(uint8_t));
    }
    else
    {
        uint32_t valorReg = *(uint32_t *)reg2;
        agregar_a_paquete(paquete, &valorReg, sizeof(uint32_t));
    }
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}
void syscall_init_proc(char *archivo_de_intrucciones, char *prioridad)
{
    t_paquete *paquete = crear_paquete(INIT_PROC);
    int tam = strlen(archivo_de_intrucciones) + 1;
    int intPrioridad = atoi(prioridad);
    agregar_a_paquete(paquete, &tam, sizeof(int));
    agregar_a_paquete(paquete, archivo_de_intrucciones, tam);
    agregar_a_paquete(paquete, &intPrioridad, sizeof(int));
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);
}

void *obtener_registro(t_registrosProcesos *r, char *nombre, int *es8bits)
{
    if (!r || !nombre)
        return NULL;

    // 8 bits
    if (strcmp(nombre, "AX") == 0)
    {
        if (es8bits)
            *es8bits = 1;
        return &r->ax;
    }
    if (strcmp(nombre, "BX") == 0)
    {
        if (es8bits)
            *es8bits = 1;
        return &r->bx;
    }
    if (strcmp(nombre, "CX") == 0)
    {
        if (es8bits)
            *es8bits = 1;
        return &r->cx;
    }
    if (strcmp(nombre, "DX") == 0)
    {
        if (es8bits)
            *es8bits = 1;
        return &r->dx;
    }

    // 32 bits
    if (strcmp(nombre, "EAX") == 0)
    {
        if (es8bits)
            *es8bits = 0;
        return &r->eax;
    }
    if (strcmp(nombre, "EBX") == 0)
    {
        if (es8bits)
            *es8bits = 0;
        return &r->ebx;
    }
    if (strcmp(nombre, "ECX") == 0)
    {
        if (es8bits)
            *es8bits = 0;
        return &r->ecx;
    }
    if (strcmp(nombre, "EDX") == 0)
    {
        if (es8bits)
            *es8bits = 0;
        return &r->edx;
    }

    if (strcmp(nombre, "SI") == 0)
    {
        if (es8bits)
            *es8bits = 0;
        return &r->SI;
    }
    if (strcmp(nombre, "DI") == 0)
    {
        if (es8bits)
            *es8bits = 0;
        return &r->DI;
    }
    if (strcmp(nombre, "PC") == 0)
    {
        if (es8bits)
            *es8bits = 0;
        return &r->pc;
    }

    return NULL;
}

void enviar_segfault(void)
{
    pthread_mutex_lock(&mutex_estado_cpu);

    int pid_fault = PID;

    anteriorPid = pid_fault;
    PID = -1;
    enSyscall = false;
    huboInterrupcion = false;
    tipoInterrupcion = -1;

    pthread_mutex_unlock(&mutex_estado_cpu);

    t_paquete *paquete = crear_paquete(SEG_FAULT);
    agregar_a_paquete(paquete, &pid_fault, sizeof(int));
    enviar_paquete(paquete, fd_kernel_scheduler);
    eliminar_paquete(paquete);

    log_error(cpu_log, "PID %d desalojado por segmentation fault", pid_fault);
}
int tamanio_registro(char *reg)
{
    if (strcmp(reg, "AX") == 0)
        return sizeof(uint8_t);
    if (strcmp(reg, "BX") == 0)
        return sizeof(uint8_t);
    if (strcmp(reg, "CX") == 0)
        return sizeof(uint8_t);
    if (strcmp(reg, "DX") == 0)
        return sizeof(uint8_t);

    if (strcmp(reg, "EAX") == 0)
        return sizeof(uint32_t);
    if (strcmp(reg, "EBX") == 0)
        return sizeof(uint32_t);
    if (strcmp(reg, "ECX") == 0)
        return sizeof(uint32_t);
    if (strcmp(reg, "EDX") == 0)
        return sizeof(uint32_t);
    if (strcmp(reg, "pc") == 0)
        return sizeof(uint32_t);

    return -1;
}
void actualizarTablaDeSegmentos()
{
    t_paquete *paquete = crear_paquete(TABLA_SEGMENTOS);
    agregar_a_paquete(paquete, &PID, sizeof(int));
    enviar_paquete(paquete, fd_kernel_memory);
    eliminar_paquete(paquete);
    log_info(cpu_log, "LE SOLICITE A KERNEL MEMORY QUE ME ACTUALICE LA TABLA DE SEGMENTOS DEL PID %d", PID);
    sem_wait(&sem_tabla);
}
int mmu(uint32_t dir_logica, uint32_t tamanio_operacion, t_tabla_segmentos *tabla)
{
    if (tabla == NULL || tamMaxSegmento <= 0)
        return -3;

    uint32_t numero_segmento = dir_logica / (uint32_t)tamMaxSegmento;
    uint32_t desplazamiento = dir_logica % (uint32_t)tamMaxSegmento;

    t_segmento *segmento = NULL;

    for (int i = 0; i < tabla->cantidad_segmentos; i++)
    {
        if (tabla->segmentos[i].numero_segmento == (int)numero_segmento)
        {
            segmento = &tabla->segmentos[i];
            break;
        }
    }

    if (segmento == NULL)
        return -1;

    if (tamanio_operacion > (uint32_t)segmento->tamanio ||
        desplazamiento > (uint32_t)segmento->tamanio - tamanio_operacion)
    {
        return -2;
    }

    return segmento->base + (int)desplazamiento;
}
t_list *buscar_fds_ms(int dir_fisica, int tam_operacion)
{
    t_list *accesos = list_create();

    int restante = tam_operacion;
    int actual = dir_fisica;

    for (int i = 0; i < cantidad_memorias && restante > 0; i++)
    {
        t_ms_cliente *ms = list_get(lista_ms, i);

        int base = ms->dir_inicio;
        int limite = base + ms->tamanio;

        // ¿interseca con el rango que necesito?
        if (actual < limite && (actual + restante) > base)
        {
            int inicio = (actual > base) ? actual : base;
            int offset = inicio - base;

            int disponible = limite - inicio;
            int a_usar = (disponible < restante) ? disponible : restante;

            t_acceso_ms *acceso = malloc(sizeof(t_acceso_ms));
            acceso->fd = fds_memorias[ms->id];
            acceso->offset = offset;
            acceso->size = a_usar;

            list_add(accesos, acceso);

            restante -= a_usar;
            actual += a_usar;
        }
    }

    return accesos;
}

/* void execute_move_in(char *registroDatos)
{
    int dir_logica = r->SI;
    bool es8bits = false;
    int tam = 32;
    void *reg = obtener_registro(r, registroDatos, &es8bits);
    if (es8bits)
    {
        tam = 8;
    }
    int dir_fisica = mmu(dir_logica, tamMaxSegmento, tabla_de_segmentos, es8bits);
    if (dir_fisica == -1)
    {
        log_error(cpu_log, "SEGMENTATION FAULT. SEGMENETO INVALIDO");
        return;
    }
    if (dir_fisica == -2)
    {
        log_error(cpu_log, "SEGMENTATION FAULT. EXCEDE DEL LIMITE DEL SEGMENTO");
    }
    t_list* fd_ms = buscar_fd_ms(dir_fisica, tam);
    for(int i=0;i < list_size(fd_ms),i++){
        t_acceso_ms* acceso_aux=list_get(fd_ms,i);
        enviar_solicitud_de_lectura(acceso_aux->offset, acceso_aux->fd, acceso_aux->size);
    }
    sem_wait(&sem_pedido_lectura);

    if (es8bits)
        *(uint8_t *)reg = (uint8_t)valorLeidoEnMoveIn;
    else
        *(uint32_t *)reg = valorLeidoEnMoveIn;
} */
bool execute_move_in(char *registroDatos)
{
    int dir_logica = r->SI;
    bool es8bits = 1;
    int tam_bits = 32;

    void *reg = obtener_registro(r, registroDatos, &es8bits);
    int tam_bytes = es8bits ? sizeof(uint8_t) : sizeof(uint32_t);
    int dir_fisica = mmu(r->SI, tam_bytes, tablaDeSegmentos);

    if (dir_fisica == -1)
    {
        log_error(cpu_log, "SEGMENTATION FAULT. SEGMENTO INVALIDO");
        enviar_segfault();
        return false;
    }
    if (dir_fisica == -2)
    {
        log_error(cpu_log, "SEGMENTATION FAULT. EXCEDE LIMITE");
        enviar_segfault();
        return false;
    }
    // int tam_bytes = tam_bits / 8;
    t_list *accesos = buscar_fds_ms(dir_fisica, tam_bytes);

    if (list_is_empty(accesos))
    {
        log_error(cpu_log, "No se encontraron memory sticks para la direccion");
        list_destroy(accesos);
        return false;
    }

    // 🔴 crear request
    t_request *req = malloc(sizeof(t_request));
    req->id = generar_id_request(); // tenés que implementarlo
    req->pendientes = list_size(accesos);
    req->buffer = malloc(tam_bytes);

    sem_init(&req->sem_fin, 0, 0);
    pthread_mutex_init(&req->lock, NULL);

    registrar_request(req); // 🔴 tabla global de requests

    // 🔴 enviar pedidos
    int offset_logico = 0;

    for (int i = 0; i < list_size(accesos); i++)
    {
        t_acceso_ms *acc = list_get(accesos, i);

        enviar_solicitud_de_lectura(
            acc->fd,
            req->id,
            offset_logico,
            acc->offset,
            acc->size);

        offset_logico += acc->size;
    }

    // esperar a que lleguen TODOS
    sem_wait(&req->sem_fin);
    if (es8bits)
    {
        *(uint8_t *)reg = *(uint8_t *)req->buffer;
    }
    else
    {
        *(uint32_t *)reg = *(uint32_t *)req->buffer;
    }
    // copiar al registro

    uint32_t valor_log = es8bits ? *(uint8_t *)req->buffer : *(uint32_t *)req->buffer;
    log_info(cpu_log, "PID: %d - Acción: LEER - Dirección Física: %d - Valor: %d", PID, dir_fisica, valor_log);

    eliminar_request(req->id);
    free(req->buffer);
    pthread_mutex_destroy(&req->lock);
    sem_destroy(&req->sem_fin);
    free(req);

    list_destroy_and_destroy_elements(accesos, free);
    return true;
}
void enviar_solicitud_de_lectura(int fd, int id_req, int offset_logico, int offset_ms, int size)
{
    t_paquete *paquete = crear_paquete(MOVE_IN);

    agregar_a_paquete(paquete, &id_req, sizeof(int));
    agregar_a_paquete(paquete, &offset_logico, sizeof(int));
    agregar_a_paquete(paquete, &offset_ms, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));

    enviar_paquete(paquete, fd);
    eliminar_paquete(paquete);
}
bool execute_move_out(char *registroDatos)
{
    int dir_logica = r->DI;
    bool es8bits = true;
    int tam_bits = 32;

    void *reg = obtener_registro(r, registroDatos, &es8bits);
    if (es8bits)
        tam_bits = 8;

    int tam_bytes = es8bits ? sizeof(uint8_t) : sizeof(uint32_t);
    int dir_fisica = mmu(r->DI, tam_bytes, tablaDeSegmentos);

    if (dir_fisica == -1)
    {
        log_error(cpu_log, "SEGMENTATION FAULT. SEGMENTO INVALIDO");
        enviar_segfault();
        return false;
    }
    if (dir_fisica == -2)
    {
        log_error(cpu_log, "SEGMENTATION FAULT. EXCEDE LIMITE");
        enviar_segfault();
        return false;
    }

    // 🔴 dividir en accesos
    t_list *accesos = buscar_fds_ms(dir_fisica, tam_bytes);

    if (list_is_empty(accesos))
    {
        log_error(cpu_log, "No se encontraron memory sticks");
        list_destroy(accesos);
        return false;
    }

    // 🔴 armar buffer fuente
    void *buffer = malloc(tam_bytes);

    if (es8bits)
        *(uint8_t *)buffer = *(uint8_t *)reg;
    else
        *(uint32_t *)buffer = *(uint32_t *)reg;

    // 🔴 crear request
    t_request *req = malloc(sizeof(t_request));
    req->id = generar_id_request();
    req->pendientes = list_size(accesos);

    sem_init(&req->sem_fin, 0, 0);
    pthread_mutex_init(&req->lock, NULL);

    registrar_request(req);

    // 🔴 enviar escrituras
    int offset_logico = 0;

    for (int i = 0; i < list_size(accesos); i++)
    {
        t_acceso_ms *acc = list_get(accesos, i);
        log_info(cpu_log, "fd %d id %d offset_log %d offset %d size %d", acc->fd, req->id, offset_logico, acc->offset, acc->size);
        enviar_solicitud_de_escritura(
            acc->fd,
            req->id,
            offset_logico,
            acc->offset,
            acc->size,
            buffer);

        offset_logico += acc->size;
    }
    uint32_t valor_log = es8bits ? *(uint8_t *)buffer : *(uint32_t *)buffer;
    log_info(cpu_log, "PID: %d - Acción: ESCRIBIR - Dirección Física: %d - Valor: %d", PID, dir_fisica, valor_log);
    // log_info(cpu_log, "PID: %d - Acción: ESCRIBIR - Dirección Física: %d - Valor: %d", PID, dir_fisica,  *(uint32_t *)buffer);

    // esperar a que TODAS terminen
    sem_wait(&req->sem_fin);

    eliminar_request(req->id);
    pthread_mutex_destroy(&req->lock);
    sem_destroy(&req->sem_fin);
    free(req);
    free(buffer);

    list_destroy_and_destroy_elements(accesos, free);
    return true;
}
bool execute_copy_mem(char *registroTamanio)
{
    int es8bits = 0;
    void *registro = obtener_registro(r, registroTamanio, &es8bits);

    if (registro == NULL)
    {
        log_error(cpu_log, "Registro inválido en COPY_MEM: %s", registroTamanio);
        return false;
    }

    uint32_t tamanio = es8bits ? *(uint8_t *)registro : *(uint32_t *)registro;
    if (tamanio == 0)
    {
        log_info(cpu_log, "COPY_MEM con tamaño 0");
        return true;
    }
    int dir_fisica_si = mmu(r->SI, tamanio, tablaDeSegmentos);
    int dir_fisica_di = mmu(r->DI, tamanio, tablaDeSegmentos);

    if (dir_fisica_si < 0 || dir_fisica_di < 0)
    {
        log_error(cpu_log, "SEGMENTATION FAULT en COPY_MEM");
        enviar_segfault();
        return false;
    }

    t_list *accesos_lectura = buscar_fds_ms(dir_fisica_si, tamanio);
    t_list *accesos_escritura = buscar_fds_ms(dir_fisica_di, tamanio);

    if (accesos_lectura == NULL || accesos_escritura == NULL)
    {
        log_error(cpu_log, "No se pudo cubrir COPY_MEM con Memory Sticks");
        // Liberar listas no nulas.
        return false;
    }

    t_request *lectura = malloc(sizeof(t_request));
    lectura->id = generar_id_request();
    lectura->pendientes = list_size(accesos_lectura);
    lectura->buffer = malloc(tamanio);

    sem_init(&lectura->sem_fin, 0, 0);
    pthread_mutex_init(&lectura->lock, NULL);
    registrar_request(lectura);

    int offset = 0;

    for (int i = 0; i < list_size(accesos_lectura); i++)
    {
        t_acceso_ms *acceso = list_get(accesos_lectura, i);
        enviar_solicitud_de_lectura(acceso->fd, lectura->id, offset, acceso->offset, acceso->size);
        offset += acceso->size;
    }

    sem_wait(&lectura->sem_fin);

    t_request *escritura = malloc(sizeof(t_request));
    escritura->id = generar_id_request();
    escritura->pendientes = list_size(accesos_escritura);
    escritura->buffer = NULL;

    sem_init(&escritura->sem_fin, 0, 0);
    pthread_mutex_init(&escritura->lock, NULL);
    registrar_request(escritura);

    offset = 0;

    for (int i = 0; i < list_size(accesos_escritura); i++)
    {
        t_acceso_ms *acceso = list_get(accesos_escritura, i);
        enviar_solicitud_de_escritura(acceso->fd, escritura->id, offset, acceso->offset, acceso->size, lectura->buffer);
        offset += acceso->size;
    }

    sem_wait(&escritura->sem_fin);

    eliminar_request(lectura->id);
    eliminar_request(escritura->id);

    free(lectura->buffer);
    pthread_mutex_destroy(&lectura->lock);
    pthread_mutex_destroy(&escritura->lock);
    sem_destroy(&lectura->sem_fin);
    sem_destroy(&escritura->sem_fin);
    free(lectura);
    free(escritura);

    list_destroy_and_destroy_elements(accesos_lectura, free);
    list_destroy_and_destroy_elements(accesos_escritura, free);

    return true;
}
void enviar_solicitud_de_escritura(int fd, int id_req, int offset_logico, int offset_ms, int size, void *buffer)
{
    t_paquete *paquete = crear_paquete(MOVE_OUT);

    agregar_a_paquete(paquete, &id_req, sizeof(int));
    agregar_a_paquete(paquete, &offset_ms, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));

    agregar_a_paquete(paquete, buffer + offset_logico, size);

    enviar_paquete(paquete, fd);

    log_info(cpu_log, "ENVIE WRITE A MS (id_req=%d)", id_req);

    eliminar_paquete(paquete);
}
void enviar_solicitud_de_escritura_copy_mem(int fd, int id_req, int offset_logico, int offset_ms, int size, void *buffer)
{
    t_paquete *paquete = crear_paquete(MY_WRITE);

    agregar_a_paquete(paquete, &id_req, sizeof(int));
    agregar_a_paquete(paquete, &offset_ms, sizeof(int));
    agregar_a_paquete(paquete, &size, sizeof(int));

    agregar_a_paquete(paquete, buffer + offset_logico, size);

    enviar_paquete(paquete, fd);

    log_info(cpu_log, "WRITE id=%d offset_logico=%d size=%d", id_req, offset_logico, size);

    eliminar_paquete(paquete);
}
int generar_id_request()
{
    pthread_mutex_lock(&mutex_id);

    int id = next_request_id;
    next_request_id++;

    pthread_mutex_unlock(&mutex_id);

    return id;
}
void registrar_request(t_request *req)
{
    pthread_mutex_lock(&mutex_requests);

    list_add(requests_en_curso, req);

    pthread_mutex_unlock(&mutex_requests);
}
t_request *buscar_request(int id)
{
    pthread_mutex_lock(&mutex_requests);

    for (int i = 0; i < list_size(requests_en_curso); i++)
    {
        t_request *req = list_get(requests_en_curso, i);

        if (req->id == id)
        {
            pthread_mutex_unlock(&mutex_requests);
            return req;
        }
    }

    pthread_mutex_unlock(&mutex_requests);
    return NULL;
}
void eliminar_request(int id)
{
    pthread_mutex_lock(&mutex_requests);

    for (int i = 0; i < list_size(requests_en_curso); i++)
    {
        t_request *req = list_get(requests_en_curso, i);

        if (req->id == id)
        {
            list_remove(requests_en_curso, i);
            break;
        }
    }

    pthread_mutex_unlock(&mutex_requests);
}

void RegistroEsPc(char *operador)
{
    if (strcmp(operador, "PC") != 0)
    {
        // log_info(cpu_log,"no toque pc");
        PC++;
    }
    else
    {
        // log_info(cpu_log,"toquetee pc, asi que ahora lo actualizo a %d",r->pc);
        PC = r->pc;
    }
}
void meBloqueo()
{
    enSyscall = true;
    anteriorPid = PID;
    PID = -1;

    t_paquete *paqueteMemory = crear_paquete(ACTUALIZAR_CONTEXTO);
    agregar_a_paquete(paqueteMemory, &anteriorPid, sizeof(int));
    r->pc = PC;
    agregar_a_paquete(paqueteMemory, r, sizeof(t_registrosProcesos));
    enviar_paquete(paqueteMemory, fd_kernel_memory);
    eliminar_paquete(paqueteMemory);

    // log_warning(cpu_log, "ME VOY A BLOQUEAR, TOY EN SYSCALL");
    if (!huboInterrupcion)
    {
        // log_warning(cpu_log, "no hubo interrupcion, asi que me bloqueo yo");
        contador--;
        // log_error(cpu_log, "la cantidad del contador es %d", contador);
        sem_wait(&sem_interrupcion);
        // log_warning(cpu_log, "pase de aca cheeee");
        enSyscall = false;
        // huboInterrupcion = false;
        tipoInterrupcion = -1;
    }
    else
    {
        // log_warning(cpu_log, "si hubo interrupcion");
    }
}
void preparar_bloqueo_syscall()
{
    int pid_bloqueado;

    pthread_mutex_lock(&mutex_estado_cpu);

    enSyscall = true;

    pid_bloqueado = PID;
    pid_en_syscall = PID;
    anteriorPid = PID;

    r->pc = PC;
    PID = -1;

    pthread_mutex_unlock(&mutex_estado_cpu);

    t_paquete *paqueteMemory =
        crear_paquete(ACTUALIZAR_CONTEXTO);

    agregar_a_paquete(
        paqueteMemory,
        &pid_bloqueado,
        sizeof(int));

    agregar_a_paquete(
        paqueteMemory,
        r,
        sizeof(t_registrosProcesos));

    enviar_paquete(
        paqueteMemory,
        fd_kernel_memory);

    eliminar_paquete(paqueteMemory);
}
void esperar_nuevo_proceso()
{
    sem_wait(&sem_interrupcion);

    pthread_mutex_lock(&mutex_estado_cpu);

    if (PID == -1)
    {
        log_error(
            cpu_log,
            "sem_interrupcion desperto, pero no hay PID asignado");
    }

    enSyscall = false;
    huboInterrupcion = false;
    tipoInterrupcion = -1;

    int pid_actual = PID;

    pthread_mutex_unlock(&mutex_estado_cpu);

    log_info(
        cpu_log,
        "CPU continua ejecutando PID %d",
        pid_actual);
}
void finalizar_cpu()
{
    log_info(cpu_log, "FINALIZANDO CPU");
    pthread_mutex_destroy(&mutex_estado_cpu);
    sem_post(&sem_puertos);
    sem_post(&sem_interrupcion);
    sem_post(&sem_contexto);
    sem_post(&sem_instruccion);
    sem_post(&sem_sigo);
    sem_post(&sem_tam_max_segmento);
    sem_post(&sem_pedido_lectura);
    sem_post(&sem_tabla);

    free(instruccion_recibida);
    instruccion_recibida = NULL;

    free(r);
    r = NULL;

    if (tablaDeSegmentos != NULL)
    {
        free(
            tablaDeSegmentos->segmentos);

        tablaDeSegmentos->segmentos =
            NULL;

        free(tablaDeSegmentos);

        tablaDeSegmentos = NULL;
    }

    sem_destroy(&sem_puertos);
    sem_destroy(&sem_interrupcion);
    sem_destroy(&sem_contexto);
    sem_destroy(&sem_instruccion);
    sem_destroy(&sem_sigo);
    sem_destroy(&sem_tam_max_segmento);
    sem_destroy(&sem_pedido_lectura);
    sem_destroy(&sem_tabla);

    pthread_mutex_destroy(
        &mutex_requests);

    pthread_mutex_destroy(
        &mutex_id);
    if (puertos != NULL)
    {
        for (int i = 0; i < cantidad_puertos; i++)
            free(puertos[i]);

        free(puertos);
        puertos = NULL;
    }

    if (lista_ms != NULL)
    {
        list_destroy_and_destroy_elements(lista_ms, free);
        lista_ms = NULL;
    }

    if (requests_en_curso != NULL)
    {
        list_destroy(requests_en_curso);
        requests_en_curso = NULL;
    }
    if (cpu_config != NULL)
    {
        config_destroy(cpu_config);
        cpu_config = NULL;
    }

    if (cpu_log != NULL)
    {
        log_info(
            cpu_log,
            "CPU finalizada correctamente");

        log_destroy(cpu_log);
        cpu_log = NULL;
    }
}
bool ordenar_ms_por_inicio(void *a, void *b)
{
    return ((t_ms_cliente *)a)->dir_inicio < ((t_ms_cliente *)b)->dir_inicio;
}
void cancelar_requests_por_desconexion()
{
    pthread_mutex_lock(&mutex_requests);

    for (int i = 0; i < list_size(requests_en_curso); i++)
    {
        t_request *req = list_get(requests_en_curso, i);

        pthread_mutex_lock(&req->lock);
        req->fallo = true;
        pthread_mutex_unlock(&req->lock);

        sem_post(&req->sem_fin);
    }

    pthread_mutex_unlock(&mutex_requests);
}
