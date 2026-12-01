/*
 * process_win32.c - starts programs and reads their output on Windows.
 * See process.h for the description of each public function.
 *
 * How it works: the child's standard output and standard error both write
 * into one anonymous pipe; the parent keeps the read end and polls it
 * without blocking (PeekNamedPipe, then ReadFile of only what is there).
 *
 * The wide (W) API is used everywhere: CreateProcessW receives a UTF-16
 * command line converted from our UTF-8 text. The ANSI (A) API would convert
 * through the system code page, which silently turns characters it cannot
 * represent (for example in a user's folder name) into '?'.
 *
 * This file is the only place that includes <windows.h> for processes;
 * process_posix.c holds the version for Linux and macOS.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdlib.h>
#include <string.h>

#include "sys/process.h"

/* How long run_and_capture sleeps between two looks at the child. Short enough
 * to feel instant, long enough not to keep a CPU core busy. */
#define PROCESS_POLL_INTERVAL_MS 10

/* Size of the stack buffer used to move output from the pipe into a TextBuffer. */
#define PROCESS_READ_CHUNK_SIZE 4096

/* Exit code given to a program stopped with TerminateProcess. */
#define PROCESS_TERMINATED_EXIT_CODE 1

/* Exit code reported when Windows could not tell us the real one. */
#define PROCESS_UNKNOWN_EXIT_CODE (-1)

/* The command line is built in a TextBuffer, which drops old lines past its
 * limit. Windows refuses command lines longer than 32767 characters, so this
 * limit is never reached by a command line CreateProcessW would accept. */
#define PROCESS_COMMAND_LINE_MAX_BYTES (1024 * 1024)

struct Process {
    HANDLE process_handle;       /* Owned; closed in process_free(). */
    HANDLE output_read_handle;   /* Read end of the output pipe. Owned. */
    bool has_exited;             /* Set once the exit was seen, so it is read once. */
    int exit_code;               /* Valid when has_exited is true. */
};

/* ------------------------------------------------------------------------- */
/* Command-line quoting                                                        */
/* ------------------------------------------------------------------------- */

/*
 * Windows does not pass an argument list to a new program: it passes ONE
 * string, and each program splits it again (the MSVC C runtime and
 * CommandLineToArgvW use the same rules). To make every argument arrive
 * exactly as written, we must quote it the way those rules undo:
 *
 *   - An argument with no space, tab or quote (and not empty) is written as is.
 *   - Otherwise it is wrapped in double quotes, and inside them:
 *       - a quote is written as \"
 *       - backslashes are only special right before a quote: N backslashes
 *         followed by a quote must be written as 2N backslashes plus \" ;
 *       - N backslashes at the very end must be doubled to 2N, because the
 *         closing quote we add would otherwise be escaped by them;
 *       - any other backslash is copied unchanged (so C:\path\ stays readable).
 *
 * Example: the argument   say "hi" \   becomes   "say \"hi\" \\"
 */

/*
 * Returns true if 'argument' must be wrapped in quotes to survive splitting.
 * An empty argument needs quotes too, or it would vanish entirely.
 */
static bool argument_needs_quotes(const char *argument)
{
    if (argument[0] == '\0') {
        return true;
    }
    return strpbrk(argument, " \t\n\v\"") != NULL;
}

/*
 * Returns how many backslashes appear in a row starting at 'text'.
 */
static size_t count_backslashes(const char *text)
{
    size_t backslash_count = 0;
    while (text[backslash_count] == '\\') {
        backslash_count++;
    }
    return backslash_count;
}

/*
 * Returns how many backslashes must be written for a run of 'backslash_count'
 * backslashes followed by 'following' (the next character, or '\0' at the end).
 * See the rules above: they are doubled before a quote (plus one to escape the
 * quote itself) and before the closing quote; elsewhere they stay literal.
 */
static size_t escaped_backslash_count(size_t backslash_count, char following)
{
    if (following == '"') {
        return backslash_count * 2 + 1;
    }
    if (following == '\0') {
        return backslash_count * 2;
    }
    return backslash_count;
}

/*
 * Appends 'repeat_count' copies of 'character' to 'line'.
 */
static bool append_repeated_char(TextBuffer *line, char character, size_t repeat_count)
{
    for (size_t copy_index = 0; copy_index < repeat_count; copy_index++) {
        if (!text_buffer_append(line, &character, 1)) {
            return false;
        }
    }
    return true;
}

/*
 * Appends 'argument' wrapped in quotes, escaped by the rules described above.
 */
static bool append_quoted_argument(TextBuffer *line, const char *argument)
{
    bool is_ok = text_buffer_append(line, "\"", 1);
    size_t char_index = 0;
    while (is_ok && argument[char_index] != '\0') {
        size_t backslash_count = count_backslashes(&argument[char_index]);
        char_index += backslash_count;
        char following = argument[char_index];

        size_t backslashes_to_write = escaped_backslash_count(backslash_count, following);
        is_ok = append_repeated_char(line, '\\', backslashes_to_write);
        if (is_ok && following != '\0') {
            is_ok = text_buffer_append(line, &following, 1);
            char_index++;
        }
    }
    return is_ok && text_buffer_append(line, "\"", 1);
}

/*
 * Appends a space and then 'argument', quoted only when it needs it.
 */
static bool append_argument(TextBuffer *line, const char *argument)
{
    if (!text_buffer_append(line, " ", 1)) {
        return false;
    }
    if (argument_needs_quotes(argument)) {
        return append_quoted_argument(line, argument);
    }
    return text_buffer_append(line, argument, strlen(argument));
}

/*
 * Appends the program name, always in quotes.
 *
 * The program name follows simpler rules than the other arguments: Windows
 * reads it up to the next quote, with no backslash escapes, so a path such as
 * "C:\Program Files\scrcpy\" must NOT have its backslashes doubled. A quote
 * cannot appear in a Windows file name, so such a path is refused.
 */
static bool append_program_name(TextBuffer *line, const char *program_path)
{
    if (strchr(program_path, '"') != NULL) {
        return false;
    }
    return text_buffer_append(line, "\"", 1)
        && text_buffer_append(line, program_path, strlen(program_path))
        && text_buffer_append(line, "\"", 1);
}

/*
 * Builds the full command line (program name plus quoted arguments) in UTF-8.
 */
static bool build_command_line(const char *program_path, const StringList *arguments,
                               TextBuffer *line_out)
{
    if (!append_program_name(line_out, program_path)) {
        return false;
    }
    for (size_t argument_index = 0; argument_index < arguments->count; argument_index++) {
        if (!append_argument(line_out, arguments->items[argument_index])) {
            return false;
        }
    }
    return true;
}

/*
 * Converts UTF-8 'text' to a newly allocated UTF-16 string.
 * Returns NULL if the text is not valid UTF-8 or memory ran out.
 * The caller frees the result with free().
 */
static wchar_t *convert_utf8_to_wide(const char *text)
{
    /* With a length of -1 the count includes the terminating '\0'.
     * MB_ERR_INVALID_CHARS makes bad input fail instead of becoming '?'. */
    int wide_length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0);
    if (wide_length <= 0) {
        return NULL;
    }

    wchar_t *wide_text = malloc((size_t)wide_length * sizeof(*wide_text));
    if (wide_text == NULL) {
        return NULL;
    }
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1,
                            wide_text, wide_length) != wide_length) {
        free(wide_text);
        return NULL;
    }
    return wide_text;
}

/*
 * Returns the quoted command line as a newly allocated UTF-16 string, or NULL
 * on failure. The caller frees it with free().
 */
static wchar_t *build_wide_command_line(const char *program_path, const StringList *arguments)
{
    TextBuffer line;
    text_buffer_init(&line, PROCESS_COMMAND_LINE_MAX_BYTES);

    wchar_t *wide_line = NULL;
    if (build_command_line(program_path, arguments, &line)) {
        wide_line = convert_utf8_to_wide(text_buffer_get_text(&line));
    }
    text_buffer_free(&line);
    return wide_line;
}

/* ------------------------------------------------------------------------- */
/* Starting the child                                                          */
/* ------------------------------------------------------------------------- */

/*
 * Creates the pipe the child writes its output into.
 * Only the write end is inheritable: the child must not get a copy of the
 * read end, or it would keep the pipe alive for no reason.
 */
static bool create_output_pipe(HANDLE *read_handle_out, HANDLE *write_handle_out)
{
    SECURITY_ATTRIBUTES security;
    memset(&security, 0, sizeof(security));
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    if (!CreatePipe(read_handle_out, write_handle_out, &security, 0)) {
        return false;
    }
    if (!SetHandleInformation(*read_handle_out, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(*read_handle_out);
        CloseHandle(*write_handle_out);
        return false;
    }
    return true;
}

/*
 * Creates an attribute list that tells CreateProcessW to pass ONLY the handle
 * stored at 'inherited_handle' to the child. Without it, bInheritHandles=TRUE
 * passes every inheritable handle of our program (for example the pipe of a
 * scrcpy started earlier), which can keep pipes open forever.
 *
 * Trap: UpdateProcThreadAttribute stores the POINTER, not the handle value,
 * so 'inherited_handle' must stay valid until the list is deleted.
 *
 * Returns the list, or NULL on failure. Release it with free_attribute_list().
 */
static LPPROC_THREAD_ATTRIBUTE_LIST create_handle_list_attribute(HANDLE *inherited_handle)
{
    SIZE_T list_size = 0;
    /* This first call is expected to fail: it only reports the size needed. */
    InitializeProcThreadAttributeList(NULL, 1, 0, &list_size);

    /* The list type is opaque, so its size comes from Windows, not from sizeof. */
    LPPROC_THREAD_ATTRIBUTE_LIST attribute_list = malloc(list_size);
    if (attribute_list == NULL) {
        return NULL;
    }
    if (!InitializeProcThreadAttributeList(attribute_list, 1, 0, &list_size)) {
        free(attribute_list);
        return NULL;
    }
    if (!UpdateProcThreadAttribute(attribute_list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                   inherited_handle, sizeof(*inherited_handle), NULL, NULL)) {
        DeleteProcThreadAttributeList(attribute_list);
        free(attribute_list);
        return NULL;
    }
    return attribute_list;
}

/*
 * Releases a list made by create_handle_list_attribute().
 */
static void free_attribute_list(LPPROC_THREAD_ATTRIBUTE_LIST attribute_list)
{
    DeleteProcThreadAttributeList(attribute_list);
    free(attribute_list);
}

/*
 * Runs CreateProcessW with standard output and error going to 'write_handle'.
 * 'command_line' must be writable: CreateProcessW may modify it in place
 * (a documented trap; passing a string literal crashes).
 *
 * Returns true and the process handle on success.
 */
static bool launch_child(wchar_t *command_line, HANDLE write_handle, HANDLE *process_handle_out)
{
    HANDLE inherited_handle = write_handle;
    LPPROC_THREAD_ATTRIBUTE_LIST attribute_list = create_handle_list_attribute(&inherited_handle);
    if (attribute_list == NULL) {
        return false;
    }

    STARTUPINFOEXW startup_info;
    memset(&startup_info, 0, sizeof(startup_info));
    startup_info.StartupInfo.cb = sizeof(startup_info);
    startup_info.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    /* The child has no input: scrcpy and adb never read it, and a GUI
     * program has no console input to give them anyway. */
    startup_info.StartupInfo.hStdInput = NULL;
    startup_info.StartupInfo.hStdOutput = write_handle;
    startup_info.StartupInfo.hStdError = write_handle;
    startup_info.lpAttributeList = attribute_list;

    /* The application name is NULL on purpose: only then does Windows search
     * PATH for a bare name such as "adb". CREATE_NO_WINDOW stops a console
     * window from popping up for console programs started from our GUI. */
    PROCESS_INFORMATION process_info;
    memset(&process_info, 0, sizeof(process_info));
    BOOL was_created = CreateProcessW(NULL, command_line, NULL, NULL, TRUE,
                                      CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
                                      NULL, NULL, &startup_info.StartupInfo, &process_info);
    free_attribute_list(attribute_list);
    if (!was_created) {
        return false;
    }

    /* We never use the main thread handle; close it now so it does not leak. */
    CloseHandle(process_info.hThread);
    *process_handle_out = process_info.hProcess;
    return true;
}

/*
 * Creates the output pipe and starts the child, filling 'process'.
 */
static bool start_child(Process *process, wchar_t *command_line)
{
    HANDLE write_handle = NULL;
    if (!create_output_pipe(&process->output_read_handle, &write_handle)) {
        return false;
    }

    bool was_launched = launch_child(command_line, write_handle, &process->process_handle);

    /* The parent must close its own copy of the write end right away. A pipe
     * only reports end-of-file when EVERY write end is closed; if we kept
     * ours, reads would never see the end even after the child exits. */
    CloseHandle(write_handle);

    if (!was_launched) {
        CloseHandle(process->output_read_handle);
        process->output_read_handle = NULL;
    }
    return was_launched;
}

Process *process_start(const char *program_path, const StringList *arguments)
{
    if (program_path == NULL || arguments == NULL) {
        return NULL;
    }

    wchar_t *command_line = build_wide_command_line(program_path, arguments);
    if (command_line == NULL) {
        return NULL;
    }

    Process *process = calloc(1, sizeof(*process));
    bool was_started = process != NULL && start_child(process, command_line);
    free(command_line);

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

    /* Checked BEFORE looking at the pipe: if the child had already ended
     * and the pipe is empty now, nothing can arrive later. (Checking after
     * would race with the child's last write.) This also ends reading when a
     * grandchild, such as the adb server, still holds the pipe open. */
    bool had_ended = !process_is_running(process, NULL);

    /* ReadFile on an anonymous pipe waits until data arrives; anonymous
     * pipes have no non-blocking mode. PeekNamedPipe never waits, so we ask
     * it how much is there and read only that. It fails once the pipe is
     * empty and every write end is closed. */
    DWORD bytes_available = 0;
    if (!PeekNamedPipe(process->output_read_handle, NULL, 0, NULL, &bytes_available, NULL)) {
        return false;
    }
    if (bytes_available == 0) {
        return !had_ended;
    }

    /* The cast is safe: the value is only used when buffer_size is smaller. */
    DWORD buffer_capacity = buffer_size < MAXDWORD ? (DWORD)buffer_size : MAXDWORD;
    DWORD bytes_to_read = bytes_available < buffer_capacity ? bytes_available : buffer_capacity;
    DWORD bytes_read = 0;
    if (!ReadFile(process->output_read_handle, buffer, bytes_to_read, &bytes_read, NULL)) {
        return false;
    }
    *bytes_read_out = bytes_read;
    return true;
}

bool process_is_running(Process *process, int *exit_code_out)
{
    if (process == NULL) {
        return false;
    }

    /* GetExitCodeProcess alone is not enough: it returns STILL_ACTIVE (259)
     * while the program runs, and a program that really exits with 259
     * would look alive forever. Waiting with a zero timeout asks the kernel. */
    if (!process->has_exited) {
        DWORD wait_result = WaitForSingleObject(process->process_handle, 0);
        if (wait_result == WAIT_TIMEOUT) {
            return true;
        }
        DWORD raw_exit_code = 0;
        bool has_code = wait_result == WAIT_OBJECT_0
            && GetExitCodeProcess(process->process_handle, &raw_exit_code);
        /* Codes above INT_MAX (crash codes such as 0xC0000005) become negative,
         * the same number cmd.exe shows in %ERRORLEVEL%. */
        process->exit_code = has_code ? (int)raw_exit_code : PROCESS_UNKNOWN_EXIT_CODE;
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
    /* TerminateProcess is the only way to stop a program that has no window
     * to send WM_CLOSE to. It can fail if the program exits at the same
     * moment, which is fine: it is stopped either way. */
    TerminateProcess(process->process_handle, PROCESS_TERMINATED_EXIT_CODE);
}

void process_free(Process *process)
{
    if (process == NULL) {
        return;
    }
    process_stop(process);
    CloseHandle(process->process_handle);
    CloseHandle(process->output_read_handle);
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
    /* GetTickCount64 does not wrap around after 49 days like GetTickCount. */
    ULONGLONG start_ms = GetTickCount64();
    while (process_is_running(process, NULL)) {
        /* Reading while the program runs matters: a pipe holds only a few
         * kilobytes, and a program whose pipe is full waits forever. */
        if (!collect_available_output(process, output)) {
            return false;
        }
        if (GetTickCount64() - start_ms > (ULONGLONG)timeout_ms) {
            return false;
        }
        Sleep(PROCESS_POLL_INTERVAL_MS);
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
