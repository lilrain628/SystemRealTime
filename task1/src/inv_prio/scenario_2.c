#include <stdlib.h>
#include <stdio.h>

//int main(int argc, char *argv[]) {
//  printf("Welcome to the Linux\n");
//  return EXIT_SUCCESS;
//}

#include "working.h"
#include <pthread.h>
#include <unistd.h>


pthread_mutex_t resource;
int resource_owner_prio = 0; // 0=low, 1=medium, 2=high
int inheritance_enabled = 1;  // Флаг наследования приоритетов

void working_with_priority(int tid, int priority) {
    int work_time;
    
    switch(priority) {
        case 2: // HIGH - быстрая работа
            work_time = 50000; 
            break;
        case 1: // MEDIUM - средняя скорость
            work_time = 100000; 
            break;
        case 0: // LOW - медленная работа
        default:
            work_time = 200000;
            break;
    }
    
    for (int i = 0; i < 3; i++) {
        if (priority == 2) 
            printf("[HIGH] быстро работает с ресурсом %d/3\n", i+1);
        else if (priority == 1)
            printf("[MEDIUM] работает с ресурсом %d/3\n", i+1);
        else
            printf("[LOW] медленно работает с ресурсом %d/3\n", i+1);
        usleep(work_time);
    }
}

void *server_emulated(void *arg) {
    int original_prio = 0; // LOW
    int current_prio = original_prio;
    
    printf("[SERVER LOW] захватывает ресурс\n");
    pthread_mutex_lock(&resource);
    resource_owner_prio = current_prio;
    
    // Начинаем медленную работу
    printf("[SERVER LOW] начинает медленную работу\n");
    working_with_priority(0, current_prio);
    
    pthread_mutex_unlock(&resource);
    printf("[SERVER LOW] освободил ресурс\n");
    return NULL;
}

void *server_with_inheritance(void *arg) {
    int original_prio = 0; // LOW
    int current_prio = original_prio;
    
    printf("[SERVER LOW] захватывает ресурс\n");
    pthread_mutex_lock(&resource);
    resource_owner_prio = current_prio;
    
    // Начинаем медленную работу
    printf("[SERVER LOW] начинает медленную работу\n");
    
    // Первая часть работы - медленно (оригинальный приоритет)
    for (int i = 0; i < 2; i++) {
        printf("[SERVER LOW] медленно работает %d/3\n", i+1);
        usleep(200000); // 200ms
    }
    
    // Эмуляция момента когда HIGH пытается получить ресурс
    printf(">>> HIGH PRIORITY пытается получить ресурс!\n");
    
    if (inheritance_enabled) {
        printf(">>> НАСЛЕДОВАНИЕ: SERVER получает приоритет HIGH!\n");
        current_prio = 2; // Повышаем приоритет
        resource_owner_prio = current_prio;
    }
    
    // Вторая часть работы - быстро (с унаследованным приоритетом)
    printf("[SERVER с HIGH приоритетом] быстро завершает работу\n");
    working_with_priority(0, current_prio);
    
    pthread_mutex_unlock(&resource);
    printf("[SERVER] освободил ресурс\n");
    return NULL;
}

void *t1_emulated(void *arg) {
    printf("[T1 MEDIUM] начинает фоновую нагрузку\n");
    
    // Фоновая работа, которая мешает LOW приоритету
    for (int i = 0; i < 4; i++) {
        printf("[T1 MEDIUM] фоновая задача %d/4\n", i+1);
        usleep(150000); // 150ms
    }
    
    printf("[T1 MEDIUM] завершил фоновую работу\n");
    return NULL;
}

void *t2_emulated(void *arg) {
    printf("[T2 HIGH] пытается получить ресурс\n");
    
    // Ждем пока ресурс освободится
    pthread_mutex_lock(&resource);
    
    printf("[T2 HIGH] получил ресурс!\n");
    
    if (resource_owner_prio == 0 && inheritance_enabled) {
        printf(">>> РЕЗУЛЬТАТ: LOW быстро завершил работу\n");
    } else if (resource_owner_prio == 0) {
        printf(">>> ПРОБЛЕМА: LOW медлил из-за фоновой нагрузки MEDIUM\n");
    }
    
    // HIGH приоритет быстро работает с ресурсом
    printf("[T2 HIGH] быстро работает с ресурсом\n");
    working_with_priority(2, 2);
    
    pthread_mutex_unlock(&resource);
    printf("[T2 HIGH] освободил ресурс\n");
    return NULL;
}

int main(int argc, char *argv[]) {
    
    pthread_mutex_init(&resource, NULL);
    inheritance_enabled = 1; // Включаем наследование
    
    pthread_t server_thread, t1_thread, t2_thread;
    
    // Запускаем сервер с наследованием приоритетов
    pthread_create(&server_thread, NULL, server_with_inheritance, NULL);
    usleep(100000); // Даем серверу захватить ресурс
    
    // Запускаем HIGH приоритет (ждет ресурс)
    pthread_create(&t2_thread, NULL, t2_emulated, NULL);
    usleep(50000); // Небольшая задержка
    
    // Запускаем MEDIUM приоритет (фоновая нагрузка)
    pthread_create(&t1_thread, NULL, t1_emulated, NULL);
    
    // Ждем завершения всех потоков
    pthread_join(server_thread, NULL);
    pthread_join(t1_thread, NULL);
    pthread_join(t2_thread, NULL);
    
    pthread_mutex_destroy(&resource);
    return 0;
}