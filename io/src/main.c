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
    int tipo = 2;
    if (send(fd_kernel,&tipo, sizeof(int), 0) <= 0){

        log_error(io_log, "Error al enviar tipo al kerne_lscheduler");
        exit(EXIT_FAILURE);
    }
    log_info(io_log,"## Conectado a Kernel Scheduler");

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













