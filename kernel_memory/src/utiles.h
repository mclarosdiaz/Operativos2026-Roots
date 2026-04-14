#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <commons/log.h>

#include <pthread.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>


typedef struct {
	uint32_t size;
	void *stream;
} t_buffer;

typedef struct
{
	op_code cod_op;
	t_buffer* buffer;
} t_paquete;

typedef enum
{
	MENSAJE,
	PAQUETE,SWAP,CPU,MEMORY_STICK,KERNEL_SCHEDULER
}op_code;

void* serializar_paquete(t_paquete* paquete, int bytes)
{
	void * magic = malloc(bytes);
	int desplazamiento = 0;

	memcpy(magic + desplazamiento, &(paquete->cod_op), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento+= paquete->buffer->size;

	return magic;
}

int crear_conexion(char *ip, char *puerto)
{
	struct addrinfo hints;
	struct addrinfo *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	int resultado = getaddrinfo(ip, puerto, &hints, &server_info);
	if (resultado != 0)
	{
		printf("Error en gvoid enviar_io(int socket_io, int pid, int milisegundos,char* nombre_io)etaddrinfo: %s", gai_strerror(resultado));
		exit(-1);
	}

	// Ahora vamos a crear el socket.
	int socket_cliente = socket(server_info->ai_family,
								server_info->ai_socktype,
								server_info->ai_protocol);

	// Ahora que tenemos el socket, vamos a conectarlo
	connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);

	freeaddrinfo(server_info);

	return socket_cliente;
}

void crear_buffer(t_paquete* paquete)
{
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = 0;
	paquete->buffer->stream = NULL;
}

t_paquete* crear_paquete(op_code codigo_op)
{
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->cod_op = codigo_op;
    crear_buffer(paquete);
    return paquete;
}

int enviar_paquete(t_paquete* paquete, int socket_cliente)
{
	int bytes = paquete->buffer->size + 2*sizeof(int);
	void* a_enviar = serializar_paquete(paquete, bytes);

	int rta = send(socket_cliente, a_enviar, bytes, 0);

	free(a_enviar);
    return rta;
}

void eliminar_paquete(t_paquete* paquete)
{
	free(paquete->buffer->stream);
	free(paquete->buffer);
	free(paquete);
}

void liberar_conexion(int socket_cliente)
{
	close(socket_cliente);
}

int iniciar_servidor(char *puerto, t_log *un_log, char *msj_server)
{

	int socket_servidor;

	struct addrinfo hints, *servinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	int resultado = getaddrinfo(NULL, puerto, &hints, &servinfo);
	if (resultado != 0)
	{
		log_error(un_log, "Error en getaddrinfo: %s.\n", gai_strerror(resultado));
		exit(-1);
	}

	// Creamos el socket de escucha del servidor
	socket_servidor = socket(servinfo->ai_family,
							 servinfo->ai_socktype,
							 servinfo->ai_protocol);

	// Asociamos el socket a un puerto
	int bind_resultado = bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);
	if (bind_resultado != 0)
	{
		herror("Fallo el bind\n");
		
		exit(-3);
	}

	// Escuchamos las conexiones entrantes
	listen(socket_servidor, SOMAXCONN);

	freeaddrinfo(servinfo);
	log_info(un_log, "Server: %s:", msj_server);

	return socket_servidor;
}
int esperar_cliente(int socket_servidor, t_log *un_log, char *msj)
{
	int socket_cliente;
	socket_cliente = accept(socket_servidor, NULL, NULL);
	log_info(un_log, "Se conecto el cliente: %s", msj);

	return socket_cliente;
}

int recibir_operacion(int socket_cliente)
{
	int cod_op;
	int err = recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL);
	if( err > 0)
		return cod_op;
	else
	{
		printf("%d",err);
		close(socket_cliente);
		return -1;
	}
}

void* recibir_buffer(int* size, int socket_cliente)
{
	void * buffer;

	recv(socket_cliente, size, sizeof(int), MSG_WAITALL);
	buffer = malloc(*size);
	recv(socket_cliente, buffer, *size, MSG_WAITALL);

	return buffer;
}


t_paquete* recibir_paquete(int socket_cliente){
	t_paquete *paquete = malloc(sizeof(t_paquete));
    if (paquete == NULL) {
        printf("Error al asignar memoria para el paquete\n");
        return NULL;
    }

	paquete->cod_op = recibir_operacion(socket_cliente);
	if (paquete->cod_op == -1)	{
		free(paquete);
		return NULL;
	}

	int buffer_size;
	void* buffer_stream = recibir_buffer(&buffer_size, socket_cliente);

	// Crear y asignar el buffer
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = buffer_size;
	paquete->buffer->stream = buffer_stream;


	return paquete;
}
void serializar_int(t_paquete* paquete, int valor){
    paquete->buffer->size = sizeof(int);
    paquete->buffer->stream = malloc(paquete->buffer->size);
    memcpy(paquete->buffer->stream, &valor, sizeof(int));
}

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio)
{
	paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio);

	memcpy(paquete->buffer->stream + paquete->buffer->size, valor, tamanio);

	paquete->buffer->size += tamanio;
}


// Función para aceptar conexiones y crear hilos personalizados

 t_config* iniciar_config(char *nombre_archivo)
{
	t_config* nuevo_config = config_create(nombre_archivo);
    if(nuevo_config == NULL){
        printf("Error en la creación del config.\n");
		abort();
	}	
    return nuevo_config;

} 

int crear_conexion_cliente(char* ip, char* puerto){
	struct addrinfo hints, *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	getaddrinfo(ip, puerto, &hints, &server_info);

	int fd_conexion = socket(server_info->ai_family, 
							 server_info->ai_socktype,
							 server_info->ai_protocol);

    int err = connect(fd_conexion, server_info->ai_addr, server_info->ai_addrlen);
    if(err == -1){
        printf("Error en la conexión. \n");
        exit(EXIT_FAILURE);
    } 

    freeaddrinfo(server_info); 

	return fd_conexion;
}

int crear_conexion_servidor(char* puerto){
    int err;

    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, puerto, &hints, &server_info);

    int fd_escucha = socket(server_info->ai_family,
                            server_info->ai_socktype,
                            server_info->ai_protocol);


    //Bindeamos Y Conectamos------------------------------------------------------------------------------------------------
    //Permite que varios sockets se puedan bindear a un puerto al mismo tiempo, siempre y cuando pertenezcan al mismo usuario.
    setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));
    
    //Toma el socket que creamos con anterioridad y le pide al sistema operativo que lo asocie al puerto que le digamos.
    err = bind(fd_escucha, server_info->ai_addr, server_info->ai_addrlen);
    if(err == -1){
        printf("Error en la asociación del socket al puerto.\n");
    }

    // toma ese mismo socket y lo marca en el sistema como un socket de escucha
    err = listen(fd_escucha, SOMAXCONN);
    if(err == -1){
        printf("Error en el establecimiento del socket como socket de escucha.\n");
    }

    freeaddrinfo(server_info); 

    return fd_escucha;
}

void* aceptar_conexion_servidor(void* arg){
    int fd_conexion = *((int*)arg);
    free(arg);

    recibir_handshake(fd_conexion);
    cerrar_conexion(fd_conexion);
    return NULL;
}


//HANDSHAKE CLIENTE
int enviar_handshake(int fd_conexion, char* nombre){
    
     uint32_t tamanio = strlen(nombre) + 1;
     uint32_t result;
    
    send(fd_conexion, &tamanio, sizeof(uint32_t), 0);
    send(fd_conexion, nombre, tamanio, 0);
    recv(fd_conexion, &result, sizeof(uint32_t), MSG_WAITALL);
    
    return result;
}

//HANDSHAKE SERVIDOR
void recibir_handshake(int fd_conexion){
	size_t bytes;
		
    uint32_t tamanio;
    char* nombre;
    uint32_t resultOk = 1;
    uint32_t resultError = 0;
    
    bytes = recv(fd_conexion, &tamanio, sizeof(uint32_t), MSG_WAITALL);
    
    if(bytes != sizeof(uint32_t)){
        printf("Error al recibir el tamaño del nombre (bytes = %ld) \n", bytes);
    }

    nombre = malloc(tamanio);
    bytes = recv(fd_conexion, nombre, tamanio, MSG_WAITALL);
    printf("Nombre recibido: %s \n", nombre);

    if(bytes <= 0){
        printf("Error al recibir el nombre (bytes = %ld\n)", bytes);
        send(fd_conexion, &resultError, sizeof(uint32_t), 0);
    }else
    {
        send(fd_conexion, &resultOk, sizeof(uint32_t),0);
    }
    
    return;
}



void cerrar_conexion(int fd_conexion){
    close(fd_conexion);    
}


void* aceptar_conexiones_entrantes(void* args){
    parametros_aceptar_conexion* parametros = (parametros_aceptar_conexion*)args;
    int fd_escucha = parametros->fd_escucha;
    t_log* logger = parametros->logger;
    free(parametros);

    while(1){
        pthread_t thread;
        int *fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = accept(fd_escucha, NULL, NULL);

        if(*fd_conexion_ptr != -1){
        log_info(logger, "Cliente conectado.");
        }else if(*fd_conexion_ptr == -1){
            log_info(logger, "Error en la conexión con el cliente. ");
        }          

        pthread_create(&thread, 
                       NULL,
                       aceptar_conexion_servidor,
                       fd_conexion_ptr);
        pthread_detach(thread);       
   
    }
}


void handshake(int resultado){
if(resultado == 1){
        printf("Handshake exitoso\n");
    }else
    {
        printf("Handshake fallido\n");
    }
}

void serializar_file_y_tag(t_paquete* paquete, const char* file, const char* tag) {
    uint32_t len_file = strlen(file);
    uint32_t len_tag  = strlen(tag);

    paquete->buffer->size = (sizeof(uint32_t) + len_file) + (sizeof(uint32_t) + len_tag);
    paquete->buffer->stream = malloc(paquete->buffer->size);

    int desp = 0;

    memcpy(paquete->buffer->stream + desp, &len_file, sizeof(uint32_t));
    desp += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + desp, file, len_file);
    desp += len_file;

    memcpy(paquete->buffer->stream + desp, &len_tag, sizeof(uint32_t));
    desp += sizeof(uint32_t);
    memcpy(paquete->buffer->stream + desp, tag, len_tag);
}
void serializar_cadena_y_int(t_paquete* paquete, const char* cadena, int numero) {
    uint32_t longitud = strlen(cadena);

  
    paquete->buffer->size = sizeof(uint32_t) + longitud + sizeof(int);
    paquete->buffer->stream = malloc(paquete->buffer->size);

    int desp = 0;

  
    memcpy(paquete->buffer->stream + desp, &longitud, sizeof(uint32_t));
    desp += sizeof(uint32_t);

    memcpy(paquete->buffer->stream + desp, cadena, longitud);
    desp += longitud;

    memcpy(paquete->buffer->stream + desp, &numero, sizeof(int));
}
char* deserializar_cadena(t_paquete* paquete) {
    int desplazamiento = 0;
    uint32_t longitud;

    memcpy(&longitud, paquete->buffer->stream + desplazamiento, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);

    char* cadena = malloc(longitud + 1);
    memcpy(cadena, paquete->buffer->stream + desplazamiento, longitud);
    cadena[longitud] = '\0';  // Agregamos null terminator

    return cadena;
}
void* extraer_paquete(t_paquete* paquete, int* desplazamiento, int tamanio) {
    void* destino = malloc(tamanio);
    memcpy(destino, paquete->buffer->stream + *desplazamiento, tamanio);
    *desplazamiento += tamanio;
    return destino;
}
int deserializar_int(t_paquete* paquete)
{
    int entero = 0;
    int desplazamiento = 0;
    memcpy(&entero, paquete->buffer->stream + desplazamiento, sizeof(int));
    return entero;
}
char* armar_path_completo(const char* path_scripts,const char* filename) {
    
    size_t len = strlen(path_scripts) + 1 + strlen(filename) + 1;
    char* path_completo = malloc(len);

    strcpy(path_completo, path_scripts);
    strcat(path_completo, "/");
    strcat(path_completo, filename);

    return path_completo;
}

void leer_buffer(t_buffer* buffer, void* data, uint32_t tamanio, int* offset){
    memcpy(data, buffer->stream + *offset, tamanio);
	*offset += tamanio;
	return;
}

void* deserializar_array(t_buffer* buffer, uint32_t tamanio_elemento, uint32_t tamanio_array){
	void* array = malloc(tamanio_elemento * tamanio_array);
    int offset=0;
	for(int i = 0; i < tamanio_array; i++){
		leer_buffer(buffer, array + tamanio_elemento * i, tamanio_elemento,&offset);
	}
	return array;
}

uint32_t leer_uint32t(t_buffer* buffer){
	uint32_t data;
    int offset=0;
	leer_buffer(buffer, &data, sizeof(uint32_t),&offset);
	return data;
}
