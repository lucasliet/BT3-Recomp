/*
 * Log file and crash breadcrumbs for the PS5 title, which has no console. stdout and stderr go to
 * logs/bt3.log in the title folder (the previous run is kept as bt3.prev.log), fully buffered: a
 * disk write on the PS5 costs tens of milliseconds, and the runtime logs every few frames. The
 * buffer is flushed at exit and from the fatal-signal handler, which also leaves the signal in
 * boot.txt, so a crash keeps both its last log lines and its cause.
 */
#ifdef __PS5__

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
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

/**
 * Records the signal, flushes the buffered log and ends the process.
 * @param signalNumber the signal delivered
 */
static void ps5_fatal_signal_handler(int signalNumber) {
    ps5_boot_trace(ps5_signal_step(signalNumber));
    /* Not async-signal-safe, but the process is ending and the buffered tail is the diagnosis. */
    fflush(stderr);
    fflush(stdout);
    _exit(128 + signalNumber);
}

__attribute__((constructor(103))) static void ps5_log_constructor(void) {
    static const int kFatalSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};

    mkdir(PS5_LOG_DIR, 0777);
    rename(PS5_LOG_PATH, PS5_PREVIOUS_LOG_PATH);
    /* Both streams append to the same file, so it must start empty even when the rename failed. */
    unlink(PS5_LOG_PATH);
    if (freopen(PS5_LOG_PATH, "a", stderr) == NULL) {
        ps5_boot_trace("log: could not open logs/bt3.log for stderr");
    } else {
        setvbuf(stderr, s_stderrBuffer, _IOFBF, sizeof s_stderrBuffer);
    }
    if (freopen(PS5_LOG_PATH, "a", stdout) == NULL) {
        ps5_boot_trace("log: could not open logs/bt3.log for stdout");
    } else {
        setvbuf(stdout, s_stdoutBuffer, _IOFBF, sizeof s_stdoutBuffer);
    }
    for (size_t i = 0; i < sizeof kFatalSignals / sizeof kFatalSignals[0]; ++i) {
        signal(kFatalSignals[i], ps5_fatal_signal_handler);
    }
    ps5_boot_trace("log: logs/bt3.log open");
}

#endif
