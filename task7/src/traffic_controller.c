#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include <time.h>

#include "common.h"

// Глобальные переменные
SharedData shared_data;      // Разделяемые данные между потоками
timer_t timer;               // POSIX таймер
volatile sig_atomic_t timer_expired = 0; // Флаг, устанавливаемый по сигналу таймера

// Обработчик сигнала от таймера
void timer_handler(int sig) {
    timer_expired = 1;
}

// Функция для вывода состояния светофоров
void print_lights(TrafficState state) {
    switch (state) {
        case STATE_NS_GREEN:    printf("NS: GREEN  | EW: RED\n"); break;
        case STATE_NS_YELLOW:   printf("NS: YELLOW | EW: RED\n"); break;
        case STATE_EW_GREEN:    printf("NS: RED    | EW: GREEN\n"); break;
        case STATE_EW_YELLOW:   printf("NS: RED    | EW: YELLOW\n"); break;
        case STATE_ALL_RED:     printf("NS: RED    | EW: RED\n"); break;
        case STATE_PED_CROSS:   printf("NS: RED    | EW: RED | WALK\n"); break;
        case STATE_EMERGENCY:   printf("EMERGENCY! NS: RED | EW: RED\n"); break;
        default:                printf("Unknown state\n"); break;
    }
}

// Поток контроллера (FSM)
void* controller_thread_func(void* arg) {
    TrafficState next_state = STATE_NS_GREEN;

    while (1) {
        pthread_mutex_lock(&shared_data.mutex);
        shared_data.current_state = next_state;
        print_lights(shared_data.current_state);
        pthread_mutex_unlock(&shared_data.mutex);

        struct itimerspec its;
        timer_expired = 0;

        int duration_sec = 1;

        pthread_mutex_lock(&shared_data.mutex);
        int emergency = shared_data.emergency_request;
        int ped_ns = shared_data.ped_ns_request;
        int ped_ew = shared_data.ped_ew_request;
        pthread_mutex_unlock(&shared_data.mutex);

        if (emergency) {
            next_state = STATE_EMERGENCY;
            duration_sec = 1;
        } else {
            switch (shared_data.current_state) {
                case STATE_NS_GREEN:
                    duration_sec = GREEN_DURATION;
                    next_state = STATE_NS_YELLOW;
                    break;
                case STATE_NS_YELLOW:
                    duration_sec = YELLOW_DURATION;
                    next_state = STATE_ALL_RED;
                    break;
                case STATE_EW_GREEN:
                    duration_sec = GREEN_DURATION;
                    next_state = STATE_EW_YELLOW;
                    break;
                case STATE_EW_YELLOW:
                    duration_sec = YELLOW_DURATION;
                    next_state = STATE_ALL_RED;
                    break;
                case STATE_ALL_RED:
                    duration_sec = ALL_RED_DURATION;
                    pthread_mutex_lock(&shared_data.mutex);
                    if (ped_ns || ped_ew) {
                        next_state = STATE_PED_CROSS;
                        shared_data.ped_ns_request = 0;
                        shared_data.ped_ew_request = 0;
                    } else {
                        // Чередуем направление движения
                        if (next_state == STATE_NS_YELLOW || next_state == STATE_ALL_RED) {
                            next_state = STATE_EW_GREEN;
                        } else {
                            next_state = STATE_NS_GREEN;
                        }
                    }
                    pthread_mutex_unlock(&shared_data.mutex);
                    break;
                case STATE_PED_CROSS:
                    duration_sec = PED_CROSS_DURATION;
                    next_state = STATE_ALL_RED;
                    break;
                case STATE_EMERGENCY:
                    duration_sec = 1;
                    pthread_mutex_lock(&shared_data.mutex);
                    if (!shared_data.emergency_request)
                        next_state = STATE_ALL_RED;
                    else
                        next_state = STATE_EMERGENCY;
                    pthread_mutex_unlock(&shared_data.mutex);
                    break;
                default:
                    duration_sec = 1;
                    next_state = STATE_ALL_RED;
                    break;
            }
        }

        its.it_value.tv_sec = duration_sec;
        its.it_value.tv_nsec = 0;
        its.it_interval.tv_sec = 0;
        its.it_interval.tv_nsec = 0;
        timer_settime(timer, 0, &its, NULL);

        while (!timer_expired) {
            pthread_mutex_lock(&shared_data.mutex);
            emergency = shared_data.emergency_request;
            pthread_mutex_unlock(&shared_data.mutex);

            if (emergency && shared_data.current_state != STATE_EMERGENCY)
                timer_expired = 1;

            usleep(10000); // 10 мс
        }
    }
    return NULL;
}

// Поток пользовательского ввода
void* input_thread_func(void* arg) {
    printf("Input keys: n (NS ped), e (EW ped), s (siren toggle)\n");
    while (1) {
        char c = getchar();
        pthread_mutex_lock(&shared_data.mutex);
        switch(c) {
            case 'n': shared_data.ped_ns_request = 1; break;
            case 'e': shared_data.ped_ew_request = 1; break;
            case 's': shared_data.emergency_request = !shared_data.emergency_request; break;
            default: break;
        }
        pthread_mutex_unlock(&shared_data.mutex);
    }
    return NULL;
}

int main() {
    pthread_mutex_init(&shared_data.mutex, NULL);
    shared_data.current_state = STATE_ALL_RED;
    shared_data.ped_ns_request = 0;
    shared_data.ped_ew_request = 0;
    shared_data.emergency_request = 0;

    struct sigaction sa;
    sa.sa_handler = timer_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGRTMIN, &sa, NULL);

    struct sigevent sev;
    sev.sigev_notify = SIGEV_SIGNAL;
    sev.sigev_signo = SIGRTMIN;
    sev.sigev_value.sival_ptr = &timer;
    if (timer_create(CLOCK_REALTIME, &sev, &timer) == -1) {
        perror("timer_create failed");
        return 1;
    }

    // Создание потоков
    pthread_t controller_thread, input_thread;
    pthread_create(&controller_thread, NULL, controller_thread_func, NULL);
    pthread_create(&input_thread, NULL, input_thread_func, NULL);

    // Ожидание завершения потоков
    pthread_join(controller_thread, NULL);
    pthread_join(input_thread, NULL);

    // Очистка ресурсов
    pthread_mutex_destroy(&shared_data.mutex);
    timer_delete(timer);

    return 0;
}
