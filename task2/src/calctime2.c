/*
 *  POSIX clock demo with 2 ms period sampling for Linux.
 *
 *  Цели:
 *  - Показать использование CLOCK_MONOTONIC и clock_getres
 *  - Реализовать периодическую выборку с шагом 2 мс через
 *    абсолютный clock_nanosleep(TIMER_ABSTIME)
 *  - Измерить фактические дельты между сэмплами и вывести статистику
 */

#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdint.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BILLION 1000000000LL
#define MILLION 1000000LL
#define NUM_SAMPLES 5000   /*10с эксп. */

static inline int64_t timespec_to_ns(const struct timespec *ts) {
    return (int64_t)ts->tv_sec * BILLION + (int64_t)ts->tv_nsec;
}

static inline void ns_to_timespec(int64_t ns, struct timespec *ts) {
    ts->tv_sec  = (time_t)(ns / BILLION);
    ts->tv_nsec = (long)(ns % BILLION);
}

#ifdef __linux__
int main(void) {
    struct timespec res_rt = {0}, res_mono = {0};
    struct timespec t_next = {0}, now = {0};

    /* целевой период 2 мс */
    const int64_t period_ns = 2 * MILLION;

    /* массив измерений реальных интервалов */
    int64_t deltas_ns[NUM_SAMPLES];

    setvbuf(stdout, NULL, _IOLBF, 0);

    /* разрешение таймеров */
    clock_getres(CLOCK_REALTIME, &res_rt);
    clock_getres(CLOCK_MONOTONIC, &res_mono);

    printf("Resolution: REALTIME=%ld ns, MONOTONIC=%ld ns\n",
           (long)res_rt.tv_nsec, (long)res_mono.tv_nsec);

    /* Начальная точка времени MONOTONIC (не зависит от изменения системных часов) */
    clock_gettime(CLOCK_MONOTONIC, &t_next);
    int64_t next_ns = timespec_to_ns(&t_next) + period_ns;

    for (int i = 0; i < NUM_SAMPLES; ++i) {

        /* Перевод абсолютное время следующего пробуждения в timespec */
        ns_to_timespec(next_ns, &t_next);

        /* Используем абсолютный сон (TIMER_ABSTIME) ---
         * В отличие от относительного сна (nanosleep), абсолютный сон не накапливает ошибку.
         * Если реальное пробуждение задержится следующая точка времени останется прежней
         * Это важно для realtime-цикла.
         */
        int rc;
        do {
            rc = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t_next, NULL);
        } while (rc == EINTR);

        if (rc != 0) {
            fprintf(stderr, "clock_nanosleep error: %s\n", strerror(rc));
            return EXIT_FAILURE;
        }

        /* Фактическое время пробуждения */
        clock_gettime(CLOCK_MONOTONIC, &now);
        int64_t now_ns = timespec_to_ns(&now);

        /* Дельта относительно предыдущей *идеальной* точки */
        deltas_ns[i] = now_ns - (next_ns - period_ns);

        next_ns += period_ns;   /* готовим следующую абсолютную метку */
    }

    /* --- Вычисление статистики --- */
    int64_t min_ns = INT64_MAX;
    int64_t max_ns = INT64_MIN;
    int64_t sum_ns = 0;

    for (int i = 0; i < NUM_SAMPLES; ++i) {
        if (deltas_ns[i] < min_ns) min_ns = deltas_ns[i];
        if (deltas_ns[i] > max_ns) max_ns = deltas_ns[i];
        sum_ns += deltas_ns[i];
    }

    double avg_ns = (double)sum_ns / NUM_SAMPLES;

    /* Стандартное отклонение: sqrt(sum((x - avg)^2) / N) */
    double sum_sq = 0;
    for (int i = 0; i < NUM_SAMPLES; ++i)
        sum_sq += pow((double)deltas_ns[i] - avg_ns, 2);

    double stddev_ns = sqrt(sum_sq / NUM_SAMPLES);

    printf("\nPeriod statistics (target %ld ns):\n", (long)period_ns);
    printf("  min = %" PRId64 " ns\n", min_ns);
    printf("  avg = %.1f ns\n", avg_ns);
    printf("  max = %" PRId64 " ns\n", max_ns);
    printf("  stddev = %.1f ns\n", stddev_ns);

    /* Вывод первых 10 измерений */
    printf("\nFirst 10 delta samples (ns):\n");
    for (int i = 0; i < 10; ++i)
        printf("  sample %d: %" PRId64 "\n", i, deltas_ns[i]);

    return EXIT_SUCCESS;
}
#else

#endif
