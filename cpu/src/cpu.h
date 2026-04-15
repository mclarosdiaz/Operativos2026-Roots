#include <utils/utils.h>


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

void inicializar_logs();
void* atender_memory_stick(void* arg);
void* atender_kernel_memory(void* arg);
void* atender_kernel_scheduler(void* arg);
void inicializar_config(char* config);
void inicializar_cpu(char* config);
void conectar_memorias(char* ip, char** puertos, int cantidad);
void enviar_id();
void int_array_a_string_array(int* array, int cantidad);

