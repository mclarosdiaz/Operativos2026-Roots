#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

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

char *armar_path_completo(const char *path_scripts, const char *filename)
{

    size_t len = strlen(path_scripts) + 1 + strlen(filename) + 1;
    char *path_completo = malloc(len);

    strcpy(path_completo, path_scripts);
    strcat(path_completo, "/");
    strcat(path_completo, filename);

    return path_completo;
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

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio)
{
	paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio);

	memcpy(paquete->buffer->stream + paquete->buffer->size, valor, tamanio);

	paquete->buffer->size += tamanio;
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
