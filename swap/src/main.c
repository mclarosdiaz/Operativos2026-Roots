#include "main.h"

t_log* swap_log;
t_config* swap_config;
int fd_memoria;
char* LOG_LEVEL;
char* SWAP_FILE_PATH;
int SWAP_FILE_SIZE;
int BLOCK_SIZE;
char* IP_MEMORIA;
char* PUERTO_MEMORIA;

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Validación de argumentos mínima");
        exit(EXIT_FAILURE);
    }
    char* archivo_config= argv[1];
    char* config = armar_path_completo("/home/utnso/tp-2026-1c-Roots/swap/",archivo_config);

    iniciar_swap(config);

    fd_memoria=crear_conexion(IP_MEMORIA,PUERTO_MEMORIA);
    if(fd_memoria==-1){
        log_error(swap_log,"No se pudo hacer la conexion de SWAP a MEMORIA");
        exit(EXIT_FAILURE);
    }
    log_info(swap_log,"## Conectado a Kernel Memory");
    return 0;
}

void iniciar_logger(){
    swap_log = log_create("swap.log","SWAP.log",true,LOG_LEVEL_INFO);
    if(swap_log==NULL){
        log_error(swap_log,"Error inicializando el log de SWAP");
        exit(EXIT_FAILURE);
    }
    return;
}

void iniciar_config(char* config_path){
    swap_config = config_create("swap.config");
    if(swap_config==NULL){
		log_error(swap_config,"Error inicializando el config de SWAP");
		exit(EXIT_FAILURE);
	}

    LOG_LEVEL= config_get_string_value(swap_config,"LOG_LEVEL");
    SWAP_FILE_PATH= config_get_string_value(swap_config,"SWAP_FILE_PATH");
    SWAP_FILE_SIZE= config_get_int_value(swap_config,"SWAP_FILE_SIZE");
    BLOCK_SIZE= config_get_int_value(swap_config,"BLOCK_SIZE");
    IP_MEMORIA= config_get_string_value(swap_config,"IP_MEMORIA");
    PUERTO_MEMORIA= config_get_string_value(swap_config,"PUERTO_MEMORIA");

	return;
}

void iniciar_swap(char* config_path){
    iniciar_logger();
    iniciar_config(config_path);
   return;
}
