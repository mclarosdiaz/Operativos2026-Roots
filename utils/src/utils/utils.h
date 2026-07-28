#ifndef UTILS_HELLO_H_
#define UTILS_HELLO_H_

#include <stdio.h>
#include <commons/collections/list.h>
#include <commons/collections/queue.h>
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
	ID,
    STDIN,
    STDOUT,
    SLEEP,
    DESALOJO,
    MUTEX_CREATE,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MEM_ALLOC,
    MEM_FREE,
    INIT_PROC,
    EXIT,
    MEMORY_STICK_DATA,
    CPU,
    KERNEL_SCHEDULER,
    MEMORY_STICK,
    SWAP,
    CPU_MEMORIA_DATA,
    TIPO_IO,
    BSOD,
    PROCESO,
    AMPLIACION_MEMORIA,
    NUEVO,
    ERROR_SEGMENTO,
    FINALIZAR_PROCESO,
    FIN_QUANTUM,
    MUTEX_OCUPADO,
    STDIN_MEM,
    STDOUT_MEM,
    SLEEP_MEM,
    FIN_STDIN,
    FIN_STDOUT,
    FIN_SLEEP,
    ACTUALIZAR_CONTEXTO,
    INSTRUCCION,
    SEG_FAULT,
    SEGMENTO_NUEVO_REVISAR,
    SIGO,
    TABLA_SEGMENTOS,
    SUSPENSION,
    MOVE_IN,
    DESUSPENSION,
    MOVE_OUT,
    MY_WRITE,
    MS_READ,
    MS_OK,
    MS_ERROR,
    MS_READ_RESPONSE,
    MS_WRITE,
    CONTEXTO,
    CPU_NUEVA_MS,
    TAM_MAX_SEG,
    SWAPW,
    SWAPR,
    SWAP_DATA,
    MEM_DISPONIBLE,
    INICIAR_COMPACTACION,
    FIN_COMPACTACION,
    MEM_ALLOC_OK

}op_code;

typedef struct{
    uint32_t pc;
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
    

} t_registrosProcesos;

typedef struct {
	uint32_t size;
	void *stream;
} t_buffer;

typedef struct
{
	op_code cod_op;
	t_buffer* buffer;
} t_paquete;


t_paquete* crear_paquete(op_code codigo_op);
void crear_buffer(t_paquete* paquete);
int recibir_operacion(int socket_cliente);
void* recibir_buffer(int* size, int socket_cliente);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
int enviar_paquete(t_paquete* paquete, int socket_cliente);
void* serializar_paquete(t_paquete* paquete, int bytes);
t_paquete* recibir_paquete(int socket_cliente);
void eliminar_paquete(t_paquete* paquete);
int crear_conexion(char *ip, char *puerto);
char* armar_path_completo(const char* path_scripts,const char* filename);
int deserializar_int(t_paquete* paquete);
int iniciar_servidor(char *puerto, t_log *un_log, char *msj_server);
int esperar_cliente(int socket_servidor, t_log *un_log, char *msj);
void serializar_int(t_paquete* paquete, int valor);
void* extraer_paquete(t_paquete* paquete, int* desplazamiento, int tamanio);
#endif
