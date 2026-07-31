#include "main.h"

t_log *swap_log;
t_config *swap_config;
int fd_memoria;
char *LOG_LEVEL;
char *SWAP_FILE_PATH;
int SWAP_FILE_SIZE;
int BLOCK_SIZE;
char *IP_MEMORIA;
char *PUERTO_MEMORIA;

pthread_mutex_t mutex_swap = PTHREAD_MUTEX_INITIALIZER;

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("Validación de argumentos mínima");
        exit(EXIT_FAILURE);
    }
    char *archivo_config = argv[1];
    char *config = armar_path_completo("/home/utnso/so-deploy/so-deploy/tp-2026-1c-Roots/swap/src/", archivo_config);

    iniciar_swap(config);
    free(config);

    fd_memoria = crear_conexion(IP_MEMORIA, PUERTO_MEMORIA);
    if (fd_memoria == -1)
    {
        log_error(swap_log, "No se pudo hacer la conexion de SWAP a MEMORIA");
        exit(EXIT_FAILURE);
    }
    t_paquete *paquete = crear_paquete(SWAP);
    int hola = 1;
    agregar_a_paquete(paquete, &hola, sizeof(int));
    enviar_paquete(paquete, fd_memoria);
    eliminar_paquete(paquete);
    log_info(swap_log, "## Conectado a Kernel Memory");
    t_paquete *paquete_info = crear_paquete(SWAP_DATA); // swap data
    agregar_a_paquete(paquete_info, &BLOCK_SIZE, sizeof(int));
    agregar_a_paquete(paquete_info, &SWAP_FILE_SIZE, sizeof(int));
    enviar_paquete(paquete_info, fd_memoria);
    eliminar_paquete(paquete_info);

    int *fd_memoria_ptr = malloc(sizeof(int));

    if (fd_memoria_ptr == NULL)
    {
        log_error(swap_log, "No se pudo reservar memoria");
        exit(EXIT_FAILURE);
    }

    *fd_memoria_ptr = fd_memoria;

    pthread_t hilo_swap;
    if (pthread_create(&hilo_swap, NULL, atender_memoria, fd_memoria_ptr) != 0)
    {
        log_error(swap_log, "No se pudo crear el hilo aceptador");
        free(fd_memoria_ptr);
        exit(EXIT_FAILURE);
    }
    pthread_join(hilo_swap, NULL);

    pthread_mutex_destroy(&mutex_swap);
    config_destroy(swap_config);
    log_destroy(swap_log);

    return EXIT_SUCCESS;
}

void iniciar_logger()
{
    swap_log = log_create("swap.log", "SWAP.log", true, LOG_LEVEL_INFO);
    if (swap_log == NULL)
    {
        // log_error(swap_log,"Error inicializando el log de SWAP");
        exit(EXIT_FAILURE);
    }
    return;
}

void iniciar_config(char *config_path)
{
    swap_config = config_create(config_path);
    if (swap_config == NULL)
    {
        log_error(swap_log, "Error inicializando el config de SWAP");
        exit(EXIT_FAILURE);
    }

    LOG_LEVEL = config_get_string_value(swap_config, "LOG_LEVEL");
    SWAP_FILE_PATH = config_get_string_value(swap_config, "SWAP_FILE_PATH");
    SWAP_FILE_SIZE = config_get_int_value(swap_config, "SWAP_FILE_SIZE");
    BLOCK_SIZE = config_get_int_value(swap_config, "BLOCK_SIZE");
    IP_MEMORIA = config_get_string_value(swap_config, "IP_MEMORIA");
    PUERTO_MEMORIA = config_get_string_value(swap_config, "PUERTO_MEMORIA");

    return;
}

void iniciar_swap(char *config_path)
{
    iniciar_logger();
    iniciar_config(config_path);

    if (SWAP_FILE_SIZE <= 0)
    {
        log_error(swap_log, "SWAP_FILE_SIZE invalido: %d", SWAP_FILE_SIZE);
        exit(EXIT_FAILURE);
    }

    if (BLOCK_SIZE <= 0)
    {
        log_error(swap_log, "BLOCK_SIZE invalido: %d", BLOCK_SIZE);
        exit(EXIT_FAILURE);
    }

    if (SWAP_FILE_SIZE % BLOCK_SIZE != 0)
    {
        log_error(swap_log, "SWAP_FILE_SIZE (%d) no es divisible por BLOCK_SIZE (%d)",
                  SWAP_FILE_SIZE, BLOCK_SIZE);
        exit(EXIT_FAILURE);
    }

    FILE *f = fopen(SWAP_FILE_PATH, "wb");

    if (f == NULL)
    {
        log_error(swap_log, "No se pudo crear el archivo de SWAP en %s", SWAP_FILE_PATH);
        exit(EXIT_FAILURE);
    }

    fseek(f, SWAP_FILE_SIZE - 1, SEEK_SET);
    fputc('\0', f);
    fclose(f);

    log_info(swap_log, "SWAP inicializado correctamente");
    return;
}

bool escribir_bloque(int numero_bloque, const void *contenido, int tamanio)
{
    int max_bloques = SWAP_FILE_SIZE / BLOCK_SIZE;

    if (numero_bloque < 0 || numero_bloque >= max_bloques)
    {
        log_error(swap_log, "Numero de bloque invalido: %d", numero_bloque);
        return false;
    }

    if (tamanio < 0 || tamanio > BLOCK_SIZE)
    {
        log_error(
            swap_log,
            "Tamaño invalido para bloque %d: %d, máximo %d",
            numero_bloque,
            tamanio,
            BLOCK_SIZE);
        return false;
    }

    void *bloque = calloc(1, BLOCK_SIZE);
    if (bloque == NULL)
    {
        log_error(swap_log, "No se pudo reservar memoria para el bloque");
        return false;
    }

    memcpy(bloque, contenido, tamanio);

    pthread_mutex_lock(&mutex_swap);

    FILE *f = fopen(SWAP_FILE_PATH, "r+b");
    if (f == NULL)
    {
        log_error(swap_log, "No se pudo abrir el archivo SWAP");

        pthread_mutex_unlock(&mutex_swap);
        free(bloque);
        return false;
    }

    long offset = (long)numero_bloque * BLOCK_SIZE;

    if (fseek(f, offset, SEEK_SET) != 0)
    {
        log_error(swap_log, "Error posicionándose en el bloque %d", numero_bloque);

        fclose(f);
        pthread_mutex_unlock(&mutex_swap);
        free(bloque);
        return false;
    }
    log_warning(
        swap_log,
        "ESCRIBIR bloque=%d tamanio=%d BLOCK_SIZE=%d",
        numero_bloque,
        tamanio,
        BLOCK_SIZE);

    size_t escritos = fwrite(bloque, 1, BLOCK_SIZE, f);

    fclose(f);
    pthread_mutex_unlock(&mutex_swap);
    free(bloque);

    if (escritos != (size_t)BLOCK_SIZE)
    {
        log_error(
            swap_log,
            "Se escribieron %zu de %d bytes en el bloque %d",
            escritos,
            BLOCK_SIZE,
            numero_bloque);
        return false;
    }

    log_info(
        swap_log,
        "## Escritura del bloque: %d - contenido útil: %d bytes",
        numero_bloque,
        tamanio);

    return true;
}
void *leer_bloque(int numero_bloque)
{
    int max_bloques = SWAP_FILE_SIZE / BLOCK_SIZE;
    if (numero_bloque < 0 || numero_bloque >= max_bloques)
    {
        log_error(swap_log, "Numero de bloque invalido: %d", numero_bloque);
        return NULL;
    }

    pthread_mutex_lock(&mutex_swap);

    FILE *f = fopen(SWAP_FILE_PATH, "rb");
    if (f == NULL)
    {
        log_error(swap_log, "No se pudo abrir el archivo de SWAP para lectura");
        pthread_mutex_unlock(&mutex_swap);
        return NULL;
    }

    void *buffer = malloc(BLOCK_SIZE);
    if (buffer == NULL)
    {
        log_error(swap_log, "No se pudo reservar memoria para leer bloque");
        fclose(f);
        pthread_mutex_unlock(&mutex_swap);
        return NULL;
    }

    long offset = (long)numero_bloque * BLOCK_SIZE;

    if (fseek(f, offset, SEEK_SET) != 0)
    {
        log_error(swap_log,
                  "Error posicionándose en el bloque %d",
                  numero_bloque);

        free(buffer);
        fclose(f);
        pthread_mutex_unlock(&mutex_swap);
        return NULL;
    }

    size_t leidos = fread(buffer, 1, BLOCK_SIZE, f);

    if (leidos != (size_t)BLOCK_SIZE)
    {
        log_error(swap_log, "Error leyendo bloque %d: se leyeron %zu de %d bytes", numero_bloque, leidos, BLOCK_SIZE);
        free(buffer);
        fclose(f);
        pthread_mutex_unlock(&mutex_swap);
        return NULL;
    }

    fclose(f);
    pthread_mutex_unlock(&mutex_swap);

    log_info(swap_log, "## Lectura del bloque: %d", numero_bloque);
    // log_info(swap_log, "lei esto %s", buffer);
    return buffer;
}

void *atender_memoria(void *arg)
{
    int fd_memoria = *(int *)arg;
    free(arg);
    log_info(swap_log, "Esperando pedidos de Kernel Memory");

    while (1)
    {
        t_paquete *paquete = recibir_paquete(fd_memoria);

        if (paquete == NULL)
        {
            log_warning(swap_log, "Kernel Memory desconectado. Finalizando swap");
            break;
        }

        int cod_op = paquete->cod_op;

        switch (cod_op)
        {
        case SWAPW:
        {
            int desplazamiento = 0;
            int *tamanio_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));

            if (tamanio_ptr == NULL)
            {
                log_error(swap_log, "Error extrayendo tamaño");
                break;
            }
            int tamanio = *tamanio_ptr;
            free(tamanio_ptr);

            int *num_bloque_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));

            if (num_bloque_ptr == NULL)
            {
                log_error(swap_log, "Error extrayendo num de bloque");
                break;
            }

            int numero_bloque = *num_bloque_ptr;
            free(num_bloque_ptr);

            if (tamanio <= 0 || tamanio > BLOCK_SIZE)
            {
                log_error(swap_log, "MS_WRITE invalido. Se esperaba %d bytes y se recibieron %d", BLOCK_SIZE, tamanio);
                t_paquete *respuesta = crear_paquete(MS_ERROR);
                enviar_paquete(respuesta, fd_memoria);
                eliminar_paquete(respuesta);
                break;
            }
            void *contenido = extraer_paquete(paquete, &desplazamiento, tamanio);

            if (contenido == NULL)
            {
                log_error(swap_log, "Error extrayendo contenido");
                break;
            }

            log_info(swap_log, "conteniodo a escribir es %s", contenido);
            bool ok = escribir_bloque(numero_bloque, contenido, tamanio);
            free(contenido);

            t_paquete *respuesta;
            if (ok)
            {
                respuesta = crear_paquete(SWAPW);
            }
            else
            {
                respuesta = crear_paquete(MS_ERROR);
            }

            agregar_a_paquete(respuesta, &numero_bloque, sizeof(int));
            enviar_paquete(respuesta, fd_memoria);
            eliminar_paquete(respuesta);

            break;
        }
        case SWAPR:
        {
            int desplazamiento = 0;

            int *num_bloque_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
            int numero_bloque = *num_bloque_ptr;
            free(num_bloque_ptr);
            log_info(swap_log, "el numero de bloque a leer es %d", numero_bloque);

            void *datos = leer_bloque(numero_bloque);

            if (datos == NULL)
            {
                log_error(swap_log, "Error leyendo bloque %d", numero_bloque);
                //eliminar_paquete(paquete);
                break;
            }

            t_paquete *respuesta = crear_paquete(SWAPR);
            agregar_a_paquete(respuesta, &BLOCK_SIZE, sizeof(int));
            agregar_a_paquete(respuesta, datos, BLOCK_SIZE);
            enviar_paquete(respuesta, fd_memoria);
            eliminar_paquete(respuesta);
            free(datos);

            break;
        }
        default:
            log_warning(swap_log, "Operacion desconocida de Kernel Memory: %d", cod_op);
            break;
        }

        eliminar_paquete(paquete);
    }

    close(fd_memoria);
    return NULL;
}
