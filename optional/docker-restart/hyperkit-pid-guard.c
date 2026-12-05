#include <sys/types.h>
#include <sys/event.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <libproc.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct record { struct stat st; pid_t pid; };
static const char *pidfile;
static const char hyperkit[] = "/Applications/Docker.app/Contents/Resources/bin/com.docker.hyperkit";
static int queue_fd = -1, file_fd = -1;
static struct stat watched_file;
static struct record watched_process;

static void message(const char *format, ...) {
    char stamp[32];
    time_t now = time(NULL);
    struct tm local;
    localtime_r(&now, &local);
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", &local);
    printf("%s ", stamp);
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    putchar('\n');
    fflush(stdout);
}

static bool same_record(const struct record *a, const struct record *b) {
    return a->pid == b->pid && a->st.st_dev == b->st.st_dev &&
        a->st.st_ino == b->st.st_ino && a->st.st_size == b->st.st_size &&
        a->st.st_mtimespec.tv_sec == b->st.st_mtimespec.tv_sec &&
        a->st.st_mtimespec.tv_nsec == b->st.st_mtimespec.tv_nsec;
}

static bool read_record(struct record *result) {
    int fd = open(pidfile, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) return false;
    struct stat st;
    char text[32];
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != getuid() ||
        st.st_size < 1 || st.st_size >= (off_t)sizeof text) {
        close(fd);
        return false;
    }
    ssize_t size = read(fd, text, sizeof text - 1);
    close(fd);
    if (size != st.st_size) return false;
    text[size] = '\0';
    errno = 0;
    char *end;
    long value = strtol(text, &end, 10);
    if (errno || end == text || value <= 1 || value > INT_MAX) return false;
    while (isspace((unsigned char)*end)) ++end;
    if (*end) return false;
    result->st = st;
    result->pid = (pid_t)value;
    return true;
}

/* 1: the live HyperKit executable; 0: dead/reused PID; -1: cannot establish identity. */
static int process_kind(pid_t pid) {
    char executable[PROC_PIDPATHINFO_MAXSIZE];
    if (proc_pidpath(pid, executable, sizeof executable) > 0)
        return strcmp(executable, hyperkit) == 0 ? 1 : 0;
    if (kill(pid, 0) < 0 && errno == ESRCH) return 0;
    return -1;
}

static void stop_process_watch(void) {
    if (watched_process.pid && queue_fd >= 0) {
        struct kevent change;
        EV_SET(&change, (uintptr_t)watched_process.pid, EVFILT_PROC, EV_DELETE, 0, 0, NULL);
        (void)kevent(queue_fd, &change, 1, NULL, 0, NULL);
    }
    watched_process.pid = 0;
}

static void remove_stale(const struct record *candidate) {
    struct record current;
    struct stat path_stat;
    if (!read_record(&current) || !same_record(candidate, &current) ||
        lstat(pidfile, &path_stat) || !S_ISREG(path_stat.st_mode) ||
        path_stat.st_dev != current.st.st_dev || path_stat.st_ino != current.st.st_ino)
        return;
    if (unlink(pidfile) == 0) message("removed stale HyperKit PID record %d", candidate->pid);
}

static void watch_file(void) {
    struct stat current;
    bool usable = !lstat(pidfile, &current) && S_ISREG(current.st_mode) && current.st_uid == getuid();
    if (file_fd >= 0 && usable && watched_file.st_dev == current.st_dev && watched_file.st_ino == current.st_ino)
        return;
    if (file_fd >= 0) { close(file_fd); file_fd = -1; }
    if (!usable) return;
    file_fd = open(pidfile, O_EVTONLY | O_NOFOLLOW | O_CLOEXEC);
    if (file_fd < 0) return;
    if (fstat(file_fd, &watched_file)) { close(file_fd); file_fd = -1; return; }
    struct kevent change;
    EV_SET(&change, (uintptr_t)file_fd, EVFILT_VNODE, EV_ADD | EV_CLEAR,
        NOTE_WRITE | NOTE_ATTRIB | NOTE_DELETE | NOTE_RENAME | NOTE_REVOKE, 0, NULL);
    if (kevent(queue_fd, &change, 1, NULL, 0, NULL) < 0) { close(file_fd); file_fd = -1; }
}

static void refresh(const struct record *exited) {
    struct record current;
    if (!read_record(&current)) { if (queue_fd >= 0) watch_file(); return; }
    int kind = process_kind(current.pid);
    bool known_exit = exited && same_record(exited, &current);
    if (known_exit || kind == 0) {
        remove_stale(&current);
        stop_process_watch();
    } else if (kind == 1 && queue_fd >= 0 && !same_record(&watched_process, &current)) {
        stop_process_watch();
        struct kevent change;
        EV_SET(&change, (uintptr_t)current.pid, EVFILT_PROC, EV_ADD | EV_ONESHOT, NOTE_EXIT, 0, NULL);
        if (kevent(queue_fd, &change, 1, NULL, 0, NULL) == 0) {
            watched_process = current;
            message("watching live HyperKit PID %d", current.pid);
        } else if (errno == ESRCH) {
            remove_stale(&current);
        } else {
            message("cannot watch PID %d: %s", current.pid, strerror(errno));
        }
    }
    if (queue_fd >= 0) watch_file();
}

int main(int argc, char **argv) {
    bool once = argc == 3 && strcmp(argv[2], "--once") == 0;
    if ((argc != 2 && !once) || argv[1][0] != '/') {
        fprintf(stderr, "usage: %s /absolute/path/hyperkit.pid [--once]\n", argv[0]);
        return 2;
    }
    pidfile = argv[1];
    const char *name = strrchr(pidfile, '/');
    if (!name || strcmp(name + 1, "hyperkit.pid") != 0) return 2;
    if (once) { refresh(NULL); return 0; }
    char directory[PATH_MAX];
    size_t length = (size_t)(name - pidfile);
    if (length >= sizeof directory) return 2;
    memcpy(directory, pidfile, length);
    directory[length] = '\0';
    int directory_fd = open(directory, O_EVTONLY | O_CLOEXEC);
    if (directory_fd < 0) { perror("open PID directory"); return 1; }
    queue_fd = kqueue();
    if (queue_fd < 0) { perror("kqueue"); return 1; }
    struct kevent change;
    EV_SET(&change, (uintptr_t)directory_fd, EVFILT_VNODE, EV_ADD | EV_CLEAR,
        NOTE_WRITE | NOTE_DELETE | NOTE_RENAME | NOTE_REVOKE, 0, NULL);
    if (kevent(queue_fd, &change, 1, NULL, 0, NULL) < 0) { perror("watch directory"); return 1; }
    message("started PID cleanup for %s", pidfile);
    refresh(NULL);
    for (;;) {
        struct kevent events[16];
        int count = kevent(queue_fd, NULL, 0, events, 16, NULL);
        if (count < 0) { if (errno == EINTR) continue; perror("kevent"); return 1; }
        for (int i = 0; i < count; ++i) {
            struct kevent *event = &events[i];
            if (event->flags & EV_ERROR) { message("watch error: %s", strerror((int)event->data)); continue; }
            if (event->filter == EVFILT_PROC && (event->fflags & NOTE_EXIT) &&
                (pid_t)event->ident == watched_process.pid) {
                struct record exited = watched_process;
                watched_process.pid = 0;
                refresh(&exited);
            } else if (event->filter == EVFILT_VNODE) {
                if ((int)event->ident == directory_fd && (event->fflags & (NOTE_DELETE | NOTE_RENAME | NOTE_REVOKE))) {
                    message("PID directory changed; restarting directory watch");
                    return 1;
                }
                refresh(NULL);
            }
        }
    }
}
