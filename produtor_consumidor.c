/* VIDEO: https://drive.google.com/file/d/1DfdI73di133rQq32rr4Ij4YxXOaHrX2R/view?usp=sharing
 * Linux/WSL: gcc -std=c11 -Wall -Wextra -Wpedantic -pthread
 *            produtor_consumidor.c -o produtor_consumidor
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

#define CAPACIDADE 3
#define PRODUTORES 2
#define CONSUMIDORES 2
#define ITENS_POR_PROCESSO 6
#ifndef DEMO_MS
#define DEMO_MS 100
#endif

// TRECHO: PC_ESTRUTURA_INICIO
typedef struct {
    int buffer[CAPACIDADE];
    int entrada, saida, quantidade;
    int produzidos, consumidos;
    sem_t vagas, itens;
    pthread_mutex_t mutex;
} Compartilhado;
// TRECHO: PC_ESTRUTURA_FIM

/* As pequenas funcoes abaixo centralizam o tratamento de erros. */
static void verificar(int resultado, const char *operacao) {
    if (resultado == -1) {
        perror(operacao);
        exit(EXIT_FAILURE);
    }
}

static void verificar_mutex(int erro, const char *operacao) {
    if (erro != 0) {
        errno = erro; /* As funcoes pthread retornam o proprio erro. */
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

static void produzir(Compartilhado *s, int id) {
    for (int i = 1; i <= ITENS_POR_PROCESSO; i++) {
        pausar(DEMO_MS); /* Simula produzir, fora da regiao critica. */
        int valor = id * 100 + i;
        // TRECHO: PC_PRODUZIR_INICIO
        esperar(&s->vagas); /* Reserva espaco ANTES de adquirir o mutex. */
        verificar_mutex(pthread_mutex_lock(&s->mutex), "mutex_lock");
        s->buffer[s->entrada] = valor;
        s->entrada = (s->entrada + 1) % CAPACIDADE;
        s->quantidade++;
        s->produzidos++;
        printf("P%d PID=%ld inseriu %d | ocupacao=%d/%d\n",
               id, (long)getpid(), valor, s->quantidade, CAPACIDADE);
        verificar_mutex(pthread_mutex_unlock(&s->mutex), "mutex_unlock");
        verificar(sem_post(&s->itens), "sem_post itens");
        // TRECHO: PC_PRODUZIR_FIM
    }
}

static void consumir(Compartilhado *s, int id) {
    for (int i = 0; i < ITENS_POR_PROCESSO; i++) {
        // TRECHO: PC_CONSUMIR_INICIO
        esperar(&s->itens); /* Aguarda um item ANTES de adquirir o mutex. */
        verificar_mutex(pthread_mutex_lock(&s->mutex), "mutex_lock");
        int valor = s->buffer[s->saida];
        s->saida = (s->saida + 1) % CAPACIDADE;
        s->quantidade--;
        s->consumidos++;
        printf("C%d PID=%ld retirou %d | ocupacao=%d/%d\n",
               id, (long)getpid(), valor, s->quantidade, CAPACIDADE);
        verificar_mutex(pthread_mutex_unlock(&s->mutex), "mutex_unlock");
        verificar(sem_post(&s->vagas), "sem_post vagas");
        // TRECHO: PC_CONSUMIR_FIM
        pausar(3 * DEMO_MS); /* Simula consumir, fora da regiao critica. */
    }
}

/* Em falha, evita deixar filhos vivos esperando recursos de um filho morto. */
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
            pid = waitpid(-1, &status, 0); /* Observa qualquer filho que termine. */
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
    setvbuf(stdout, NULL, _IONBF, 0); /* Evita duplicar saidas apos fork. */
    // TRECHO: PC_INICIALIZACAO_INICIO
    Compartilhado *s = mmap(NULL, sizeof(*s), PROT_READ | PROT_WRITE,
                           MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (s == MAP_FAILED) verificar(-1, "mmap");
    /* O mapeamento anonimo comeca zerado, inclusive os indices. */
    verificar(sem_init(&s->vagas, 1, CAPACIDADE), "sem_init vagas");
    verificar(sem_init(&s->itens, 1, 0), "sem_init itens");
    pthread_mutexattr_t atributo;
    verificar_mutex(pthread_mutexattr_init(&atributo), "mutexattr_init");
    verificar_mutex(pthread_mutexattr_setpshared(&atributo, PTHREAD_PROCESS_SHARED),
                    "mutexattr_setpshared");
    verificar_mutex(pthread_mutex_init(&s->mutex, &atributo), "mutex_init");
    verificar_mutex(pthread_mutexattr_destroy(&atributo), "mutexattr_destroy");
    // TRECHO: PC_INICIALIZACAO_FIM

    printf("PRODUTOR-CONSUMIDOR | 2 produtores, 2 consumidores, buffer de 3\n");
    pid_t filhos[PRODUTORES + CONSUMIDORES] = {0};
    // TRECHO: PC_PROCESSOS_INICIO
    for (int i = 0; i < PRODUTORES + CONSUMIDORES; i++) {
        pid_t pid = fork();
        if (pid == -1) {
            perror("fork");
            interromper_filhos(filhos, i);
            /* Um filho interrompido pode ter tomado o mutex; nao o destrua. */
            verificar(munmap(s, sizeof(*s)), "munmap");
            return EXIT_FAILURE;
        }
        if (pid == 0) {
            if (i < PRODUTORES) produzir(s, i + 1);
            else consumir(s, i - PRODUTORES + 1);
            _exit(EXIT_SUCCESS);
        }
        filhos[i] = pid;
    }
    // TRECHO: PC_PROCESSOS_FIM

    if (!aguardar_filhos(filhos, PRODUTORES + CONSUMIDORES)) {
        interromper_filhos(filhos, PRODUTORES + CONSUMIDORES);
        verificar(munmap(s, sizeof(*s)), "munmap");
        return EXIT_FAILURE;
    }
    /* As cotas sao iguais: 2 x 6 insercoes e 2 x 6 retiradas. */
    printf("RESUMO | produzidos=%d consumidos=%d ocupacao_final=%d\n",
           s->produzidos, s->consumidos, s->quantidade);
    int correto = s->produzidos == PRODUTORES * ITENS_POR_PROCESSO &&
                  s->consumidos == CONSUMIDORES * ITENS_POR_PROCESSO &&
                  s->quantidade == 0;
    verificar(sem_destroy(&s->vagas), "sem_destroy vagas");
    verificar(sem_destroy(&s->itens), "sem_destroy itens");
    verificar_mutex(pthread_mutex_destroy(&s->mutex), "mutex_destroy");
    verificar(munmap(s, sizeof(*s)), "munmap");
    return correto ? EXIT_SUCCESS : EXIT_FAILURE;
}
