#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <commons/collections/list.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

FILE *fptr;

typedef struct{
    int inicio;
    int tamanio;
    int limite;
} t_hueco; 

bool menor_inicio(void* a, void* b) {
    return ((t_hueco*)a)->inicio < ((t_hueco*)b)->inicio;
}

void ordenar_lista_huecos(t_list* lista_huecos) {
    // Esta función modifica la lista original in-place
    list_sort(lista_huecos, menor_inicio);
}

void mergear_huecos(t_list* lista_huecos){
    ordenar_lista_huecos(lista_huecos);
    for (int i = 0; i < list_size(lista_huecos)-1; i++)
    {
        t_hueco* h1 = list_get(lista_huecos, i);
        t_hueco* h2 = list_get(lista_huecos, i+1);

        if (h1->limite == h2->inicio)
        {
            h1->tamanio += h2->tamanio;
            h1->limite = h2->limite; // ?*
            list_remove_element(lista_huecos,h2);
            free(h2);
            i--;
        }
    }
}


void* sum_huecos(void* element,void* acum) {
    int* total = (int*) acum;
    t_hueco* hueco = (t_hueco*) element;
    *total += hueco->tamanio;
}
int espacio_huecos(t_list* lista_huecos){
    int a =0;
    return *(int*)list_fold(lista_huecos, &a, sum_huecos);
}

void ajustar_hueco(t_list* lista_huecos,t_hueco* hueco, int tamanio){
    hueco->inicio += tamanio;
    hueco->tamanio -= tamanio;
    hueco->limite = hueco->inicio + hueco->tamanio;
    if (hueco->tamanio == 0)
    {
        list_remove_element(lista_huecos, hueco);
        free(hueco);
    }
}

t_hueco* crear_hueco(int dir_inicio,int tamanio){
    t_hueco* nuevo = malloc(sizeof(t_hueco));
    if (!nuevo)
    {
        fprintf(fptr, "no hay hueco malloc");
    }
    nuevo->inicio = dir_inicio;
    nuevo->tamanio =tamanio;
    nuevo->limite = nuevo->inicio + nuevo->tamanio;
    return nuevo;
}

char* mostrar_hueco(void* elem) {
    t_hueco* hueco = (t_hueco*)elem;
    char* result = malloc(100); 
    if (result) {
        sprintf(result, "Hueco{inicio:%d, tamanio:%d, limite:%d}\n", 
                hueco->inicio, hueco->tamanio, hueco->limite);
    }
    return result;
}

char* mostrar_lista(char* init, t_list* lista, char*(*elemento_printer)(void*)) {
    if (list_size(lista)==0)
    {
        return "lista vacia";
    }
    char* result = malloc(100); 
    sprintf(result,"%s\n", init);
	for (int i = 0; i < list_size(lista); ++i)
	{
        char* temp = elemento_printer(list_get(lista, i));
        strcat(result, temp);
        //free(temp);		
	}
    return result;
}
int espacio_huecos_clasico(t_list* lista_huecos){
    int acum = 0;
    for (int i = 0; i < list_size(lista_huecos); ++i)
    {
        t_hueco* h = list_get(lista_huecos,i);
        acum += h->tamanio;
    }
    return acum;
}
int main(int argc, char const *argv[])
{
    fptr = fopen("example.txt", "w");

    if (fptr == NULL) {
        printf("Error opening file!\n");
        exit(0);
    }
    printf("Hello\n");
    fprintf(fptr, "Hello, this is a test.\n");
	t_list* lista_huecos = list_create();
	list_add(lista_huecos, crear_hueco(1, 9));
	list_add(lista_huecos, crear_hueco(10, 10));
	list_add(lista_huecos, crear_hueco(100, 10));
	list_add(lista_huecos, crear_hueco(60, 10));
	list_add(lista_huecos, crear_hueco(20, 10));
    printf("createion\n");

    printf("%s",mostrar_lista("Lista desordenada",lista_huecos, mostrar_hueco));
    ordenar_lista_huecos(lista_huecos);
    printf("%s",mostrar_lista("Lista ordenada",lista_huecos, mostrar_hueco));
    mergear_huecos(lista_huecos);
    printf("%s",mostrar_lista("Lista mergeada",lista_huecos, mostrar_hueco));
    ajustar_hueco(lista_huecos,list_get(lista_huecos, 1),5);
    ajustar_hueco(lista_huecos,list_get(lista_huecos, 2),10);
    printf("%s",mostrar_lista("Lista ajustada",lista_huecos, mostrar_hueco));
    printf("espacio total: %d",espacio_huecos(lista_huecos));
    printf("espacio total clasic : %d",espacio_huecos_clasico(lista_huecos));

    list_destroy_and_destroy_elements(lista_huecos,free);
    fclose(fptr);

	return 0;
}