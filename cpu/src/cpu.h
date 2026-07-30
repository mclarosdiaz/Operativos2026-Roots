#include <utils/utils.h>

t_log *cpu_log;
t_config *cpu_config;

char *IP_KERNEL_SCHEDULER;
char *PUERTO_KERNEL_SCHEDULER;
char *IP_KERNEL_MEMORY;
char *PUERTO_KERNEL_MEMORY;
char *IP_MEMORY_STICKS;
char *PUERTO_MEMORY_STICKS;
char *LOG_LEVEL;

int fd_kernel_scheduler;
int fd_kernel_memory;
int fd_memory_sticks;
int fd_cpu;

t_list* lista_ms;

sem_t sem_puertos;
sem_t sem_interrupcion;
sem_t sem_instruccion;
sem_t sem_contexto;
sem_t sem_sigo;
sem_t sem_tam_max_segmento;
sem_t sem_pedido_lectura;
sem_t sem_tabla;

pthread_t hilo_kernel_scheduler;
pthread_t hilo_kernel_memory;
pthread_t hilo_memory_sticks;


int fds_memorias[20];
pthread_t hilos_memorias[20];
t_list* requests_en_curso;
pthread_mutex_t mutex_requests;
pthread_mutex_t mutex_id;



typedef struct {
    sem_t sem;
    void* buffer;
} t_request_pendiente;

typedef struct {
    int dir_fisica;
    int desplazamiento;
    int limite_segmento;
} t_dir_fisica;
typedef struct
{
    int base;
    int tamanio;
    int limite;
    int numero_segmento;
} t_segmento;
typedef struct {
    t_segmento* segmentos;
    int cantidad_segmentos;
} t_tabla_segmentos;
typedef struct
{
    int fd_ms;
    int ms_id;
    int dir_inicio;
    int ms_puerto;
    int tamanio;
    int id;
} t_ms_cliente;
typedef struct {
    int fd;
    int offset;     // dentro de esa memory stick
    int size;       // cuánto leer/escribir ahí
} t_acceso_ms;
typedef struct {
    int id;
    int pendientes;
    void* buffer;
    int tamanio_buffer;
    sem_t sem_fin;
    pthread_mutex_t lock;
    bool fallo;
} t_request;

void inicializar_logs();
void *atender_memory_stick(void *arg);
void *atender_kernel_memory(void *arg);
void *atender_kernel_scheduler(void *arg);
void inicializar_config(char *config);
void inicializar_cpu(char *config);
void conectar_memorias(char *ip, char **puertos, int cantidad);
void enviar_id();
void int_array_a_string_array(int *array, int cantidad);
void ciclo_de_instruccion();
void check_interrupt();
char *fetch();
void pedir_instruccion_a_kernel_memory();
void decode(char *instruccion);
void ciclo_de_instruccion();
void check_interrupt();
char *fetch();
void decode(char *instruccion);
void execute_set(char *primeroOperador, char *segundoOperador);
void execute_sum(char *primerOperador, char *segundoOperador);
void execute_sub(char *primerOperador, char *segundoOperador);
void execute_jnz(char *primerOperador, char *instruccionAEjecutar);
void *obtener_registro(t_registrosProcesos *r, char *nombre, int *es8bits);
bool pedir_contexto(int pid_solicitado);
bool execute_move_in(char *registroDatos);
void syscall_mutex_create(char *nombre);
void syscall_mutex_lock(char *nombre);
void syscall_mutex_unlock(char *nombre);
void syscall_mem_alloc(char *idSegemento, char *tam);
void syscall_mem_free(char *idSegmento);
void syscall_sleep(char *tiempo);
void syscall_stdout(char *registroDirLogica, char *registroTam);
void syscall_stdin(char * registroDirLogica,char* registroTam);
void syscall_init_proc(char *archivo_de_intrucciones,char* prioridad);
void RegistroEsPc(char* operador);
void actualizarTablaDeSegmentos();
int mmu(uint32_t dir_logica, uint32_t tamanio_operacion, t_tabla_segmentos *tabla);
t_list *buscar_fds_ms(int dir_fisica, int tam_operacion);
bool execute_move_in(char *registroDatos);
bool execute_move_out(char *registroDatos);
void enviar_solicitud_de_lectura(int fd, int id_req, int offset_logico, int offset_ms, int size);
void enviar_solicitud_de_escritura(int fd, int id_req, int offset_logico, int offset_ms, int size, void *buffer);
void eliminar_request(int id);
t_request *buscar_request(int id);
void registrar_request(t_request *req);
int generar_id_request();
bool execute_copy_mem(char* registroDatos);
void preparar_bloqueo_syscall();
void esperar_nuevo_proceso();
void finalizar_cpu();
bool ordenar_ms_por_inicio(void *a, void *b);
void cancelar_requests_por_desconexion();