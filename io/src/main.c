#include "main.h"

t_log* io_log;
t_config* io_config;
char* LOG_LEVEL;
char* IP_KERNEL;
char* PUERTO_KERNEL;
int fd_kernel;

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Validación de argumentos mínima");
        exit(EXIT_FAILURE);
    }
    char* archivo_config= argv[1];
    char* tipo_io= argv[2];
    char* config = armar_path_completo("/home/utnso/tp-2026-1c-Roots/io/",archivo_config);

    iniciar_io(config);

    fd_kernel=crear_conexion(IP_KERNEL,PUERTO_KERNEL);
    if(fd_kernel==-1){
        log_error(io_log,"No se pudo hacer la conexion de IO a KERNEL");
        exit(EXIT_FAILURE);
    }
    int hand_shake = 2;
    if (send(fd_kernel,&hand_shake, sizeof(int), 0) <= 0){

        log_error(io_log, "Error al enviar tipo al kernel_scheduler");
        exit(EXIT_FAILURE);
    }
    log_info(io_log,"## Conectado a Kernel Scheduler");

    t_tipo tipo = convertir_char_a_tipo (tipo_io);

    t_paquete* paquete = crear_paquete(TIPO_IO);
    agregar_a_paquete(paquete,&tipo,sizeof(int));
    enviar_paquete(paquete,fd_kernel);
    eliminar_paquete(paquete);

    int* fd_kernel_ptr = malloc(sizeof(int));
    *fd_kernel_ptr = fd_kernel;

    pthread_t hilo_io;
    if(pthread_create(&hilo_io, NULL, atender_kernel, fd_kernel_ptr) != 0){
        log_error(io_log, "No se pudo crear el hilo aceptador");
        free(fd_kernel_ptr);
        exit(EXIT_FAILURE);
    }
    pthread_join(hilo_io, NULL);


    return 0;
}

void iniciar_logger(){
    io_log = log_create("io.log","IO.log",true,LOG_LEVEL_INFO);
    if(io_log==NULL){
        log_error(io_log,"Error inicializando el log de IO");
        exit(EXIT_FAILURE);
    }
    return;
}

void iniciar_config(char* config_path){
    io_config = config_create("io.config");
    if(io_config==NULL){
		log_error(io_config,"Error inicializando el config de IO");
		exit(EXIT_FAILURE);
	}

    LOG_LEVEL= config_get_string_value(io_config,"LOG_LEVEL");
    IP_KERNEL= config_get_string_value(io_config,"IP_KERNEL");
    PUERTO_KERNEL= config_get_string_value(io_config,"PUERTO_KERNEL");

	return;
}

void iniciar_io(char* config_path){
    iniciar_logger();
    iniciar_config(config_path);
   return;
}


void* atender_kernel(void* arg){
    t_kernel* conexion = (t_kernel*)arg;

    int fd_kernel= conexion->fd_kernel;
    log_warning(io_log, "fd_kernel es %d", fd_kernel);

    bool control_key = 1;
    while (control_key){
        t_paquete* paquete = recibir_paquete(fd_kernel); //CUANDO ESTE EN UTILS FUNCIONARA

        if (paquete == NULL){
            log_warning(io_log, "recibir_paquete devolvio NULL");
            break;
        }
        if (paquete->cod_op == 0){
            log_warning(io_log, "paquete con cod_op==0 (posiblemente paquete vacio)");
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
            log_error(io_log, "RECIBI ALGO DESCONOCIDO DE KERNEL");
            break;
        }
        eliminar_paquete(paquete);
        return;
    }
}


t_tipo convertir_char_a_tipo (char* tipo){
    if(strcmp(tipo,"SLEEP")== 0) return IO_SLEEP;
    if(strcmp(tipo,"STDIN")== 0) return IO_STDIN;
    if(strcmp(tipo,"STDOUT")== 0) return IO_STDOUT;
    return -1;
}







