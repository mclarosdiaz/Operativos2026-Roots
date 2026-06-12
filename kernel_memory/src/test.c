/*
void leer(int dir_fisica_global, int tamanio, void* buffer_destino){
    while (tamanio > 0) {


        t_ms_cliente* ms = buscar_ms(dir_fisica_global);


        int offset = dir_fisica_global - ms->dir_inicio;


        int espacio_en_ms = ms->tamanio - offset;


        int a_leer = min(tamanio, espacio_en_ms);


        // leer de este MS
        void* parcial = pedir_read(ms, offset, a_leer);


        memcpy(buffer_destino, parcial, a_leer);


        // avanzar
        dir_fisica_global += a_leer;
        buffer_destino += a_leer;
        tamanio -= a_leer;
    }
}


void escribir(int dir_fisica_global, int tamanio, void* buffer){
    while (tamanio > 0) {


        t_ms_cliente* ms = buscar_ms(dir_fisica_global);


        int offset = dir_fisica_global - ms->dir_inicio;


        int espacio_en_ms = ms->tamanio - offset;


        int a_escribir = min(tamanio, espacio_en_ms);


        enviar_write(ms, offset, buffer, a_escribir);


        // avanzar
        dir_fisica_global += a_escribir;
        buffer += a_escribir;
        tamanio -= a_escribir;
    }
}


t_ms_cliente* buscar_ms(int dir_fisica_global) {
    for (int i = 0; i < list_size(lista_memory_stick); ++i)
    {
        t_ms_cliente *ms= list_get(lista_memory_stick,i) 
        if (dir_fisica_global >= ms->dir_inicio &&
            dir_fisica_global < ms->dir_inicio + ms->tamanio)
            return ms;
    }
}

int min(int a, int b) {
    return (a < b) ? a : b;
}

void mover_datos(int origen, int destino, int tamanio){
    while (tamanio > 0) {
        t_ms_cliente* ms_origen = buscar_ms(origen);
        t_ms_cliente* ms_destino = buscar_ms(destino);


        int offset_origen = origen - ms_origen->dir_inicio;
        int offset_destino = destino - ms_destino->dir_inicio;


        int espacio_origen = ms_origen->tamanio - offset_origen;
        int espacio_destino = ms_destino->tamanio - offset_destino;


        int tam_copiar = min(tamanio, min(espacio_origen, espacio_destino));


        void* buffer = pedir_read(ms_origen, offset_origen, tam_copiar);
        enviar_write(ms, offset, buffer, tam_copiar);


        origen += tam_copiar;
        destino += tam_copiar;
        tamanio -= tam_copiar;
    }
}

void* pedir_read(t_ms_cliente* ms,int direccion,int tamanio){
    t_paquete *paquete = crear_paquete(MS_READ);
    agregar_a_paquete(paquete, &direccion, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    enviar_paquete(paquete, ms->fd_ms);
    eliminar_paquete(paquete);
    t_paquete *paquete_in = recibir_paquete(ms->fd_ms);
    desplazamiento = 0;
    int leng = *(int *)extraer_paquete(paquete_in, &desplazamiento, sizeof(int));
    void data = extraer_paquete(paquete_in, &desplazamiento,leng);
    eliminar_paquete(paquete_in);
    return data;
}

void enviar_write(t_ms_cliente* ms,int offset,void* data,int tamanio){
    t_paquete *paquete = crear_paquete(MS_WRITE);
    agregar_a_paquete(paquete, &offset, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, data, tamanio);
    enviar_paquete(paquete, ms->fd_ms);
    eliminar_paquete(paquete);
}*/