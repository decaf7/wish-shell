/*
 * wish.c - My Unix Shell Project
 *
 * Implements a shell with basic functionality plus some extra features
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <glob.h>
#include <ctype.h>
#include <pwd.h>
#include <termios.h>

#ifdef READLINE_AVAILABLE
#include <readline/readline.h>
#include <readline/history.h>
#endif

/* Constants */
#define MAX_CMD_LEN 1024
#define MAX_ARGS 100
#define MAX_PATH_DIRS 50
#define MAX_HISTORY 1000
#define MAX_ALIASES 100
#define MAX_ENV_VARS 500

/* ANSI Color Codes */
#define RESET       "\033[0m"
#define BOLD        "\033[1m"
#define RED         "\033[31m"
#define GREEN       "\033[32m"
#define YELLOW      "\033[33m"
#define BLUE        "\033[34m"
#define MAGENTA     "\033[35m"
#define CYAN        "\033[36m"
#define WHITE       "\033[37m"
#define BRIGHT_RED  "\033[91m"
#define BRIGHT_GREEN "\033[92m"
#define BRIGHT_YELLOW "\033[93m"
#define BRIGHT_BLUE "\033[94m"
#define BRIGHT_MAGENTA "\033[95m"
#define BRIGHT_CYAN "\033[96m"
#define BRIGHT_WHITE "\033[97m"

/* Background Colors */
#define BG_RED      "\033[41m"
#define BG_GREEN    "\033[42m"
#define BG_BLUE     "\033[44m"

/* Global variables */
static char *search_paths[MAX_PATH_DIRS];
static int num_paths = 0;
static char *command_history[MAX_HISTORY];
static int history_count = 0;
static int batch_mode = 0;
static FILE *batch_file = NULL;

/* Alias structure */
typedef struct {
    char *name;
    char *value;
} alias_t;

static alias_t aliases[MAX_ALIASES];
static int alias_count = 0;

/* Function declarations */
void print_error(void);
void cleanup_shell(void);
void signal_handler(int sig);
char *read_line(void);
char **parse_line(char *line);
char **expand_wildcards(char **args);
char *expand_variables(char *str);
int execute_command(char **args);
int execute_builtin(char **args);
int is_builtin(char *cmd);
void execute_parallel_commands(char *line);
int handle_redirection(char **args, int *redirect_fd);
char **expand_alias(char **args);
pid_t start_command(char **args);
void handle_pipes(char **args);
char *find_command(char *cmd);
void init_shell(void);
void add_to_history(char *line);
void print_history(void);
void add_alias(char *name, char *value);
char *get_alias(char *name);
void print_aliases(void);
void print_startup_banner(void);
void print_success_message(char *msg);
void print_command_separator(void);
char *get_current_dir_prompt(void);

/* Built-in command functions */
int wish_exit(char **args);
int wish_cd(char **args);
int wish_path(char **args);
int wish_history(char **args);
int wish_alias(char **args);
int wish_echo(char **args);
int wish_pwd(char **args);
int wish_help(char **args);

/* Built-in commands lookup table */
struct {
    char *name;
    int (*func)(char **);
} builtins[] = {
    {"exit", wish_exit},
    {"cd", wish_cd},
    {"path", wish_path},
    {"history", wish_history},
    {"alias", wish_alias},
    {"echo", wish_echo},
    {"pwd", wish_pwd},
    {"help", wish_help},
    {NULL, NULL}
};

/**
 * Print the standard error message
 */
void print_error(void) {
    char error_message[30] = "An error has occurred\n";
    write(STDERR_FILENO, error_message, strlen(error_message));
}

/**
 * Print startup message
 */
void print_startup_banner(void) {
    printf("\n");
    printf(CYAN "=== WISH Shell ===\n");
    printf(GREEN "Welcome to my custom shell!\n");
    printf(YELLOW "Type 'help' for available commands\n");
    printf(RESET "\n");
}

/**
 * Print success message with colors
 */
void print_success_message(char *msg) {
    printf(BRIGHT_GREEN "✅ " RESET GREEN "%s" RESET "\n", msg);
}

/**
 * Print command separator
 */
void print_command_separator(void) {
    printf(BLUE "────────────────────────────────────────" RESET "\n");
}

/**
 * Signal handler for SIGINT and SIGTSTP
 */
void signal_handler(int sig) {
    if (sig == SIGINT) {
        printf("\n");
        if (!batch_mode) {
#ifdef READLINE_AVAILABLE
            rl_on_new_line();
            rl_replace_line("", 0);
            rl_redisplay();
#else
            printf("wish> ");
            fflush(stdout);
#endif
        }
    }
    /* Ignore SIGTSTP in shell */
}

/**
 * Initialize shell settings
 */
void init_shell(void) {
    /* Set up signal handlers */
    signal(SIGINT, signal_handler);
    signal(SIGTSTP, signal_handler);

    /* Initialize default path */
    search_paths[0] = strdup("/bin");
    num_paths = 1;

    /* Print startup banner in interactive mode */
    if (!batch_mode) {
        print_startup_banner();
#ifdef READLINE_AVAILABLE
        using_history();
        rl_bind_key('\t', rl_complete);
#endif
    }

    /* Register cleanup function */
    atexit(cleanup_shell);
}

/**
 * Cleanup shell resources
 */
void cleanup_shell(void) {
    int i;

    /* Free search paths */
    for (i = 0; i < num_paths; i++) {
        free(search_paths[i]);
    }

    /* Free command history */
    for (i = 0; i < history_count; i++) {
        free(command_history[i]);
    }

    /* Free aliases */
    for (i = 0; i < alias_count; i++) {
        free(aliases[i].name);
        free(aliases[i].value);
    }

    /* Close batch file if open */
    if (batch_file && batch_file != stdin) {
        fclose(batch_file);
    }
}

/**
 * Generate enhanced prompt with current directory and colors
 */
char *get_current_dir_prompt(void) {
    static char prompt[512];
    char *cwd = getcwd(NULL, 0);
    char *home = getenv("HOME");
    char *display_path = cwd;

    /* Replace home directory with ~ */
    if (home && cwd && strncmp(cwd, home, strlen(home)) == 0) {
        static char short_path[256];
        snprintf(short_path, sizeof(short_path), "~%s", cwd + strlen(home));
        display_path = short_path;
    }

    /* Create simple colored prompt */
    snprintf(prompt, sizeof(prompt),
             GREEN "wish" RESET ":" BLUE "%s" RESET "> ",
             display_path ? display_path : "?");

    if (cwd) free(cwd);
    return prompt;
}

/**
 * Read a line of input
 */
char *read_line(void) {
    char *line = NULL;

    if (batch_mode) {
        size_t len = 0;
        ssize_t read = getline(&line, &len, batch_file);
        if (read == -1) {
            if (line) free(line);
            return NULL;
        }

        /* Remove trailing newline */
        if (line[strlen(line) - 1] == '\n') {
            line[strlen(line) - 1] = '\0';
        }
    } else {
#ifdef READLINE_AVAILABLE
        /* Interactive mode with readline */
        char *prompt = get_current_dir_prompt();
        line = readline(prompt);

        /* Add to history if non-empty */
        if (line && *line) {
            add_history(line);
            add_to_history(line);
        }
#else
        /* Fallback to basic input */
        printf("%s", get_current_dir_prompt());
        fflush(stdout);

        size_t len = 0;
        ssize_t read = getline(&line, &len, stdin);
        if (read == -1) {
            if (line) free(line);
            return NULL;
        }

        /* Remove trailing newline */
        if (line[strlen(line) - 1] == '\n') {
            line[strlen(line) - 1] = '\0';
        }

        /* Add to history if non-empty */
        if (line && *line) {
            add_to_history(line);
        }
#endif
    }

    return line;
}

/**
 * Add command to internal history
 */
void add_to_history(char *line) {
    if (history_count < MAX_HISTORY) {
        command_history[history_count] = strdup(line);
        history_count++;
    } else {
        /* Remove oldest entry */
        free(command_history[0]);
        memmove(command_history, command_history + 1, (MAX_HISTORY - 1) * sizeof(char *));
        command_history[MAX_HISTORY - 1] = strdup(line);
    }
}

/**
 * Expand environment variables in string. The caller frees the result.
 */
char *expand_variables(char *str) {
    size_t size = strlen(str) + 1, used = 0;
    char *result = malloc(size);
    char *ptr = str;

    if (!result) return NULL;

    while (*ptr) {
        char var_name[256];
        const char *piece = ptr;
        size_t length = 1;

        if (*ptr == '$' && (isalnum((unsigned char)ptr[1]) || ptr[1] == '_')) {
            int i = 0;

            ptr++; /* Skip $ */
            while ((isalnum((unsigned char)*ptr) || *ptr == '_') && i < 255) {
                var_name[i++] = *ptr++;
            }
            var_name[i] = '\0';

            piece = getenv(var_name);
            length = piece ? strlen(piece) : 0;
        } else {
            ptr++;
        }

        /* Grow the result when the value is longer than the line was */
        if (used + length + 1 > size) {
            size = (used + length + 1) * 2;
            char *bigger = realloc(result, size);
            if (!bigger) {
                free(result);
                return NULL;
            }
            result = bigger;
        }
        if (length) memcpy(result + used, piece, length);
        used += length;
    }
    result[used] = '\0';

    return result;
}

/**
 * Expand wildcards in arguments
 */
char **expand_wildcards(char **args) {
    static char *expanded_args[MAX_ARGS];
    int expanded_count = 0;
    int i = 0;

    while (args[i] && expanded_count < MAX_ARGS - 1) {
        if (strchr(args[i], '*') || strchr(args[i], '?')) {
            glob_t glob_result;
            int ret = glob(args[i], GLOB_TILDE, NULL, &glob_result);

            if (ret == 0) {
                /* Add all matches */
                for (size_t j = 0; j < glob_result.gl_pathc && expanded_count < MAX_ARGS - 1; j++) {
                    expanded_args[expanded_count++] = strdup(glob_result.gl_pathv[j]);
                }
                globfree(&glob_result);
            } else {
                /* No matches, keep original */
                expanded_args[expanded_count++] = strdup(args[i]);
            }
        } else {
            expanded_args[expanded_count++] = strdup(args[i]);
        }
        i++;
    }

    expanded_args[expanded_count] = NULL;
    return expanded_args;
}

/**
 * Parse command line into arguments
 */
char **parse_line(char *line) {
    static char *args[MAX_ARGS];
    char *token;
    int argc = 0;
    char *line_copy;

    /* Expand variables first: this is also the copy to work with */
    line_copy = expand_variables(line);
    if (!line_copy) {
        args[0] = NULL;
        return args;
    }

    /* Tokenize the line */
    token = strtok(line_copy, " \t\n");
    while (token && argc < MAX_ARGS - 1) {
        args[argc++] = strdup(token);
        token = strtok(NULL, " \t\n");
    }
    args[argc] = NULL;

    free(line_copy);
    return args;
}

/**
 * Find command in search paths
 */
char *find_command(char *cmd) {
    static char full_path[512];

    /* A command with a slash is already a path */
    if (strchr(cmd, '/')) {
        return access(cmd, X_OK) == 0 ? cmd : NULL;
    }

    for (int i = 0; i < num_paths; i++) {
        snprintf(full_path, sizeof(full_path), "%s/%s", search_paths[i], cmd);
        if (access(full_path, X_OK) == 0) {
            return full_path;
        }
    }

    return NULL;
}

/**
 * Handle output redirection. Returns 0 when it was written wrong.
 */
int handle_redirection(char **args, int *redirect_fd) {
    int i = 0;
    *redirect_fd = -1;

    while (args[i]) {
        if (strcmp(args[i], ">") == 0) {
            if (i == 0 || !args[i + 1] || args[i + 2]) {
                print_error();
                return 0;
            }

            /* Open output file */
            *redirect_fd = open(args[i + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (*redirect_fd == -1) {
                print_error();
                return 0;
            }

            /* Remove redirection from args */
            args[i] = NULL;
            break;
        }
        i++;
    }
    return 1;
}

/**
 * Check if command is built-in
 */
int is_builtin(char *cmd) {
    for (int i = 0; builtins[i].name; i++) {
        if (strcmp(cmd, builtins[i].name) == 0) {
            return 1;
        }
    }
    return 0;
}

/**
 * Execute built-in command
 */
int execute_builtin(char **args) {
    for (int i = 0; builtins[i].name; i++) {
        if (strcmp(args[0], builtins[i].name) == 0) {
            return builtins[i].func(args);
        }
    }
    return 0;
}

/**
 * Handle pipe execution
 */
void handle_pipes(char **args) {
    char **pipe_commands[MAX_ARGS];
    int pipe_count = 0;
    int start = 0;

    /* Split commands by pipes */
    for (int i = 0; args[i]; i++) {
        if (strcmp(args[i], "|") == 0) {
            args[i] = NULL;
            pipe_commands[pipe_count] = &args[start];
            pipe_count++;
            start = i + 1;
        }
    }
    pipe_commands[pipe_count] = &args[start];
    pipe_count++;

    /* Every side of a pipe needs a command */
    for (int i = 0; i < pipe_count; i++) {
        if (!pipe_commands[i][0]) {
            print_error();
            return;
        }
    }

    /* Create pipes */
    int pipes[pipe_count - 1][2];
    for (int i = 0; i < pipe_count - 1; i++) {
        if (pipe(pipes[i]) == -1) {
            print_error();
            return;
        }
    }

    /* Execute commands */
    pid_t pids[pipe_count];
    for (int i = 0; i < pipe_count; i++) {
        pids[i] = 0;
        fflush(stdout);

        pid_t pid = fork();
        if (pid == 0) {
            /* Set up pipe connections */
            if (i > 0) {
                dup2(pipes[i-1][0], STDIN_FILENO);
            }
            if (i < pipe_count - 1) {
                dup2(pipes[i][1], STDOUT_FILENO);
            }

            /* Close all pipe file descriptors */
            for (int j = 0; j < pipe_count - 1; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            pid_t child = start_command(pipe_commands[i]);
            if (child > 0) waitpid(child, NULL, 0);
            fflush(stdout);
            _exit(0);
        } else if (pid > 0) {
            pids[i] = pid;
        } else {
            print_error();
        }
    }

    /* Close all pipe file descriptors in parent */
    for (int i = 0; i < pipe_count - 1; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }

    /* Wait for all processes */
    for (int i = 0; i < pipe_count; i++) {
        if (pids[i] > 0) {
            int status;
            waitpid(pids[i], &status, 0);
        }
    }
}

/**
 * Replace the first word when it is an alias. What follows it stays.
 */
char **expand_alias(char **args) {
    static char *full[MAX_ARGS];
    char *value = get_alias(args[0]);
    int count = 0;

    if (!value) return args;

    char *copy = strdup(value);
    for (char *word = strtok(copy, " \t"); word && count < MAX_ARGS - 1; word = strtok(NULL, " \t")) {
        full[count++] = strdup(word);
    }
    free(copy);
    for (int i = 1; args[i] && count < MAX_ARGS - 1; i++) {
        full[count++] = args[i];
    }
    full[count] = NULL;
    return full;
}

/**
 * Start one command: wildcards, redirection, then built-in or program.
 * Returns the process to wait for, or 0 when there is none.
 */
pid_t start_command(char **args) {
    int redirect_fd;

    args = expand_wildcards(expand_alias(args));
    if (!args[0]) return 0;
    if (!handle_redirection(args, &redirect_fd)) return 0;

    if (is_builtin(args[0])) {
        int saved = -1;

        /* A built-in runs in the shell itself: lend it the file, then take the screen back */
        fflush(stdout);
        if (redirect_fd != -1) {
            saved = dup(STDOUT_FILENO);
            dup2(redirect_fd, STDOUT_FILENO);
            close(redirect_fd);
        }
        execute_builtin(args);
        fflush(stdout);
        if (saved != -1) {
            dup2(saved, STDOUT_FILENO);
            close(saved);
        }
        return 0;
    }

    char *cmd_path = find_command(args[0]);
    if (!cmd_path) {
        print_error();
        if (redirect_fd != -1) close(redirect_fd);
        return 0;
    }

    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        /* Child process */
        if (redirect_fd != -1) {
            dup2(redirect_fd, STDOUT_FILENO);
            dup2(redirect_fd, STDERR_FILENO);
            close(redirect_fd);
        }
        signal(SIGINT, SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        execv(cmd_path, args);
        print_error();
        _exit(1);
    }

    if (redirect_fd != -1) close(redirect_fd);
    if (pid < 0) {
        print_error();
        return 0;
    }
    return pid;
}

/**
 * Execute one command line and wait for it
 */
int execute_command(char **args) {
    if (!args[0]) return 1;

    /* Check for pipes first */
    for (int i = 0; args[i]; i++) {
        if (strcmp(args[i], "|") == 0) {
            handle_pipes(args);
            return 1;
        }
    }

    pid_t pid = start_command(args);
    if (pid > 0) {
        int status;
        waitpid(pid, &status, 0);
    }

    return 1;
}

/**
 * Execute parallel commands separated by &
 */
void execute_parallel_commands(char *line) {
    char *commands[MAX_ARGS];
    int cmd_count = 0;
    pid_t pids[MAX_ARGS];

    /* Split by & */
    char *token = strtok(line, "&");
    while (token && cmd_count < MAX_ARGS - 1) {
        /* Trim whitespace */
        while (*token == ' ' || *token == '\t') token++;
        if (*token) {
            commands[cmd_count++] = token;
        }
        token = strtok(NULL, "&");
    }

    /* Execute all commands in parallel */
    for (int i = 0; i < cmd_count; i++) {
        char **args = parse_line(commands[i]);

        pids[i] = args[0] ? start_command(args) : 0;
    }

    /* Wait for all processes */
    for (int i = 0; i < cmd_count; i++) {
        if (pids[i] > 0) {
            int status;
            waitpid(pids[i], &status, 0);
        }
    }
}

/* Built-in command implementations */

int wish_exit(char **args) {
    if (args[1]) {
        print_error();
        return 1;
    }
    exit(0);
}

int wish_cd(char **args) {
    if (!args[1] || args[2]) {
        print_error();
        return 1;
    }

    if (chdir(args[1]) != 0) {
        print_error();
        return 1;
    }

    return 1;
}

int wish_path(char **args) {
    /* Clear existing paths */
    for (int i = 0; i < num_paths; i++) {
        free(search_paths[i]);
    }
    num_paths = 0;

    /* Add new paths */
    for (int i = 1; args[i] && num_paths < MAX_PATH_DIRS; i++) {
        search_paths[num_paths++] = strdup(args[i]);
    }

    return 1;
}

int wish_history(char **args) {
    (void)args;  /* Suppress unused parameter warning */
    printf("\n" CYAN "Command History:\n" RESET);
    for (int i = 0; i < history_count; i++) {
        printf("%3d: %s\n", i + 1, command_history[i]);
    }
    if (history_count == 0) {
        printf("No commands in history yet\n");
    }
    printf("\n");
    return 1;
}

int wish_alias(char **args) {
    if (!args[1]) {
        /* Print all aliases */
        print_aliases();
        return 1;
    }

    if (!args[2]) {
        /* Print specific alias */
        char *value = get_alias(args[1]);
        if (value) {
            printf("%s=%s\n", args[1], value);
        }
        return 1;
    }

    /* Set alias: everything after the name belongs to it */
    char value[MAX_CMD_LEN] = "";
    for (int i = 2; args[i]; i++) {
        size_t used = strlen(value);
        snprintf(value + used, sizeof(value) - used, "%s%s", i > 2 ? " " : "", args[i]);
    }
    add_alias(args[1], value);
    return 1;
}

int wish_echo(char **args) {
    for (int i = 1; args[i]; i++) {
        printf("%s", args[i]);
        if (args[i + 1]) printf(" ");
    }
    printf("\n");
    return 1;
}

int wish_pwd(char **args) {
    (void)args;  /* Suppress unused parameter warning */
    char *cwd = getcwd(NULL, 0);
    if (cwd) {
        printf("%s\n", cwd);
        free(cwd);
    } else {
        print_error();
    }
    return 1;
}

int wish_help(char **args) {
    (void)args;  /* Suppress unused parameter warning */

    printf("\n" YELLOW "Available Commands:\n" RESET);
    printf("===================\n\n");

    printf(GREEN "Built-in commands:\n" RESET);
    printf("  exit       - quit the shell\n");
    printf("  cd <dir>   - change directory\n");
    printf("  pwd        - print current directory\n");
    printf("  path       - set command search path\n");
    printf("  history    - show command history\n");
    printf("  alias      - create command shortcuts\n");
    printf("  echo       - print text\n");
    printf("  help       - show this help\n\n");

    printf(CYAN "Special features:\n" RESET);
    printf("  cmd > file    - redirect output to file\n");
    printf("  cmd1 | cmd2   - pipe commands together\n");
    printf("  cmd1 & cmd2   - run commands in parallel\n");
    printf("  $VAR          - use environment variables\n");
    printf("  *.txt         - use wildcards\n\n");

    return 1;
}

/* Alias management functions */

void add_alias(char *name, char *value) {
    /* Check if alias already exists */
    for (int i = 0; i < alias_count; i++) {
        if (strcmp(aliases[i].name, name) == 0) {
            free(aliases[i].value);
            aliases[i].value = strdup(value);
            return;
        }
    }

    /* Add new alias */
    if (alias_count < MAX_ALIASES) {
        aliases[alias_count].name = strdup(name);
        aliases[alias_count].value = strdup(value);
        alias_count++;
    }
}

char *get_alias(char *name) {
    for (int i = 0; i < alias_count; i++) {
        if (strcmp(aliases[i].name, name) == 0) {
            return aliases[i].value;
        }
    }
    return NULL;
}

void print_aliases(void) {
    for (int i = 0; i < alias_count; i++) {
        printf("%s=%s\n", aliases[i].name, aliases[i].value);
    }
}

/**
 * Main shell loop
 */
int main(int argc, char *argv[]) {
    char *line;

    /* Check arguments */
    if (argc > 2) {
        print_error();
        exit(1);
    }

    /* Set up batch mode if file provided */
    if (argc == 2) {
        batch_mode = 1;
        batch_file = fopen(argv[1], "r");
        if (!batch_file) {
            print_error();
            exit(1);
        }
    }

    /* Initialize shell */
    init_shell();

    /* Main shell loop */
    while ((line = read_line())) {
        /* Skip empty lines */
        if (!*line) {
            free(line);
            continue;
        }

        /* Check for parallel commands */
        if (strchr(line, '&')) {
            execute_parallel_commands(line);
        } else {
            char **args = parse_line(line);
            execute_command(args);
        }

        free(line);
    }

    /* Clean exit */
    exit(0);
}