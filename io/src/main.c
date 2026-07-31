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
    char* config = armar_path_completo("/home/utnso/so-deploy/so-deploy/tp-2026-1c-Roots/io/src/",archivo_config);

    iniciar_io(config);
    free(config);
    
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


    if(tipo == -1){
    log_error(io_log,"Tipo de IO invalido");
    exit(EXIT_FAILURE);
    }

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
    config_destroy(io_config);
    log_destroy(io_log);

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
    log_info(io_log, "intentando abrir config en: %s\n", config_path);
    io_config = config_create(config_path);
    log_info(io_log, "cree config");
    if(io_config==NULL){
		log_error(io_log,"Error inicializando el config de IO");
		exit(EXIT_FAILURE);
	}

    LOG_LEVEL= config_get_string_value(io_config,"LOG_LEVEL");
    IP_KERNEL= config_get_string_value(io_config,"IP_KERNEL");
    PUERTO_KERNEL= config_get_string_value(io_config,"PUERTO_KERNEL");

    log_info(io_log, "termine inicializar configs");

	return;
}

void iniciar_io(char* config_path){
    iniciar_logger();
    log_info(io_log, "inicialize logs");
    iniciar_config(config_path);
   return;
}


void* atender_kernel(void* arg){
    int fd_kernel = *(int*)arg;
    free(arg);
    log_warning(io_log, "fd_kernel es %d", fd_kernel);

    bool control_key = 1;
    while (control_key){
        t_paquete* paquete = recibir_paquete(fd_kernel); 

        if (paquete == NULL){
            log_warning(io_log, "Kernel Scheduler se desconectó. Finalizando módulo IO");
            break;
        }
        if (paquete->cod_op == 0){
            log_warning(io_log, "paquete con cod_op == 0 (posiblemente paquete vacio)");
            eliminar_paquete(paquete);
            continue;
        }

        int cod_op = paquete->cod_op;
        switch (cod_op){
            case STDIN: 
                funcion_stdin(fd_kernel,paquete); 
                break;
            case STDOUT:
                funcion_stdout(fd_kernel,paquete);
                break;
            case SLEEP:
                log_warning(io_log,"eh");
                funcion_sleep(fd_kernel,paquete);
                break;
            default:
            log_error(io_log, "RECIBI ALGO DESCONOCIDO DE KERNEL");
            break;
        }
        eliminar_paquete(paquete);
        
    }
    close(fd_kernel);
    return NULL;
}


t_tipo convertir_char_a_tipo (char* tipo){
    if(strcmp(tipo,"SLEEP")== 0) return IO_SLEEP;
    if(strcmp(tipo,"STDIN")== 0) return IO_STDIN;
    if(strcmp(tipo,"STDOUT") == 0) 
    {
        log_info(io_log,"soy stdout");
        return IO_STDOUT;}
        else{
            log_info(io_log,"no soy stdout");
        }

    return -1;
}


void funcion_stdin(int fd_kernel, t_paquete* paquete)
{
    int desplazamiento = 0;

    int* size_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int size = *size_ptr;
    free(size_ptr);

    int* pid_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int pid = *pid_ptr;
    free(pid_ptr);

    log_info(io_log, "## PID: %d - Inicio de IO", pid);
    log_info(io_log, "## PID: %d - Ingrese %d caracteres:", pid, size);

    char* input = malloc(size + 2); // +1 '\n' +1 '\0'
    fgets(input, size + 2, stdin);

    int len = strlen(input);

    if (len > 0 && input[len - 1] == '\n') {
        input[len - 1] = '\0';
        len--;
    }

    char* buffer = malloc(size);

    for (int i = 0; i < size; i++) {
        if (i < len) {
            buffer[i] = input[i];
        } else {
            buffer[i] = '\0';
        }
    }

    t_paquete* respuesta = crear_paquete(FIN_STDIN);

    agregar_a_paquete(respuesta, &pid, sizeof(int));   // importante si kernel necesita saber qué PID terminó
    agregar_a_paquete(respuesta, buffer, size);

    enviar_paquete(respuesta, fd_kernel);

    eliminar_paquete(respuesta);
    free(buffer);
    free(input);

    log_info(io_log, "## PID: %d - Fin de IO", pid);
}

void funcion_stdout(int fd_kernel, t_paquete* paquete){
    int desplazamiento = 0;
    int* pid_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int pid = *pid_ptr;
    free(pid_ptr);
    log_info(io_log,"pid es %d",pid);

    int* size_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int size = *size_ptr;
    free(size_ptr);
    log_info(io_log,"llego este size %d",size);

    void* contenido = extraer_paquete(paquete, &desplazamiento, size);
    char* mensaje = malloc(size + 1);
    memcpy(mensaje, contenido, size);
    mensaje[size] = '\0';
    //log_info(io_log, "## llego este contendio  %s",contenido);
    free(contenido);

    log_info(io_log, "## PID: %d - Inicio de IO", pid);

    log_info(io_log, "## PID: %d - %s", pid, mensaje);

    t_paquete* respuesta = crear_paquete(FIN_STDOUT);
    agregar_a_paquete(respuesta, &pid, sizeof(int));

    enviar_paquete(respuesta, fd_kernel);

    eliminar_paquete(respuesta);
    free(mensaje);

    log_info(io_log, "## PID: %d - Fin de IO", pid);
}


void funcion_sleep(int fd_kernel, t_paquete* paquete){
    int desplazamiento = 0;
    int* pid_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int pid = *pid_ptr;
    free(pid_ptr);

    int* tiempo_ptr = extraer_paquete(paquete, &desplazamiento, sizeof(int));
    int tiempo_ms = *tiempo_ptr;
    free(tiempo_ptr);

    log_info(io_log, "## PID: %d - Inicio de IO", pid);
    log_info(io_log, "## PID: %d - Haciendo sleep por %d milisegundos.", pid, tiempo_ms);

    usleep(tiempo_ms * 1000);

    t_paquete* respuesta = crear_paquete(FIN_SLEEP);
    agregar_a_paquete(respuesta, &pid, sizeof(int));

    enviar_paquete(respuesta, fd_kernel);

    eliminar_paquete(respuesta);

    log_info(io_log, "## PID: %d - Fin de IO", pid);
}