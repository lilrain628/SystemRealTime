/*
 *  Менеджер ресурсов (Linux версия, скелет для учебного задания)
 *
 *  В ОСРВ роль менеджера ресурсов выполняет resmgr с функциями connect/I/O.
 *  На Linux аналогичное поведение можно смоделировать сервером на UNIX
 *  domain sockets: accept() соответствует open(), recv() — read(), send() — write().
 *
 *  Этот скелет поднимает сервер по пути сокета и обслуживает клиентов в отдельных
 *  потоках. По умолчанию реализовано простое эхо (возврат присланных данных).
 *  СТУДЕНТУ: расширьте протокол, добавьте состояния, буфер устройства, обработку
 *  команд, права доступа и т.д.
 */

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define EXAMPLE_SOCK_PATH "/tmp/example_resmgr.sock"
#define DEVICE_BUFFER_SIZE 4096

// Состояния устройства
typedef enum {
    STATE_CLOSED = 0,      // Устройство закрыто
    STATE_OPENED,          // Устройство открыто
    STATE_READY,           // Устройство готово к работе
    STATE_BUSY,            // Устройство занято
    STATE_ERROR            // Ошибка устройства
} device_state_t;

// Структура устройства
typedef struct {
    device_state_t state;           // Текущее состояние
    char buffer[DEVICE_BUFFER_SIZE]; // Буфер устройства
    size_t data_size;               // Размер данных в буфере
    pthread_mutex_t mutex;          // Мьютекс для синхронизации
} device_t;

static const char *progname = "resmgr";
static int optv = 0;
static int listen_fd = -1;
static device_t device;

// Прототипы функций
static void options(int argc, char *argv[]);
static void install_signals(void);
static void on_signal(int signo);
static void *client_thread(void *arg);
static void device_init(void);
static void device_destroy(void);
static int execute_command(int fd, const char *cmd);

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("%s: starting...\n", progname);
    options(argc, argv);
    install_signals();
    
    // Инициализация устройства
    device_init();

    // Создаём UNIX-сокет и биндимся на путь
    listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listen_fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, EXAMPLE_SOCK_PATH, sizeof(addr.sun_path) - 1);

    unlink(EXAMPLE_SOCK_PATH);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(listen_fd);
        return EXIT_FAILURE;
    }

    if (listen(listen_fd, 8) == -1) {
        perror("listen");
        close(listen_fd);
        unlink(EXAMPLE_SOCK_PATH);
        return EXIT_FAILURE;
    }

    printf("%s: listening on %s\n", progname, EXAMPLE_SOCK_PATH);
    printf("Состояние устройства: %d\n", device.state);

    // Основной цикл accept
    while (1) {
        int client_fd = accept(listen_fd, NULL, NULL);
        if (client_fd == -1) {
            if (errno == EINTR) continue;
            perror("accept");
            break;
        }

        if (optv) {
            printf("%s: новое подключение (fd=%d)\n", progname, client_fd);
        }

        pthread_t th;
        if (pthread_create(&th, NULL, client_thread, (void *)(long)client_fd) != 0) {
            perror("pthread_create");
            close(client_fd);
            continue;
        }
        pthread_detach(th);
    }

    if (listen_fd != -1) close(listen_fd);
    unlink(EXAMPLE_SOCK_PATH);
    device_destroy();
    return EXIT_SUCCESS;
}

// Инициализация устройства
static void device_init(void)
{
    memset(&device, 0, sizeof(device));
    device.state = STATE_READY;
    device.data_size = 0;
    pthread_mutex_init(&device.mutex, NULL);
    
    // Инициализация буфера тестовыми данными
    strncpy(device.buffer, test_data, DEVICE_BUFFER_SIZE - 1);
    device.data_size = strlen(test_data);
}

// Уничтожение устройства
static void device_destroy(void)
{
    pthread_mutex_destroy(&device.mutex);
}

// Обработчик клиента
static void *client_thread(void *arg)
{
    int fd = (int)(long)arg;
    char buf[1024];

    // Отправка приветственного сообщения с командами
    const char *welcome = 
        "commands\n"
        "STATUS -  состояние устройства\n"
        "READ - прочитать буфер\n"
        "WRITE <text> - записать буфер\n"
        "CLEAR - очистить буфер\n"
        "HELP - показать эту справку\n"
        "QUIT - отключиться\n\n";
    send(fd, welcome, strlen(welcome), 0);

    for (;;) {
        ssize_t n = recv(fd, buf, sizeof(buf) - 1, 0);
        if (n == 0) {
            if (optv) printf("%s: клиент закрыл соединение (fd=%d)\n", progname, fd);
            break;
        }
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("recv");
            break;
        }
        
        buf[n] = '\0'; // Завершаем строку
        
        // Удаляем символ новой строки если есть
        if (buf[n-1] == '\n') buf[n-1] = '\0';
        
        if (optv) {
            printf("%s: получена команда: %s\n", progname, buf);
        }

        // Обработка команды
        if (execute_command(fd, buf) == -1) {
            break; // Команда QUIT
        }
    }

    close(fd);
    return NULL;
}

// Выполнение команды
static int execute_command(int fd, const char *cmd)
{
    char response[1024];
    
    if (strcmp(cmd, "QUIT") == 0) {
        snprintf(response, sizeof(response), "Отключение...\n");
        send(fd, response, strlen(response), 0);
        return -1;
    }
    else if (strcmp(cmd, "STATUS") == 0) {
        pthread_mutex_lock(&device.mutex);
        snprintf(response, sizeof(response), 
                "Состояние устройства: %d\nРазмер данных в буфере: %zu байт\n",
                device.state, device.data_size);
        pthread_mutex_unlock(&device.mutex);
        send(fd, response, strlen(response), 0);
    }
    else if (strcmp(cmd, "READ") == 0) {
        pthread_mutex_lock(&device.mutex);
        if (device.data_size > 0) {
            snprintf(response, sizeof(response), "Данные: %.*s\n", 
                    (int)device.data_size, device.buffer);
        } else {
            snprintf(response, sizeof(response), "Буфер пуст\n");
        }
        pthread_mutex_unlock(&device.mutex);
        send(fd, response, strlen(response), 0);
    }
    else if (strncmp(cmd, "WRITE ", 6) == 0) {
        const char *data = cmd + 6;
        size_t data_len = strlen(data);
        
        pthread_mutex_lock(&device.mutex);
        if (data_len < DEVICE_BUFFER_SIZE) {
            memcpy(device.buffer, data, data_len);
            device.data_size = data_len;
            device.buffer[data_len] = '\0';
            snprintf(response, sizeof(response), "Записано %zu байт в буфер\n", data_len);
        } else {
            snprintf(response, sizeof(response), "Ошибка: данные слишком большие\n");
        }
        pthread_mutex_unlock(&device.mutex);
        send(fd, response, strlen(response), 0);
    }
    else if (strcmp(cmd, "CLEAR") == 0) {
        pthread_mutex_lock(&device.mutex);
        device.data_size = 0;
        device.buffer[0] = '\0';
        pthread_mutex_unlock(&device.mutex);
        snprintf(response, sizeof(response), "Буфер очищен\n");
        send(fd, response, strlen(response), 0);
    }
    else if (strcmp(cmd, "HELP") == 0) {
        const char *help = 
            "Доступные команды:\n"
            "STATUS - получить состояние устройства\n"
            "READ - прочитать данные из буфера\n"
            "WRITE <text> - записать данные в буфер\n"
            "CLEAR - очистить буфер\n"
            "HELP - показать эту справку\n"
            "QUIT - отключиться\n";
        send(fd, help, strlen(help), 0);
    }
    else {
        snprintf(response, sizeof(response), "Неизвестная команда: %s\n", cmd);
        send(fd, response, strlen(response), 0);
    }
    
    return 0;
}

static void options(int argc, char *argv[])
{
    int opt;
    optv = 0;
    while ((opt = getopt(argc, argv, "v")) != -1) {
        switch (opt) {
            case 'v':
                optv++;
                break;
        }
    }
}

static void install_signals(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

static void on_signal(int signo)
{
    (void)signo;
    if (listen_fd != -1) close(listen_fd);
    unlink(EXAMPLE_SOCK_PATH);
    fprintf(stderr, "\n%s: завершение по сигналу\n", progname);
    _exit(0);
}