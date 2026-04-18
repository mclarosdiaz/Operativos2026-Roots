#include "../headers/atender.h"

pthread_mutex_t mutex_lista_cpu;
pthread_mutex_t mutex_lista_io;
pthread_mutex_t mutex_lista_proceso;
pthread_mutex_t mutex_id_io;
pthread_mutex_t mutex_pid;

t_list* cpus_conectadas;
t_list* ios_conectadas;
t_list* lista_procesos;

t_queue* cola_new;
t_queue* cola_ready;
t_queue* cola_exec;
t_queue* cola_block;

sem_t sem_espacio_mem;

int memoria_disponible;


void* atender_cpu(void* arg){
    t_cpu* conexion = (t_cpu*)arg;

    int fd_cpu= conexion->fd_cpu;
    log_warning(kernel_log, "fd_cpu es %d", fd_cpu);

    bool control_key = 1;
    while (control_key){
        t_paquete* paquete = recibir_paquete(fd_cpu);

        if (paquete == NULL){
            log_warning(kernel_log, "recibir_paquete devolvio NULL");
            break;
        }
        if (paquete->cod_op == 0){
            log_warning(kernel_log, "paquete con cod_op==0 (posiblemente paquete vacio)");
            eliminar_paquete(paquete);
            continue;
        }

        int cod_op = paquete->cod_op;
        switch (cod_op){
            case ID:
                int id_cpu = deserializar_int(paquete);
                conexion->id = id_cpu;
                log_info(kernel_log, "## CPU %d Conectada", conexion->id);
                break;
            case STDIN: 
                break;
            case STDOUT:
                break;
            case SLEEP:
                break;
            case DESALOJO:
                break;
            case MUTEX_CREATE:
                break;
            case MUTEX_LOCK:
                break;
            case MUTEX_UNLOCK:
                break;
            case MEM_ALLOC:
                break;
            case MEM_FREE:
                break;
            case INIT_PROC:
                int desplazamiento = 0;
                char* path = NULL;
                int prioridad = 0;
                int tamanio = 0;
                deserializar_path_y_prioridad(paquete, &desplazamiento, &path, &prioridad);

                t_proceso* proceso = malloc(sizeof(t_proceso));
                proceso->pid = asignar_pid();
                proceso->prioridad = prioridad; //ME TIENE QUE ENVIAR LA PRIORIDAD CPU
                proceso->path_archivo = path; //CPU TAMB ME ENVIA PATH
                proceso->estado = NEW;

                pthread_mutex_lock(&mutex_lista_proceso);
                list_add(lista_procesos, proceso);
                pthread_mutex_unlock(&mutex_lista_proceso);

                //mutex cola new
                queue_push(cola_new, proceso);
                log_info(kernel_log, "Cree proceso %d con prioridad %d", proceso->pid, proceso->prioridad);

                t_paquete* paqueteMem = crear_paquete(NUEVO);
                agregar_a_paquete(paquete, &proceso->pid, sizeof(int));
                int tamanio2 = strlen(proceso->path_archivo) + 1;
                agregar_a_paquete(paquete, &tamanio, sizeof(int)); //AVISO A MEMORIA, mando PID y PATH
                agregar_a_paquete(paquete, proceso->path_archivo, tamanio2);
                log_info(kernel_log, "Mande aviso de pid %d a memoria", proceso->pid);
                break;
            case EXIT:
                int pid = deserializar_int(paquete);
                t_proceso* procesoN = sacar_proceso_por_pid(pid, cola_exec);
                finalizar_proceso(procesoN, "FINALIZO PROCESO");
                break;
            case BSOD:
                log_info(kernel_log, "Me llego confirmacion de BSOD de CPU, finalizando kernel...");
                finalizar_kernel();
                break;
            default:
            log_error(kernel_log, "RECIBI ALGO DESCONOCIDO DE CPU");
            break;
        }
        eliminar_paquete(paquete);
        return;
    }
}

void* atender_io(void* arg){
    t_io* conexion = (t_io*)arg;

    int fd_io = conexion->fd_io;
    log_warning(kernel_log, "fd_io es %d", fd_io);

    bool control_key = 1;
    while (control_key){
        t_paquete* paquete = recibir_paquete(fd_io);
        if (paquete == NULL){
            log_warning(kernel_log, "recibir_paquete devolvio NULL");
            break;
        }
        if (paquete->cod_op == 0){
            log_warning(kernel_log, "paquete con cod_op==0 (posiblemente paquete vacio)");
            eliminar_paquete(paquete);
            continue;
        }

        int cod_op = paquete->cod_op;
        switch (cod_op){
            case TIPO_IO:
                t_tipo_io tipoIO = deserializar_int(paquete);
                conexion->tipo = tipoIO;
                log_info(kernel_log, "## IO %d Conectada", conexion->tipo);
                break;
            case STDIN:  
                break;
            case STDOUT:
                break;
            case SLEEP:
                break;
            default:
            log_error(kernel_log, "RECIBI ALGO DESCONOCIDO DE IO");
            break;
        }
        eliminar_paquete(paquete);
        return;
    }
}

void* atender_memory(void* arg){
    bool control_key = 1;
    while (control_key){
        t_paquete* paquete = recibir_paquete(fd_memoria);

        if (paquete == NULL){
            log_warning(kernel_log, "recibir_paquete devolvio NULL");
            break;
        }
        if (paquete->cod_op == 0){
            log_warning(kernel_log, "paquete con cod_op==0 (posiblemente paquete vacio)");
            eliminar_paquete(paquete);
            continue;
        }

        int cod_op = paquete->cod_op;
        switch (cod_op){
            case BSOD:
                t_paquete* paquete = crear_paquete(BSOD);
                enviar_desalojo_total(paquete, fd_memoria); //envia un int a cada CPU para que desalojen
                break;
            case ERROR_SEGMENTO:
                int pid = deserializar_int(paquete);
                t_proceso* proceso = sacar_proceso_por_pid(pid, cola_block);
                finalizar_proceso(proceso, "ERROR SEGMENTO");
                break;
            case AMPLIACION_MEMORIA:
                int tamanio = deserializar_int(paquete);
                log_info(kernel_log, "Se amplio la memoria %d", tamanio);
                break;
            default:
                log_error(kernel_log, "RECIBI ALGO DESCONOCIDO DE MEMORY");
                break;
        }
        eliminar_paquete(paquete);
        return;
    }
}

void aceptar_conexiones_cpu(int fd_cliente){

    t_cpu* conexion = malloc(sizeof(t_cpu));
    if (conexion == NULL) {
        close(fd_cliente);
        return;
    }

    conexion->fd_cpu = fd_cliente;
    conexion->esta_ocupada = false;
    conexion->procesoEjecutando = -1;
    conexion->id = -1;

    pthread_mutex_lock(&mutex_lista_cpu);
    list_add(cpus_conectadas, conexion);
    pthread_mutex_unlock(&mutex_lista_cpu);

    pthread_t hilo_cpu;
    if(pthread_create(&hilo_cpu, NULL, atender_cpu, conexion) != 0){
        pthread_mutex_lock(&mutex_lista_cpu);
        list_remove_element(cpus_conectadas, conexion);
        pthread_mutex_unlock(&mutex_lista_cpu);

        log_error(kernel_log, "No se pudo crear hilo para CPU %d", conexion->id);
        close(fd_cliente);
        free(conexion);
        return;
    }
    pthread_detach(hilo_cpu);
    return;
}

void aceptar_conexiones_io(int fd_cliente){
    t_io* conexion = malloc(sizeof(t_io));
    if (conexion == NULL) {
        close(fd_cliente);
        return;
    }

    conexion->fd_io = fd_cliente;
    conexion->id = id_io();

    pthread_mutex_lock(&mutex_lista_io); 
    list_add(ios_conectadas, conexion);
    pthread_mutex_unlock(&mutex_lista_io);

    pthread_t hilo_io;
    if (pthread_create(&hilo_io, NULL, atender_io, conexion) != 0){
        pthread_mutex_lock(&mutex_lista_io);
        list_remove_element(ios_conectadas, conexion);
        pthread_mutex_unlock(&mutex_lista_io);

        log_error(kernel_log, "No se pudo crear hilo para IO %d", conexion->id);
        close(fd_cliente);
        free(conexion);
        return;
    }
    pthread_detach(hilo_io);
    return;
}

void* aceptar_conexiones(void* arg){
    int fd_servidor = *(int *)arg;
    free(arg);
    log_info(kernel_log, "Iniciando hilo aceptador con fd: %d", fd_servidor);

    while (1){
        int fd_cliente = accept(fd_servidor, NULL, NULL);

        if(fd_cliente == -1){
            log_error(kernel_log, "Error en accept()");
            continue;
        }

        int tipo_cliente;
        if(recv(fd_cliente, &tipo_cliente, sizeof(int), MSG_WAITALL) <= 0){
            log_error(kernel_log, "Error recibiendo tipo de cliente");
            close(fd_cliente);
            continue;
        }

        switch (tipo_cliente) {
            case 1:
                aceptar_conexiones_cpu(fd_cliente);
                break;
            case 2:
                aceptar_conexiones_io(fd_cliente);
                break;
            default:
                log_warning(kernel_log, "Cliente desconocido. Tipo recibido: %d", tipo_cliente);
                close(fd_cliente);
                break;
        }
    }
    return NULL;
}

int sgte_id = 0;
int id_io(){
    pthread_mutex_lock(&mutex_id_io);
    int id = sgte_id++;
    pthread_mutex_unlock(&mutex_id_io);
    return id;
}

void enviar_desalojo_total(t_paquete* paquete, t_list* lista_cpus){
    int aviso = 1;
    for(int i = 0 ; i<list_size(lista_cpus); i++){
        t_cpu* cpu = list_get(lista_cpus, i);
        agregar_a_paquete(paquete,&aviso,sizeof(int));
        enviar_paquete(paquete, cpu->fd_cpu);
        eliminar_paquete(paquete);
    }
    return;
}

void finalizar_kernel(){
    if(fd_memoria != -1) close(fd_memoria);

    for(int i = 0 ; i<list_size(cpus_conectadas); i++){
        t_cpu* cpu = list_get(cpus_conectadas, i);
        if(cpu->fd_cpu != -1) close(cpu->fd_cpu);
    }

    for(int i = 0 ; i<list_size(ios_conectadas); i++){
        t_io* io = list_get(ios_conectadas, i);
        if(io->fd_io != -1) close(io->fd_io);
    }

    queue_destroy_and_destroy_elements(cola_new,free);
    queue_destroy_and_destroy_elements(cola_ready,free);
    queue_destroy_and_destroy_elements(cola_block,free);

    list_destroy_and_destroy_elements(cpus_conectadas, free);
    list_destroy_and_destroy_elements(ios_conectadas, free);

    // pthread_mutex_destroy(...)
    // sem_destroy(...)
    log_destroy(kernel_log);
    config_destroy(kernel_config);

    exit(EXIT_FAILURE);
}

int sgte_pid = 1;
int asignar_pid(){
    pthread_mutex_lock(&mutex_pid);
    int id = sgte_pid++;
    pthread_mutex_unlock(&mutex_pid);
    return id;
}

void deserializar_path_y_prioridad(t_paquete* paquete, int* desplazamiento, char** path, int* prioridad){
    int tamanio = 0;

    // 1. leer tamaño del string
    memcpy(&tamanio, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);

    // 2. leer string
    *path = malloc(tamanio);
    if (*path == NULL) return;

    memcpy(*path, paquete->buffer->stream + *desplazamiento, tamanio);
    *desplazamiento += tamanio;

    // 3. leer prioridad
    memcpy(prioridad, paquete->buffer->stream + *desplazamiento, sizeof(int));
    *desplazamiento += sizeof(int);
}

t_proceso* crear_proceso(char* path){
    t_proceso* proceso = malloc(sizeof(t_proceso));
    proceso->pid = 0;
    proceso->prioridad = 0;
    proceso->path_archivo = strdup(path);
    return proceso;
}

void destruir_proceso(void* elem){
    t_proceso* proceso = elem;
    if (proceso == NULL) return;

    free(proceso->path_archivo);
    free(proceso);
}

void finalizar_proceso(t_proceso* proceso, char* motivo){
    proceso->estado = EXIT_E;

    log_info(kernel_log, "## (%d) finalizo su ejecucion con motivo de %s", proceso->pid, motivo);

    t_paquete* paquete = crear_paquete(FINALIZAR_PROCESO);
    agregar_a_paquete(paquete, &(proceso->pid), sizeof(int));
    enviar_paquete(paquete, fd_memoria);
    eliminar_paquete(paquete);

    destruir_proceso(proceso);
}


//CHEQUEAR ESTO NOC SI ESTA BIEN
t_proceso* sacar_proceso_por_pid(int pid_buscado, t_queue* cola){
    t_proceso* procesoFinal;
    for(int i = 0; list_size(cola->elements); i++){
        t_proceso* proceso = list_get(cola->elements, i);
        if(proceso->pid == pid_buscado){
            procesoFinal = proceso;
            //mutex block
            list_remove_element(cola->elements, procesoFinal);
            log_info(kernel_log, "elimine pid %d de la cola %s",proceso->pid, cola);
            break;
        }
    }
    return procesoFinal;
}