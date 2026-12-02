/*
 * Log file and crash breadcrumbs for the PS5 title, which has no console. stdout and stderr go to
 * logs/bt3.log in the title folder (the previous run is kept as bt3.prev.log), fully buffered: a
 * disk write on the PS5 costs tens of milliseconds, and the runtime logs every few frames. The
 * buffer is flushed twice a second by a thread and from the fatal-signal handler, which also leaves
 * the signal and the registers in boot.txt, so a crash keeps both its last log lines and its cause.
 */
#ifdef __PS5__

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

void ps5_boot_trace(const char *step);

#define PS5_LOG_DIR "/app0/logs"
#define PS5_LOG_PATH PS5_LOG_DIR "/bt3.log"
#define PS5_PREVIOUS_LOG_PATH PS5_LOG_DIR "/bt3.prev.log"
#define PS5_LOG_BUFFER_SIZE (256 * 1024)

static char s_stderrBuffer[PS5_LOG_BUFFER_SIZE];
static char s_stdoutBuffer[PS5_LOG_BUFFER_SIZE];

/**
 * Names the fatal signals the handler reports.
 * @param signalNumber the signal delivered
 * @returns a fixed description for the boot trace
 */
static const char *ps5_signal_step(int signalNumber) {
    switch (signalNumber) {
    case SIGSEGV: return "fatal signal: SIGSEGV (invalid memory access)";
    case SIGBUS:  return "fatal signal: SIGBUS (bad address alignment or mapping)";
    case SIGILL:  return "fatal signal: SIGILL (illegal instruction)";
    case SIGFPE:  return "fatal signal: SIGFPE (arithmetic error)";
    case SIGABRT: return "fatal signal: SIGABRT (abort, see logs/bt3.log)";
    default:      return "fatal signal: unknown";
    }
}

int main(int argc, char *argv[]);

static char s_signalStack[64 * 1024];

/**
 * Records the signal and where it happened, flushes the buffered log and ends the process.
 * The addresses go to boot.txt with main's own address, so they can be resolved on the PC against
 * build-ps5/ps5-app/build/llvm-pie.elf whatever base the title was loaded at (subtract the
 * difference between this main and the ELF's).
 * @param signalNumber the signal delivered
 * @param info fault details (si_addr is the address that was accessed)
 * @param context the interrupted thread's registers
 */
static void ps5_fatal_signal_handler(int signalNumber, siginfo_t *info, void *context) {
    /* The context the console delivers is read as 64-bit words: its register block sits six words
     * further in than the SDK's ucontext_t says (seen on the first crash: mc_rip read a stack value,
     * while cs/rflags/ss were recognisable at these indexes). */
    enum { kRdi = 9, kRsi = 10, kRdx = 11, kRcx = 12, kRax = 15, kRbp = 17, kRip = 28, kRsp = 31, kStackWords = 16 };
    const unsigned long *words = (const unsigned long *)context;
    char line[256];

    ps5_boot_trace(ps5_signal_step(signalNumber));
    snprintf(line, sizeof line, "  fault address=%p main=%p", info != NULL ? info->si_addr : NULL, (void *)&main);
    ps5_boot_trace(line);
    if (words != NULL) {
        snprintf(line, sizeof line, "  rip=%016lx rsp=%016lx rbp=%016lx rax=%016lx", words[kRip], words[kRsp],
                 words[kRbp], words[kRax]);
        ps5_boot_trace(line);
        snprintf(line, sizeof line, "  rdi=%016lx rsi=%016lx rdx=%016lx rcx=%016lx", words[kRdi], words[kRsi],
                 words[kRdx], words[kRcx]);
        ps5_boot_trace(line);
    }
    /* Not async-signal-safe, but the process is ending and the buffered tail is the diagnosis. */
    fflush(stderr);
    fflush(stdout);
    /* Last, because the stack pointer may be the broken part: the words on top of the stack hold the
     * return addresses of the call chain. */
    if (words != NULL && words[kRsp] != 0) {
        const unsigned long *stack = (const unsigned long *)words[kRsp];
        for (size_t i = 0; i < kStackWords; i += 4) {
            snprintf(line, sizeof line, "  stack[%02zu]: %016lx %016lx %016lx %016lx", i, stack[i], stack[i + 1],
                     stack[i + 2], stack[i + 3]);
            ps5_boot_trace(line);
        }
    }
    _exit(128 + signalNumber);
}

/**
 * Writes the buffered log out twice a second. The title can be ended from outside (the system
 * closing it, a crash on a thread the handler cannot serve), and a log that only reaches the disk at
 * exit would be empty exactly when it is needed. Two writes a second cost nothing next to a frame.
 * @param unused thread argument, not used
 * @return never returns
 */
static void *ps5_log_flush_thread(void *unused) {
    static const struct timespec kFlushInterval = {0, 500 * 1000 * 1000};
    (void)unused;
    ps5_boot_trace("log: flush thread running");
    for (;;) {
        nanosleep(&kFlushInterval, NULL);
        fflush(stderr);
        fflush(stdout);
    }
    return NULL;
}

/**
 * Points stdout and stderr at the log file, appending.
 * @param when label written to the log, to tell the two calls apart
 */
static void ps5_log_redirect(const char *when) {
    if (freopen(PS5_LOG_PATH, "a", stderr) == NULL) {
        ps5_boot_trace("log: could not open logs/bt3.log for stderr");
    } else {
        setvbuf(stderr, s_stderrBuffer, _IOFBF, sizeof s_stderrBuffer);
        fprintf(stderr, "[ps5] stderr -> " PS5_LOG_PATH " (%s)\n", when);
        if (fflush(stderr) != 0) {
            ps5_boot_trace("log: writing to logs/bt3.log FAILED");
        }
    }
    if (freopen(PS5_LOG_PATH, "a", stdout) == NULL) {
        ps5_boot_trace("log: could not open logs/bt3.log for stdout");
    } else {
        setvbuf(stdout, s_stdoutBuffer, _IOFBF, sizeof s_stdoutBuffer);
    }
}

/**
 * Called first thing in main. The redirection done before main did not carry the runtime's output
 * on the console (only the constructor's own line reached the file), so it is done again once the
 * C runtime is fully up, and the flush thread starts here for the same reason.
 */
void ps5_log_main_started(void) {
    pthread_t flushThread;

    fflush(stderr);
    fflush(stdout);
    ps5_log_redirect("main");
    if (pthread_create(&flushThread, NULL, ps5_log_flush_thread, NULL) != 0) {
        ps5_boot_trace("log: flush thread not created, the log is written at exit only");
        return;
    }
    pthread_detach(flushThread);
}

__attribute__((constructor(103))) static void ps5_log_constructor(void) {
    static const int kFatalSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};

    mkdir(PS5_LOG_DIR, 0777);
    rename(PS5_LOG_PATH, PS5_PREVIOUS_LOG_PATH);
    /* Both streams append to the same file, so it must start empty even when the rename failed. */
    unlink(PS5_LOG_PATH);
    ps5_log_redirect("constructor");
    /* An alternate stack, so a stack overflow can still be reported. */
    stack_t alternateStack;
    alternateStack.ss_sp = s_signalStack;
    alternateStack.ss_size = sizeof s_signalStack;
    alternateStack.ss_flags = 0;
    sigaltstack(&alternateStack, NULL);

    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_sigaction = ps5_fatal_signal_handler;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&action.sa_mask);
    for (size_t i = 0; i < sizeof kFatalSignals / sizeof kFatalSignals[0]; ++i) {
        sigaction(kFatalSignals[i], &action, NULL);
    }
    ps5_boot_trace("log: logs/bt3.log open");
}

#endif
