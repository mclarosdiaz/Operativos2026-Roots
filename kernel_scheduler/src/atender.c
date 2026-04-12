#include "atender.h"

pthread_mutex_t mutex_lista_cpu;
pthread_mutex_t mutex_lista_io;
pthread_mutex_t mutex_id_io;

t_list* cpus_conectadas;
t_list* ios_conectadas;


void* atender_cpu(void* arg){
    t_cpu* conexion = (t_cpu*)arg;

    int fd_cpu= conexion->fd_cpu;
    log_warning(kernel_log, "fd_cpu control es %d", fd_cpu);

    bool control_key = 1;
    while (control_key){
        t_paquete* paquete = recibir_paquete(fd_cpu); //CUANDO ESTE EN UTILS FUNCIONARA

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
            case STDIN:  //AGREGAR AL ENUM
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
                break;
            case EXIT:
                break;
            default:
            log_error(kernel_log, "RECIBI ALGO DESCONOCIDO DE CPU");
            eliminar_paquete(paquete);
            log_error(kernel_log, "ELIMINE PAQUETE DESCONOCIDO");
            break;
        }
        return;
    }
}

void* atender_io(void* arg){
    t_io* conexion = (t_io*)arg;

    int fd_io = conexion->fd_io;
    log_warning(kernel_log, "fd_io control es %d", fd_io);

    bool control_key = 1;
    while (control_key){
        t_paquete* paquete = recibir_paquete(fd_io); //CUANDO ESTE EN UTILS FUNCIONARA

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
            case STDIN:  //AGREGAR AL ENUM
                break;
            case STDOUT:
                break;
            case SLEEP:
                break;
            default:
            log_error(kernel_log, "RECIBI ALGO DESCONOCIDO DE IO");
            eliminar_paquete(paquete);
            log_error(kernel_log, "ELIMINE PAQUETE DESCONOCIDO");
            break;
        }
        return;
    }
}

void aceptar_conexiones_cpu(int fd_cliente){

    t_cpu* conexion = malloc(sizeof(t_cpu));
    if (conexion == NULL) {
        close(fd_cliente);
        return;
    }

    int id_cpu_recibido;
    if(recv(fd_cliente, &id_cpu_recibido, sizeof(int), MSG_WAITALL) <= 0){
        log_error(kernel_log, "Error recibiendo ID de CPU");
        close(fd_cliente);
        free(conexion);
        return;
    }

    conexion->fd_cpu = fd_cliente;
    conexion->esta_ocupada = false;
    conexion->procesoEjecutando = -1;
    conexion->id = id_cpu_recibido;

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

    log_info(kernel_log, "## CPU %d Conectada", conexion->id);
    return;
}

void aceptar_conexiones_io(int fd_cliente){
    t_io* conexion = malloc(sizeof(t_io));
    if (conexion == NULL) {
        close(fd_cliente);
        return;
    }

    char tipo_io[20];
    if(recv(fd_cliente, tipo_io, sizeof(tipo_io), MSG_WAITALL) <= 0){
        log_error(kernel_log, "Error recibiendo tipo de io");
        close(fd_cliente);
        free(conexion);
        return;
    }

    conexion->fd_io = fd_cliente;
    conexion->id = id_io();
    conexion->tipo = strdup(tipo_io);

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

    log_info(kernel_log, "## IO %d Conectado", conexion->id);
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