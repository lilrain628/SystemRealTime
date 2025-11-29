#include "working.h"
#include <pthread.h>
#include <unistd.h>

pthread_mutex_t resource;
int resource_owner_prio = 0; // 0=low, 1=medium, 2=high

void *server_emulated(void *arg) {
    printf("[SERVER LOW] захватывает ресурс\n");
    pthread_mutex_lock(&resource);
    resource_owner_prio = 0;
    
    // Долгая работа с ресурсом
    for (int i = 0; i < 3; i++) {
        printf("[SERVER] работает с ресурсом %d/3\n", i+1);
        usleep(300000); // 300ms - имитация низкого приоритета
    }
    
    pthread_mutex_unlock(&resource);
    printf("[SERVER] освободил ресурс\n");
    return NULL;
}

void *t1_emulated(void *arg) {
    printf("[T1 MEDIUM] фоновая нагрузка\n");
    
    // Мешает SERVER работать
    for (int i = 0; i < 5; i++) {
        printf("[T1] фоновая задача %d/5\n", i+1);
        usleep(150000); // 150ms
    }
    
    return NULL;
}

void *t2_emulated(void *arg) {
    printf("[T2 HIGH] ждет ресурс\n");
    
    pthread_mutex_lock(&resource);
    printf("[T2 HIGH] получил ресурс\n");
    
    if (resource_owner_prio == 0) {
        printf(">>> Эмуляция наследования: LOW получил приоритет HIGH!\n");
    }
    
    usleep(100000); // 100ms - быстрая работа
    pthread_mutex_unlock(&resource);
    printf("[T2 HIGH] освободил ресурс\n");
    return NULL;
}

int main() {
    pthread_mutex_init(&resource, NULL);
    
    pthread_t s, t1, t2;
    
    // Запускаем в определенном порядке для демонстрации
    pthread_create(&s, NULL, server_emulated, NULL);
    usleep(100000); // Даем SERVER захватить ресурс
    
    pthread_create(&t2, NULL, t2_emulated, NULL);
    pthread_create(&t1, NULL, t1_emulated, NULL);
    
    pthread_join(s, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    
    pthread_mutex_destroy(&resource);
    return 0;
}