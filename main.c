#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

/* Tunables */
#define LSH_RL_BUFSIZE 1024
#define LSH_TOK_BUFSIZE 64
#define LSH_TOK_DELIM " \t\r\n\a"

/* Function declarations */
static void lsh_loop(void);
static char *lsh_read_line(void);
static char **lsh_split_line(char *line);
static int lsh_launch(char **args);
static int lsh_execute(char **args);

/* Builtins */
static int lsh_cd(char **args);
static int lsh_help(char **args);
static int lsh_exit(char **args);

static char *builtin_str[] = {
    "cd",
    "help",
    "exit"
};

static int (*builtin_func[])(char **) = {
    &lsh_cd,
    &lsh_help,
    &lsh_exit
};

static int lsh_num_builtins(void) {
    return (int)(sizeof(builtin_str) / sizeof(builtin_str[0]));
}

int main(void) {
    lsh_loop();
    return 0;
}

/* Main loop: prompt -> read -> split -> execute -> cleanup */
static void lsh_loop(void) {
    char *line = NULL;
    char **args = NULL;
    int status = 1;

    do {
        /* Prompt */
        printf("lsh> ");
        fflush(stdout);

        /* Read */
        line = lsh_read_line();
        if (line == NULL) {
            /* EOF or allocation failure: exit shell gracefully */
            putchar('\n');
            break;
        }

        /* Split */
        args = lsh_split_line(line);

        /* Execute */
        status = lsh_execute(args);

        /* Cleanup */
        free(line);
        free(args);

    } while (status);
}

/* Read a line from stdin into a dynamically allocated buffer */
static char *lsh_read_line(void) {
    int bufsize = LSH_RL_BUFSIZE;
    int position = 0;
    char *buffer = (char *)malloc((size_t)bufsize);
    int c;

    if (!buffer) {
        fprintf(stderr, "lsh: allocation error\n");
        return NULL;
    }

    while (1) {
        c = getchar();

        if (c == EOF) {
            /* If no chars read, return NULL so loop can exit */
            if (position == 0) {
                free(buffer);
                return NULL;
            }
            buffer[position] = '\0';
            return buffer;
        }

        if (c == '\n') {
            buffer[position] = '\0';
            return buffer;
        }

        buffer[position++] = (char)c;

        /* Resize if needed */
        if (position >= bufsize) {
            bufsize += LSH_RL_BUFSIZE;
            char *newbuf = (char *)realloc(buffer, (size_t)bufsize);
            if (!newbuf) {
                free(buffer);
                fprintf(stderr, "lsh: allocation error\n");
                return NULL;
            }
            buffer = newbuf;
        }
    }
}

/* Split a line into tokens by whitespace. No quotes/escaping supported. */
static char **lsh_split_line(char *line) {
    int bufsize = LSH_TOK_BUFSIZE;
    int position = 0;
    char **tokens = (char **)malloc((size_t)bufsize * sizeof(char *));
    char *token;

    if (!tokens) {
        fprintf(stderr, "lsh: allocation error\n");
        return NULL;
    }

    token = strtok(line, LSH_TOK_DELIM);
    while (token != NULL) {
        tokens[position++] = token;

        if (position >= bufsize) {
            bufsize += LSH_TOK_BUFSIZE;
            char **newtokens = (char **)realloc(tokens, (size_t)bufsize * sizeof(char *));
            if (!newtokens) {
                free(tokens);
                fprintf(stderr, "lsh: allocation error\n");
                return NULL;
            }
            tokens = newtokens;
        }

        token = strtok(NULL, LSH_TOK_DELIM);
    }

    tokens[position] = NULL; /* execvp expects NULL-terminated argv */
    return tokens;
}

/* Launch external programs: fork + execvp, parent waits */
static int lsh_launch(char **args) {
    pid_t pid;
    int status;

    pid = fork();
    if (pid == 0) {
        /* Child process */
        if (execvp(args[0], args) == -1) {
            perror("lsh");
        }
        /* Only reached if execvp fails */
        exit(EXIT_FAILURE);
    } else if (pid < 0) {
        /* Error forking */
        perror("lsh");
    } else {
        /* Parent process: wait until child finishes */
        do {
            if (waitpid(pid, &status, WUNTRACED) == -1) {
                perror("lsh");
                break;
            }
        } while (!WIFEXITED(status) && !WIFSIGNALED(status));
    }

    return 1; /* Continue shell loop */
}

/* Decide whether to run builtin or external command */
static int lsh_execute(char **args) {
    if (args == NULL || args[0] == NULL) {
        /* Empty command */
        return 1;
    }

    /* Builtins */
    for (int i = 0; i < lsh_num_builtins(); i++) {
        if (strcmp(args[0], builtin_str[i]) == 0) {
            return (*builtin_func[i])(args);
        }
    }

    /* External */
    return lsh_launch(args);
}

/* builtin: cd */
static int lsh_cd(char **args) {
    if (args[1] == NULL) {
        fprintf(stderr, "lsh: expected argument to \"cd\"\n");
    } else {
        if (chdir(args[1]) != 0) {
            perror("lsh");
        }
    }
    return 1;
}

/* builtin: help */
static int lsh_help(char **args) {
    (void)args; /* unused */
    printf("Simple Shell (lsh)\n");
    printf("Built-in commands:\n");
    for (int i = 0; i < lsh_num_builtins(); i++) {
        printf("  %s\n", builtin_str[i]);
    }
    printf("Use the man command for information on other programs.\n");
    return 1;
}

/* builtin: exit */
static int lsh_exit(char **args) {
    (void)args; /* unused */
    return 0; /* returning 0 ends the loop */
}