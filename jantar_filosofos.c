/* VIDEO: https://drive.google.com/file/d/1DfdI73di133rQq32rr4Ij4YxXOaHrX2R/view?usp=sharing
 * Linux/WSL: gcc -std=c11 -Wall -Wextra -Wpedantic -pthread
 *            jantar_filosofos.c -o jantar_filosofos
 */
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define FILOSOFOS 5
#define REFEICOES 3
#ifndef DEMO_MS
#define DEMO_MS 100
#endif

// TRECHO: FIL_GARFOS_INICIO
typedef struct {
    sem_t garfos[FILOSOFOS]; /* Um semaforo binario para cada garfo. */
    sem_t sala;             /* Ate quatro disputam os garfos por vez. */
    pthread_mutex_t mutex_log;
    int refeicoes[FILOSOFOS];
} Compartilhado;
// TRECHO: FIL_GARFOS_FIM

static void verificar(int resultado, const char *operacao) {
    if (resultado == -1) {
        perror(operacao);
        exit(EXIT_FAILURE);
    }
}

static void verificar_mutex(int erro, const char *operacao) {
    if (erro != 0) {
        errno = erro;
        verificar(-1, operacao);
    }
}

static void esperar(sem_t *semaforo) {
    int resultado;
    do {
        resultado = sem_wait(semaforo);
    } while (resultado == -1 && errno == EINTR);
    verificar(resultado, "sem_wait");
}

static void pausar(int milissegundos) {
    struct timespec tempo = {
        .tv_sec = milissegundos / 1000,
        .tv_nsec = (milissegundos % 1000) * 1000000L
    };
    int resultado;
    do {
        resultado = nanosleep(&tempo, &tempo);
    } while (resultado == -1 && errno == EINTR);
    verificar(resultado, "nanosleep");
}

/* Este mutex organiza somente a saida e os contadores: nunca os garfos. */
static void registrar(Compartilhado *s, int id, const char *estado, int refeicao) {
    verificar_mutex(pthread_mutex_lock(&s->mutex_log), "mutex_lock");
    printf("F%d PID=%ld %s | refeicao=%d garfos=%d,%d\n",
           id + 1, (long)getpid(), estado, refeicao, id + 1,
           (id + 1) % FILOSOFOS + 1);
    verificar_mutex(pthread_mutex_unlock(&s->mutex_log), "mutex_unlock");
}

static void filosofo(Compartilhado *s, int id) {
    int esquerdo = id;
    int direito = (id + 1) % FILOSOFOS;
    for (int refeicao = 1; refeicao <= REFEICOES; refeicao++) {
        registrar(s, id, "PENSANDO", refeicao);
        pausar((1 + id % 2) * DEMO_MS);
        // TRECHO: FIL_CICLO_INICIO
        esperar(&s->sala); /* Entra ANTES de adquirir qualquer garfo. */
        esperar(&s->garfos[esquerdo]);
        esperar(&s->garfos[direito]);
        registrar(s, id, "COMENDO", refeicao);
        pausar(2 * DEMO_MS); /* Segura os garfos, mas nao o mutex do log. */
        verificar_mutex(pthread_mutex_lock(&s->mutex_log), "mutex_lock");
        s->refeicoes[id]++;
        printf("F%d PID=%ld TERMINOU | refeicao=%d\n",
               id + 1, (long)getpid(), refeicao);
        verificar_mutex(pthread_mutex_unlock(&s->mutex_log), "mutex_unlock");
        verificar(sem_post(&s->garfos[direito]), "sem_post direito");
        verificar(sem_post(&s->garfos[esquerdo]), "sem_post esquerdo");
        verificar(sem_post(&s->sala), "sem_post sala");
        // TRECHO: FIL_CICLO_FIM
    }
}

static void interromper_filhos(pid_t filhos[], int quantidade) {
    for (int i = 0; i < quantidade; i++) {
        if (filhos[i] > 0) {
            (void)kill(filhos[i], SIGTERM);
        }
    }
    for (int i = 0; i < quantidade; i++) {
        if (filhos[i] > 0) {
            while (waitpid(filhos[i], NULL, 0) == -1 && errno == EINTR) {}
        }
    }
}

static int aguardar_filhos(pid_t filhos[], int quantidade) {
    for (int restantes = quantidade; restantes > 0; restantes--) {
        int status;
        pid_t pid;
        do {
            pid = waitpid(-1, &status, 0);
        } while (pid == -1 && errno == EINTR);
        if (pid == -1) {
            perror("waitpid");
            return 0;
        }
        for (int i = 0; i < quantidade; i++) {
            if (filhos[i] == pid) filhos[i] = 0;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
            fprintf(stderr, "Um processo filho falhou.\n");
            return 0;
        }
    }
    return 1;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    // TRECHO: FIL_INICIALIZACAO_INICIO
    Compartilhado *s = mmap(NULL, sizeof(*s), PROT_READ | PROT_WRITE,
                           MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (s == MAP_FAILED) verificar(-1, "mmap");
    verificar(sem_init(&s->sala, 1, FILOSOFOS - 1), "sem_init sala");
    for (int i = 0; i < FILOSOFOS; i++) {
        verificar(sem_init(&s->garfos[i], 1, 1), "sem_init garfo");
    }
    pthread_mutexattr_t atributo;
    verificar_mutex(pthread_mutexattr_init(&atributo), "mutexattr_init");
    verificar_mutex(pthread_mutexattr_setpshared(&atributo, PTHREAD_PROCESS_SHARED),
                    "mutexattr_setpshared");
    verificar_mutex(pthread_mutex_init(&s->mutex_log, &atributo), "mutex_init");
    verificar_mutex(pthread_mutexattr_destroy(&atributo), "mutexattr_destroy");
    // TRECHO: FIL_INICIALIZACAO_FIM

    printf("JANTAR DOS FILOSOFOS | 5 processos, 3 refeicoes cada, sala=4\n");
    pid_t filhos[FILOSOFOS] = {0};
    // TRECHO: FIL_PROCESSOS_INICIO
    for (int i = 0; i < FILOSOFOS; i++) {
        pid_t pid = fork();
        if (pid == -1) {
            perror("fork");
            interromper_filhos(filhos, i);
            /* Na falha, um mutex pode estar tomado: libere so o mapeamento. */
            verificar(munmap(s, sizeof(*s)), "munmap");
            return EXIT_FAILURE;
        }
        if (pid == 0) {
            filosofo(s, i);
            _exit(EXIT_SUCCESS);
        }
        filhos[i] = pid;
    }
    // TRECHO: FIL_PROCESSOS_FIM

    if (!aguardar_filhos(filhos, FILOSOFOS)) {
        interromper_filhos(filhos, FILOSOFOS);
        verificar(munmap(s, sizeof(*s)), "munmap");
        return EXIT_FAILURE;
    }
    int correto = 1;
    for (int i = 0; i < FILOSOFOS; i++) {
        printf("RESUMO | F%d refeicoes=%d\n", i + 1, s->refeicoes[i]);
        if (s->refeicoes[i] != REFEICOES) correto = 0;
        verificar(sem_destroy(&s->garfos[i]), "sem_destroy garfo");
    }
    verificar(sem_destroy(&s->sala), "sem_destroy sala");
    verificar_mutex(pthread_mutex_destroy(&s->mutex_log), "mutex_destroy");
    verificar(munmap(s, sizeof(*s)), "munmap");
    return correto ? EXIT_SUCCESS : EXIT_FAILURE;
}
