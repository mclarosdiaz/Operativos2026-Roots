#include "main.h"

t_list* conexiones_cpu;
t_list* conexiones_io;

int fd_server;

int main(int argc, char* argv[]) {
    
    if (argc < 2) { 
        printf("PASAR ARGUMENTOS"); 
        exit(EXIT_FAILURE); 
    } 

    char* archivo_config = argv[1]; 
    char* archivo_procesoInicial = argv[2];
    char* config = armar_path_completo("/home/utnso/so-deploy/tp-2025-2c-Bugbasters/kernel_scheduler/config", archivo_config); 

    inicializar_kernel(config);

    log_info(kernel_log, "PUERTO_ESCUCHA = %s", PUERTO_ESCUCHA);

    log_info(kernel_log, "Inicia kernel");

    fd_server = iniciar_servidor(PUERTO_ESCUCHA, kernel_log, "ESCUCHA INICIALIZADO");

    log_info(kernel_log, "fd_servidor devuelto: %d", fd_server);

    log_info(kernel_log, "Termine de inicializar"); 

   
    int* fd_server_ptr = malloc(sizeof(int));
    *fd_server_ptr = fd_server;




    return 0;
}
