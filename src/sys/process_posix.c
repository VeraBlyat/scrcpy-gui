/*
 * process_posix.c - starts programs and reads their output on Linux and macOS.
 * See process.h for the description of each public function.
 *
 * How it works: fork() makes a copy of our program, the copy points its
 * standard output and standard error at one pipe (dup2) and then replaces
 * itself with the wanted program (execvp, no shell). The parent keeps the
 * read end of the pipe in non-blocking mode and polls it.
 *
 * process_win32.c holds the version for Windows.
 */

/* Must come before any #include: in strict C11 mode (CMAKE_C_EXTENSIONS OFF)
 * the system headers hide everything that is not standard C, including
 * fork, pipe, kill, waitpid and nanosleep. This asks for POSIX 2008. */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "sys/process.h"

/* How long to sleep between two looks at the child, in milliseconds. */
#define PROCESS_POLL_INTERVAL_MS 10

/* Size of the stack buffer used to move output from the pipe into a TextBuffer. */
#define PROCESS_READ_CHUNK_SIZE 4096

/* How many polls process_free() waits after SIGTERM before using SIGKILL
 * (100 polls of 10 ms = 1 second). */
#define PROCESS_STOP_WAIT_POLLS 100

/* Exit code of the forked child when execvp fails (the shell convention for
 * "command not found"). The parent never reports it: it returns NULL instead. */
#define PROCESS_EXEC_FAILED_EXIT_CODE 127

/* Shells report a program killed by signal N with exit code 128 + N. */
#define PROCESS_SIGNAL_EXIT_CODE_BASE 128

/* Exit code reported when the system could not tell us the real one. */
#define PROCESS_UNKNOWN_EXIT_CODE (-1)

/* Indexes of the two descriptors filled by pipe(). */
#define PIPE_READ_END 0
#define PIPE_WRITE_END 1

struct Process {
    pid_t process_id;
    int output_read_descriptor;   /* Read end of the output pipe. Owned. */
    bool has_exited;              /* Set once waitpid() collected the exit status. */
    int exit_code;                /* Valid when has_exited is true. */
};

/* ------------------------------------------------------------------------- */
/* Small helpers                                                               */
/* ------------------------------------------------------------------------- */

/*
 * Sleeps for 'milliseconds'. nanosleep is used because usleep was removed
 * from POSIX 2008.
 */
static void sleep_milliseconds(long milliseconds)
{
    struct timespec duration;
    duration.tv_sec = milliseconds / 1000;
    duration.tv_nsec = (milliseconds % 1000) * 1000000L;
    nanosleep(&duration, NULL);
}

/*
 * Returns a time in milliseconds that only moves forward.
 * CLOCK_MONOTONIC is not affected when the user changes the system clock.
 */
static long long monotonic_milliseconds(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000L;
}

/*
 * Adds 'flag' to the descriptor flags (F_GETFD/F_SETFD) or the file status
 * flags (F_GETFL/F_SETFL), depending on 'get_command' / 'set_command'.
 */
static bool add_descriptor_flag(int descriptor, int get_command, int set_command, int flag)
{
    int current_flags = fcntl(descriptor, get_command);
    if (current_flags == -1) {
        return false;
    }
    return fcntl(descriptor, set_command, current_flags | flag) != -1;
}

/*
 * Marks a descriptor "close on exec", so programs we start never inherit it
 * by accident (they would keep our pipes open).
 */
static bool set_close_on_exec(int descriptor)
{
    return add_descriptor_flag(descriptor, F_GETFD, F_SETFD, FD_CLOEXEC);
}

/*
 * Creates a pipe whose two ends are both close-on-exec. (pipe2() would do
 * this in one step without a race, but it is not in POSIX 2008.)
 */
static bool create_private_pipe(int pipe_descriptors[2])
{
    if (pipe(pipe_descriptors) == -1) {
        return false;
    }
    if (!set_close_on_exec(pipe_descriptors[PIPE_READ_END])
        || !set_close_on_exec(pipe_descriptors[PIPE_WRITE_END])) {
        close(pipe_descriptors[PIPE_READ_END]);
        close(pipe_descriptors[PIPE_WRITE_END]);
        return false;
    }
    return true;
}

/*
 * Builds the NULL-terminated argument array execvp needs: the program name,
 * then the arguments. The strings are not copied; they still belong to the
 * caller. Returns NULL if memory ran out. Free the array with free().
 */
static char **build_argument_vector(const char *program_path, const StringList *arguments)
{
    size_t vector_length = arguments->count + 2;   /* program name + arguments + NULL */
    char **argument_vector = malloc(vector_length * sizeof(*argument_vector));
    if (argument_vector == NULL) {
        return NULL;
    }

    /* execvp takes 'char *const[]' for historical reasons but never changes
     * the strings, so dropping const here is safe. */
    argument_vector[0] = (char *)program_path;
    for (size_t argument_index = 0; argument_index < arguments->count; argument_index++) {
        argument_vector[argument_index + 1] = arguments->items[argument_index];
    }
    argument_vector[vector_length - 1] = NULL;
    return argument_vector;
}

/* ------------------------------------------------------------------------- */
/* Starting the child                                                          */
/* ------------------------------------------------------------------------- */

/*
 * Runs in the forked child and never returns.
 *
 * Between fork() and exec only "async-signal-safe" functions may be used
 * (no malloc, no printf): another thread of the parent may have held a lock
 * at the moment of the fork, and that lock stays locked forever in the copy.
 *
 * If execvp fails, errno is sent through 'status_descriptor' so the parent
 * can tell "program not found" apart from "program started".
 */
_Noreturn static void run_child(char **argument_vector, int output_descriptor,
                                int status_descriptor)
{
    /* dup2 clears close-on-exec on the new descriptors 1 and 2, so the
     * program keeps them while the original pipe descriptors are closed. */
    dup2(output_descriptor, STDOUT_FILENO);
    dup2(output_descriptor, STDERR_FILENO);

    /* Like on Windows, the child gets no input: scrcpy and adb never read it,
     * and it must not steal input from the terminal that started us. */
    int null_descriptor = open("/dev/null", O_RDONLY);
    if (null_descriptor != -1) {
        dup2(null_descriptor, STDIN_FILENO);
        close(null_descriptor);
    }

    execvp(argument_vector[0], argument_vector);

    int exec_error = errno;
    ssize_t bytes_written = write(status_descriptor, &exec_error, sizeof(exec_error));
    (void)bytes_written;   /* Nothing more can be done if this fails; exit anyway. */

    /* _exit, not exit: exit() would run the parent's atexit handlers and
     * flush stdio buffers copied from the parent, printing output twice. */
    _exit(PROCESS_EXEC_FAILED_EXIT_CODE);
}

/*
 * Waits until the child either started its program or failed to.
 *
 * The status pipe's write end is close-on-exec, so a successful execvp
 * closes it and read() returns 0 (end of file). A failed execvp writes errno
 * first, so read() returns data. Returns true if the program started.
 */
static bool wait_for_exec_result(int status_descriptor)
{
    int exec_error = 0;
    ssize_t bytes_read = -1;
    do {
        bytes_read = read(status_descriptor, &exec_error, sizeof(exec_error));
    } while (bytes_read == -1 && errno == EINTR);   /* A signal interrupted the wait. */

    return bytes_read == 0;
}

/*
 * Forks and starts the program. 'output_pipe' is the pipe for its output;
 * the parent's copy of the write end is always closed here, even on failure.
 * Returns the child's process id, or -1 if the program could not be started.
 */
static pid_t fork_and_exec(char **argument_vector, int output_pipe[2])
{
    int status_pipe[2];
    if (!create_private_pipe(status_pipe)) {
        close(output_pipe[PIPE_WRITE_END]);
        return -1;
    }

    pid_t process_id = fork();
    if (process_id == 0) {
        close(output_pipe[PIPE_READ_END]);
        close(status_pipe[PIPE_READ_END]);
        run_child(argument_vector, output_pipe[PIPE_WRITE_END], status_pipe[PIPE_WRITE_END]);
    }

    /* The parent must close its copies of both write ends. A pipe only
     * reports end-of-file when EVERY write end is closed; keeping ours would
     * make reads wait forever even after the child is gone. */
    close(output_pipe[PIPE_WRITE_END]);
    close(status_pipe[PIPE_WRITE_END]);

    bool has_started = process_id > 0 && wait_for_exec_result(status_pipe[PIPE_READ_END]);
    close(status_pipe[PIPE_READ_END]);

    if (process_id > 0 && !has_started) {
        /* The child exits right away; collect it so it does not stay a zombie. */
        waitpid(process_id, NULL, 0);
    }
    return has_started ? process_id : -1;
}

/*
 * Creates the output pipe and starts the child, filling 'process'.
 */
static bool start_child(Process *process, char **argument_vector)
{
    int output_pipe[2];
    if (!create_private_pipe(output_pipe)) {
        return false;
    }

    /* O_NONBLOCK makes read() return at once with EAGAIN when the pipe is
     * empty, instead of waiting for the child to write something. */
    if (!add_descriptor_flag(output_pipe[PIPE_READ_END], F_GETFL, F_SETFL, O_NONBLOCK)) {
        close(output_pipe[PIPE_READ_END]);
        close(output_pipe[PIPE_WRITE_END]);
        return false;
    }

    pid_t process_id = fork_and_exec(argument_vector, output_pipe);
    if (process_id == -1) {
        close(output_pipe[PIPE_READ_END]);
        return false;
    }

    process->process_id = process_id;
    process->output_read_descriptor = output_pipe[PIPE_READ_END];
    return true;
}

Process *process_start(const char *program_path, const StringList *arguments)
{
    if (program_path == NULL || arguments == NULL) {
        return NULL;
    }

    char **argument_vector = build_argument_vector(program_path, arguments);
    if (argument_vector == NULL) {
        return NULL;
    }

    Process *process = calloc(1, sizeof(*process));
    bool was_started = process != NULL && start_child(process, argument_vector);
    free(argument_vector);

    if (!was_started) {
        free(process);
        return NULL;
    }
    return process;
}

/* ------------------------------------------------------------------------- */
/* Watching and reading                                                        */
/* ------------------------------------------------------------------------- */

bool process_read_output(Process *process, char *buffer, size_t buffer_size,
                         size_t *bytes_read_out)
{
    if (process == NULL || buffer == NULL || buffer_size == 0 || bytes_read_out == NULL) {
        return false;
    }
    *bytes_read_out = 0;

    /* Checked BEFORE reading: if the child had already ended and the pipe is
     * empty now, nothing can arrive later. This also ends reading when a
     * grandchild, such as the adb server, still holds the pipe open. */
    bool had_ended = !process_is_running(process, NULL);

    ssize_t bytes_read = read(process->output_read_descriptor, buffer, buffer_size);
    if (bytes_read > 0) {
        *bytes_read_out = (size_t)bytes_read;   /* Safe: checked positive just above. */
        return true;
    }
    if (bytes_read == 0) {
        return false;   /* End of file: every write end is closed. */
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
        return !had_ended;   /* Nothing ready yet. */
    }
    return false;
}

/*
 * Turns a waitpid() status into an exit code.
 */
static int exit_code_from_status(int status)
{
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return PROCESS_SIGNAL_EXIT_CODE_BASE + WTERMSIG(status);
    }
    return PROCESS_UNKNOWN_EXIT_CODE;
}

bool process_is_running(Process *process, int *exit_code_out)
{
    if (process == NULL) {
        return false;
    }

    /* waitpid() can collect an exit status only once (the child is then
     * gone for good), so the result is stored for later calls. */
    if (!process->has_exited) {
        int status = 0;
        pid_t wait_result = waitpid(process->process_id, &status, WNOHANG);
        if (wait_result == 0) {
            return true;
        }
        bool has_status = wait_result == process->process_id;
        process->exit_code = has_status ? exit_code_from_status(status)
                                        : PROCESS_UNKNOWN_EXIT_CODE;
        process->has_exited = true;
    }

    if (exit_code_out != NULL) {
        *exit_code_out = process->exit_code;
    }
    return false;
}

void process_stop(Process *process)
{
    if (!process_is_running(process, NULL)) {
        return;
    }
    /* SIGTERM (not SIGKILL) lets scrcpy close its window and the connection
     * to the device cleanly. */
    kill(process->process_id, SIGTERM);
}

/*
 * Waits up to about a second for a stopped program to end, then forces it
 * with SIGKILL. Waiting is required: a child that ended but was never
 * collected with waitpid() stays in the process table as a "zombie".
 */
static void wait_for_exit_or_kill(Process *process)
{
    for (int poll_index = 0; poll_index < PROCESS_STOP_WAIT_POLLS; poll_index++) {
        if (!process_is_running(process, NULL)) {
            return;
        }
        sleep_milliseconds(PROCESS_POLL_INTERVAL_MS);
    }
    kill(process->process_id, SIGKILL);
    waitpid(process->process_id, NULL, 0);
    process->has_exited = true;
    process->exit_code = PROCESS_SIGNAL_EXIT_CODE_BASE + SIGKILL;
}

void process_free(Process *process)
{
    if (process == NULL) {
        return;
    }
    process_stop(process);
    wait_for_exit_or_kill(process);
    close(process->output_read_descriptor);
    free(process);
}

/* ------------------------------------------------------------------------- */
/* Run to completion                                                           */
/* ------------------------------------------------------------------------- */

/*
 * Moves all output that is ready right now into 'output'.
 * Returns false only if memory ran out.
 */
static bool collect_available_output(Process *process, TextBuffer *output)
{
    char chunk[PROCESS_READ_CHUNK_SIZE];
    size_t bytes_read = 0;
    while (process_read_output(process, chunk, sizeof(chunk), &bytes_read) && bytes_read > 0) {
        if (!text_buffer_append(output, chunk, bytes_read)) {
            return false;
        }
    }
    return true;
}

/*
 * Collects output until the program ends.
 * Returns false if it ran longer than 'timeout_ms' or memory ran out.
 */
static bool collect_until_exit(Process *process, TextBuffer *output, int timeout_ms)
{
    long long start_ms = monotonic_milliseconds();
    while (process_is_running(process, NULL)) {
        /* Reading while the program runs matters: a pipe holds only a few
         * kilobytes, and a program whose pipe is full waits forever. */
        if (!collect_available_output(process, output)) {
            return false;
        }
        if (monotonic_milliseconds() - start_ms > timeout_ms) {
            return false;
        }
        sleep_milliseconds(PROCESS_POLL_INTERVAL_MS);
    }
    return true;
}

bool process_run_and_capture(const ProcessCommand *command, TextBuffer *output,
                             int *exit_code_out)
{
    if (command == NULL || command->program_path == NULL || command->arguments == NULL
        || output == NULL || command->timeout_ms < 0) {
        return false;
    }

    Process *process = process_start(command->program_path, command->arguments);
    if (process == NULL) {
        return false;
    }

    /* After the exit, the last output may still sit in the pipe: drain it. */
    bool has_finished = collect_until_exit(process, output, command->timeout_ms)
        && collect_available_output(process, output);
    if (has_finished) {
        process_is_running(process, exit_code_out);
    }

    process_free(process);
    return has_finished;
}
