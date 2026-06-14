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
    char* config = armar_path_completo("/home/utnso/tp-2026-1c-Roots/swap/src/",archivo_config);

    iniciar_swap(config);

    fd_memoria=crear_conexion(IP_MEMORIA,PUERTO_MEMORIA);
    if(fd_memoria==-1){
        log_error(swap_log,"No se pudo hacer la conexion de SWAP a MEMORIA");
        exit(EXIT_FAILURE);
    }
    t_paquete* paquete=crear_paquete(SWAP);
    int hola=1;
    agregar_a_paquete(paquete,&hola,sizeof(int));
    enviar_paquete(paquete,fd_memoria);
    eliminar_paquete(paquete);
    log_info(swap_log,"## Conectado a Kernel Memory");

    int* fd_memoria_ptr = malloc(sizeof(int));
    *fd_memoria_ptr = fd_memoria;

    pthread_t hilo_swap;
    if(pthread_create(&hilo_swap, NULL, atender_memoria, fd_memoria_ptr) != 0){
        log_error(swap_log, "No se pudo crear el hilo aceptador");
        free(fd_memoria_ptr);
        exit(EXIT_FAILURE);
    }
    pthread_join(hilo_swap, NULL);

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


void* atender_memoria(void* arg){
    t_memoria* conexion = (t_memoria*)arg;

    int fd_memoria= conexion->fd_memoria;
    log_warning(swap_log, "fd_memoria es %d", fd_memoria);

    bool control_key = 1;
    while (control_key){
        t_paquete* paquete = recibir_paquete(fd_memoria); //CUANDO ESTE EN UTILS FUNCIONARA

        if (paquete == NULL){
            log_warning(swap_log, "recibir_paquete devolvio NULL");
            break;
        }
        if (paquete->cod_op == 0){
            log_warning(swap_log, "paquete con cod_op==0 (posiblemente paquete vacio)");
            eliminar_paquete(paquete);
            continue;
        }

        int cod_op = paquete->cod_op;
        switch (cod_op){
            default:
            log_error(swap_log, "RECIBI ALGO DESCONOCIDO DE KERNEL");
            break;
        }
        eliminar_paquete(paquete);
        return;
    }
}


