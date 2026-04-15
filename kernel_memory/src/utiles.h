// #include <utils/utils.h>







// void cerrar_conexion(int fd_conexion){
//     close(fd_conexion);    
// }



// void serializar_file_y_tag(t_paquete* paquete, const char* file, const char* tag) {
//     uint32_t len_file = strlen(file);
//     uint32_t len_tag  = strlen(tag);

//     paquete->buffer->size = (sizeof(uint32_t) + len_file) + (sizeof(uint32_t) + len_tag);
//     paquete->buffer->stream = malloc(paquete->buffer->size);

//     int desp = 0;

//     memcpy(paquete->buffer->stream + desp, &len_file, sizeof(uint32_t));
//     desp += sizeof(uint32_t);
//     memcpy(paquete->buffer->stream + desp, file, len_file);
//     desp += len_file;

//     memcpy(paquete->buffer->stream + desp, &len_tag, sizeof(uint32_t));
//     desp += sizeof(uint32_t);
//     memcpy(paquete->buffer->stream + desp, tag, len_tag);
// }
// void serializar_cadena_y_int(t_paquete* paquete, const char* cadena, int numero) {
//     uint32_t longitud = strlen(cadena);

  
//     paquete->buffer->size = sizeof(uint32_t) + longitud + sizeof(int);
//     paquete->buffer->stream = malloc(paquete->buffer->size);

//     int desp = 0;

  
//     memcpy(paquete->buffer->stream + desp, &longitud, sizeof(uint32_t));
//     desp += sizeof(uint32_t);

//     memcpy(paquete->buffer->stream + desp, cadena, longitud);
//     desp += longitud;

//     memcpy(paquete->buffer->stream + desp, &numero, sizeof(int));
// }

// char* deserializar_cadena(t_paquete* paquete) {
//     int desplazamiento = 0;
//     uint32_t longitud;

//     memcpy(&longitud, paquete->buffer->stream + desplazamiento, sizeof(uint32_t));
//     desplazamiento += sizeof(uint32_t);

//     char* cadena = malloc(longitud + 1);
//     memcpy(cadena, paquete->buffer->stream + desplazamiento, longitud);
//     cadena[longitud] = '\0';  // Agregamos null terminator

//     return cadena;
// }

// void* extraer_paquete(t_paquete* paquete, int* desplazamiento, int tamanio) {
//     void* destino = malloc(tamanio);
//     memcpy(destino, paquete->buffer->stream + *desplazamiento, tamanio);
//     *desplazamiento += tamanio;
//     return destino;
// }

// int deserializar_int(t_paquete* paquete)
// {
//     int entero = 0;
//     int desplazamiento = 0;
//     memcpy(&entero, paquete->buffer->stream + desplazamiento, sizeof(int));
//     return entero;
// }

// char* armar_path_completo(const char* path_scripts,const char* filename) {
    
//     size_t len = strlen(path_scripts) + 1 + strlen(filename) + 1;
//     char* path_completo = malloc(len);

//     strcpy(path_completo, path_scripts);
//     strcat(path_completo, "/");
//     strcat(path_completo, filename);

//     return path_completo;
// }

// void leer_buffer(t_buffer* buffer, void* data, uint32_t tamanio, int* offset){
//     memcpy(data, buffer->stream + *offset, tamanio);
// 	*offset += tamanio;
// 	return;
// }

// void* deserializar_array(t_buffer* buffer, uint32_t tamanio_elemento, uint32_t tamanio_array){
// 	void* array = malloc(tamanio_elemento * tamanio_array);
//     int offset=0;
// 	for(int i = 0; i < tamanio_array; i++){
// 		leer_buffer(buffer, array + tamanio_elemento * i, tamanio_elemento,&offset);
// 	}
// 	return array;
// }

// uint32_t leer_uint32t(t_buffer* buffer){
// 	uint32_t data;
//     int offset=0;
// 	leer_buffer(buffer, &data, sizeof(uint32_t),&offset);
// 	return data;
// }
