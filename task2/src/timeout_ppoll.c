/*
 * Демонстрация ppoll() для ожидания с атомарной разблокировкой сигналов.
 *
 * Цель: Показать, как правильно и безопасно обрабатывать сигналы во время
 * блокирующего ожидания на файловых дескрипторах. Простое использование
 * poll() или read() может привести к состоянию гонки (race condition),
 * если сигнал придет до того, как блокирующий вызов начался.
 * ppoll() решает эту проблему, атомарно изменяя маску сигналов на время ожидания.
 *
 * Сценарий:
 * 1. Основной поток блокирует сигнал SIGUSR1 с помощью pthread_sigmask().
 * 2. Создается дочерний поток, который через 1 секунду посылает SIGUSR1 основному.
 * 3. Основной поток вызывает ppoll(), передавая ему маску сигналов,
 *    в которой SIGUSR1 РАЗБЛОКИРОВАН.
 * 4. ppoll() атомарно снимает блокировку с SIGUSR1 и начинает ждать.
 * 5. Когда приходит сигнал, он прерывает ppoll() (возвращается EINTR),
 *    и обработчик сигнала выполняется немедленно.
 * 6. После возврата из ppoll() исходная маска (с заблокированным SIGUSR1)
 *    автоматически восстанавливается.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t signal_received = 0;

// Сохраняем идентификатор главного потока Linux
static pthread_t main_thread;

static void signal_handler(int signum) {
    (void)signum;
    signal_received = 1;
    write(STDOUT_FILENO, "Signal handler executed!\n", 25);
}

static void *thread_sender(void *arg) {
    (void)arg;

    printf("[SENDER] sleeping for 1 second...\n");
    sleep(1);

    printf("[SENDER] sending SIGUSR1 to main thread...\n");
    pthread_kill(main_thread, SIGUSR1);

    return NULL;
}

int main(void) {
    setvbuf(stdout, NULL, _IOLBF, 0);

    // Запоминаем ID главного потока
    main_thread = pthread_self();

    // 1. Устанавливаем обработчик SIGUSR1
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigaction(SIGUSR1, &sa, NULL);

    // 2. Блокируем SIGUSR1
    sigset_t blocked_mask, original_mask;
    sigemptyset(&blocked_mask);
    sigaddset(&blocked_mask, SIGUSR1);

    pthread_sigmask(SIG_BLOCK, &blocked_mask, &original_mask);
    printf("Main thread blocked SIGUSR1.\n");

    // 3. Pipe для файлового дескриптора
    int fds[2];
    pipe(fds);

    struct pollfd pfd = {.fd = fds[0], .events = POLLIN};

    // 4. Создаём поток-отправитель сигнала
    pthread_t tid;
    pthread_create(&tid, NULL, thread_sender, NULL);

    // 5. ppoll: атомарно разблокирует сигнал
    printf("Calling ppoll() with unblocked signal mask, waiting for SIGUSR1...\n");

    struct timespec timeout = {.tv_sec = 5, .tv_nsec = 0};
    int rc = ppoll(&pfd, 1, &timeout, &original_mask);

    if (rc == -1 && errno == EINTR)
        printf("ppoll was interrupted by signal (correct behavior).\n");
    else if (rc == 0)
        printf("ppoll timed out — NO signal received (unexpected).\n");
    else
        printf("ppoll returned rc=%d (unexpected).\n", rc);

    if (signal_received)
        printf("Verified: signal handler executed.\n");
    else
        printf("ERROR: signal handler did NOT run!\n");

    pthread_join(tid, NULL);
    close(fds[0]);
    close(fds[1]);

    return 0;
}

