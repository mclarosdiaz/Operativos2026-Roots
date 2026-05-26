#include <utils/utils.h>



int iniciar_servidor_dinamico()
{
    int socket_servidor;

    struct addrinfo hints;
    struct addrinfo* servinfo;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    /* Puerto 0 = asignar automáticamente uno libre */
    getaddrinfo(NULL, "0", &hints, &servinfo);

    socket_servidor = socket(
        servinfo->ai_family,
        servinfo->ai_socktype,
        servinfo->ai_protocol
    );

    int bind_resultado = bind(
        socket_servidor,
        servinfo->ai_addr,
        servinfo->ai_addrlen
    );
    if (bind_resultado != 0)
	{
		herror("Fallo el bind\n");
		
		exit(-3);
	}

    listen(socket_servidor, SOMAXCONN);

    freeaddrinfo(servinfo);

    return socket_servidor;
}
int obtener_puerto_asignado(int socket_servidor)
{
    struct sockaddr_in direccion;
    socklen_t tamanio = sizeof(direccion);

    getsockname(
        socket_servidor,
        (struct sockaddr*) &direccion,
        &tamanio
    );

    return ntohs(direccion.sin_port);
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



void cerrar_conexion(int fd_conexion){
    close(fd_conexion);    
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
 
static inline void enviar_ms_ok(
    int socket_cliente,
    int id_req
)
{
    t_paquete* paquete =
        crear_paquete(MS_OK);

    agregar_a_paquete(
        paquete,
        &id_req,
        sizeof(int)
    );

    enviar_paquete(
        paquete,
        socket_cliente
    );

    eliminar_paquete(paquete);
}

static inline void enviar_ms_error(
    int socket_cliente,
    int id_req
)
{
    t_paquete* paquete =
        crear_paquete(MS_ERROR);

    agregar_a_paquete(
        paquete,
        &id_req,
        sizeof(int)
    );

    enviar_paquete(
        paquete,
        socket_cliente
    );

    eliminar_paquete(paquete);
}

static inline void enviar_ms_read_response(
    int socket_cliente,
    int id_req,
    int offset_logico,
    void* datos,
    int size
)
{
    t_paquete* paquete =
        crear_paquete(
            MS_READ_RESPONSE
        );

    agregar_a_paquete(
        paquete,
        &id_req,
        sizeof(int)
    );

    agregar_a_paquete(
        paquete,
        &offset_logico,
        sizeof(int)
    );

    agregar_a_paquete(
        paquete,
        &size,
        sizeof(int)
    );

    agregar_a_paquete(
        paquete,
        datos,
        size
    );

    enviar_paquete(
        paquete,
        socket_cliente
    );

    eliminar_paquete(paquete);
}