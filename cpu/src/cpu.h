#include <stdio.h>
#include <commons/collections/list.h>
#include <pthread.h>
#include <commons/config.h>   // t_config, config_create
#include <commons/log.h>      // t_log, log_create, log_info
#include <stdint.h>           // uint32_t
#include <stdbool.h>          // bool
#include <stdlib.h>           // malloc, free
#include <string.h>           // strlen, memset
#include <netdb.h>            // struct addrinfo, getaddrinfo
#include <sys/socket.h>       // socket, connect, bind, listen, accept, send, recv
#include <unistd.h>
#include <signal.h>
#include <semaphore.h>
#include <commons/bitarray.h>
#include <dirent.h>
#include <sys/mman.h>
//#include <commons/crypto.h>
#include <sys/types.h>
#include <sys/stat.h>

typedef enum
{
	MENSAJE,
	PAQUETE,
	ID
}op_code;

typedef struct {
	uint32_t size;
	void *stream;
} t_buffer;

typedef struct
{
	op_code cod_op;
	t_buffer* buffer;
} t_paquete;

typedef struct 
{
	int PID;
	uint32_t PC;
	uint8_t ax;
	uint8_t bx;
	uint8_t cx;
	uint8_t dx;
	uint32_t eax;
	uint32_t ebx;
	uint32_t ecx;
	uint32_t edx;
	uint32_t SI;
	uint32_t DI;
}registrosProcesos;


t_log* cpu_log;
t_config* cpu_config;

char* IP_KERNEL_SCHEDULER;
char* PUERTO_KERNEL_SCHEDULER;
char* IP_KERNEL_MEMORY;
char* PUERTO_KERNEL_MEMORY;
char* IP_MEMORY_STICKS;
char* PUERTO_MEMORY_STICKS;
char* LOG_LEVEL;

int fd_kernel_scheduler;
int fd_kernel_memory;
int fd_memory_sticks;
int fd_cpu;

pthread_t hilo_kernel_scheduler;
pthread_t hilo_kernel_memory;
pthread_t hilo_memory_sticks;


int fds_memorias[20];
pthread_t hilos_memorias[20];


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
void eliminar_paquete(t_paquete* paquete)
{
	free(paquete->buffer->stream);
	free(paquete->buffer);
	free(paquete);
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
char* armar_path_completo(const char* path_scripts,const char* filename) {
    
    size_t len = strlen(path_scripts) + 1 + strlen(filename) + 1;
    char* path_completo = malloc(len);

    strcpy(path_completo, path_scripts);
    strcat(path_completo, "/");
    strcat(path_completo, filename);

    return path_completo;
}
void inicializar_logs();
void* atender_memory_stick(void* arg);
void* atender_kernel_memory(void* arg);
void* atender_kernel_scheduler(void* arg);
void inicializar_config(char* config);
void inicializar_cpu(char* config);
void conectar_memorias(char* ip, char** puertos, int cantidad);
void enviar_id();

