//  Демонстрация обработки "прерываний" на Linux: сигналы и ввод с клавиатуры.

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static const char *progname = "intsimple";

static volatile sig_atomic_t got_sigint = 0;
static volatile sig_atomic_t got_sigterm = 0;
static volatile sig_atomic_t got_sigusr1 = 0;
static volatile sig_atomic_t got_sigusr2 = 0;

static struct termios orig_termios;

static void restore_terminal(void) {
    tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
}

static int enable_raw_mode(void) {
    if (tcgetattr(STDIN_FILENO, &orig_termios) == -1) return -1;
    
    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == -1) return -1;
    atexit(restore_terminal);
    return 0;
}

static void handle_sigint(int signo) { (void)signo; got_sigint = 1; }
static void handle_sigterm(int signo) { (void)signo; got_sigterm = 1; }
static void handle_sigusr1(int signo) { (void)signo; got_sigusr1 = 1; }
static void handle_sigusr2(int signo) { (void)signo; got_sigusr2 = 1; }

int main(void) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("%s: starting\n", progname);

    if (enable_raw_mode() == -1) {
        perror("termios");
        return EXIT_FAILURE;
    }

    struct sigaction sa = {0};
    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);
    
    sa.sa_handler = handle_sigterm;
    sigaction(SIGTERM, &sa, NULL);
    
    sa.sa_handler = handle_sigusr1;
    sigaction(SIGUSR1, &sa, NULL);
    
    sa.sa_handler = handle_sigusr2;
    sigaction(SIGUSR2, &sa, NULL);

    for (;;) {
        if (got_sigint)  { got_sigint = 0;  printf("%s: SIGINT\n", progname); }
        if (got_sigterm) { got_sigterm = 0; printf("%s: SIGTERM\n", progname); }
        if (got_sigusr1) { got_sigusr1 = 0; printf("%s: SIGUSR1\n", progname); }
        if (got_sigusr2) { got_sigusr2 = 0; printf("%s: SIGUSR2\n", progname); }

        char ch;
        ssize_t n = read(STDIN_FILENO, &ch, 1);
        if (n == 1) {
            if (ch == 'q') break;
            printf("%s: key '%c'\n", progname, ch);
        } else if (n < 0 && errno != EAGAIN) {
            perror("read");
            break;
        }

        usleep(10000);
    }

    printf("%s: exiting\n", progname);
    return EXIT_SUCCESS;
}