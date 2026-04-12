#include <main.h>

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("PASAR ARGUMENTOS");
        exit(EXIT_FAILURE);
    }
    char *archivo_config = argv[1];
    char *config = armar_path_completo("/home/utnso/tp-2026-1c-Roots/kernel_memory/config", archivo_config);
    inicializar_kernel_memory(config);
    free(config);
    free(archivo_config);

    log_info(mem_logger, "PUERTO_ESCUCHA = %s", PUERTO_ESCUCHA);

    log_info(mem_logger, "Inicio Socket server");
    fd_server = iniciar_servidor(PUERTO_ESCUCHA, mem_logger, "ESCUCHA INICIALIZADO");

    int *fd_server_ptr = malloc(sizeof(int));
    *fd_server_ptr = fd_server;

    pthread_t hilo_aceptador;
    pthread_create(&hilo_aceptador, NULL, aceptar_conexiones, fd_server_ptr);
    pthread_detach(hilo_aceptador);
    return 0;
}
