# Programação concorrente com processos em C

Projeto acadêmico da disciplina de **Sistemas Operacionais — 2026/2**, do curso de Engenharia de Computação da UTFPR, campus Apucarana.

Implementação de dois problemas clássicos de concorrência utilizando processos independentes, memória compartilhada e mecanismos de sincronização POSIX.

## Implementações

### Produtor-consumidor

Dois processos produtores e dois consumidores compartilham um buffer circular de três posições. Cada processo produz ou consome seis itens.

- `vagas`: semáforo iniciado em 3, que controla o espaço disponível.
- `itens`: semáforo iniciado em 0, que controla a disponibilidade de itens.
- `mutex`: protege o buffer, seus índices e contadores contra condições de corrida.
- A espera por recursos acontece antes da aquisição do mutex, evitando bloqueios que impeçam o progresso do outro grupo.

Resultado esperado: 12 itens produzidos, 12 consumidos e ocupação final igual a zero.

### Jantar dos filósofos

Cinco processos representam filósofos que alternam entre pensar e comer, realizando três refeições cada.

- Cinco semáforos binários representam os garfos.
- O semáforo `sala`, iniciado em 4, limita a disputa pelos garfos e impede a formação do ciclo completo de espera.
- O `mutex_log` protege os registros e contadores das refeições.
- A estratégia evita o deadlock circular sob execução normal, mas não garante um limite individual de espera (starvation).

Resultado esperado: três refeições por filósofo, totalizando 15.

## Conceitos aplicados

| Recurso | Finalidade |
| --- | --- |
| `fork()` | Criação de processos filhos |
| `mmap()` e `MAP_SHARED` | Memória compartilhada entre processos |
| `sem_init()`, `sem_wait()`, `sem_post()` | Sincronização e controle de recursos |
| `PTHREAD_PROCESS_SHARED` | Mutexes compartilhados entre processos |
| `waitpid()` | Acompanhamento e encerramento dos filhos |

Embora os programas utilizem `pthread.h`, os participantes concorrentes são processos, não threads. A biblioteca fornece os mutexes compartilhados.

## Compilação e execução

Requisitos: Linux ou WSL com GCC e suporte a POSIX.

```bash
git clone https://github.com/Matheus0402/concorrencia-com-processos-C.git
cd concorrencia-com-processos-C

gcc -std=c11 -Wall -Wextra -Wpedantic -pthread produtor_consumidor.c -o produtor_consumidor
gcc -std=c11 -Wall -Wextra -Wpedantic -pthread jantar_filosofos.c -o jantar_filosofos

./produtor_consumidor
./jantar_filosofos
```

A ordem dos eventos e os PIDs podem variar entre execuções. O parâmetro de compilação `-DDEMO_MS=400` pode ser usado para tornar a demonstração mais lenta sem alterar os algoritmos.

## Vídeo demonstrativo

[Assistir à apresentação do projeto](https://drive.google.com/file/d/1DfdI73di133rQq32rr4Ij4YxXOaHrX2R/view?usp=sharing)

## Autores

- Anthony Christian
- Jose Cristo

UTFPR — Engenharia de Computação | Sistemas Operacionais | 2026/2
