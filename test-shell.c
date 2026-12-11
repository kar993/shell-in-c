#include<stdio.h>
#include<string.h>
#include<stdlib.h>
#include<sys/types.h>
#include<unistd.h>
#include<sys/wait.h>

/*
Function declarations for builtin shell commands:
*/
int lsh_cd(char **args);
int lsh_help(char **args);
int lsh_exit(char **args);

/*
List of builtin commands, followed by their respective functions:
*/
char *builtin_str[] = {
    "cd",
    "help",
    "exit"
};

int (*builtin_func[]) (char **) = {
    &lsh_cd,
    &lsh_help,
    &lsh_exit
};

int lsh_num_builtins(){
    return sizeof(builtin_str) / sizeof(char *);
}

/*
Builtin function implementations:
*/
int lsh_cd(char **args){
    if(args[1] == NULL){
        fprintf(stderr, "lsh: expected argument to \"cd\"\n");
    }
    else{
        if(chdir(args[1]) != 0){
            perror("lsh");
        }
    }
    return 1;
}

int lsh_help(char **args){
    int i;
    printf("Kar99's LSH\n");
    printf("Type program names and arguments, and hit enter.\n");
    printf("The following are built in:\n");
    for(i=0; i<lsh_num_builtins(); i++){
        printf(" %s\n", builtin_str[i]);
    }

    printf("Use the man command for information on other programs.\n");
    return 1;
}

int lsh_exit(char **args){
    return 0;
}

// BELOW IS THE EXECUTING THE COMMANDS FUNCTION

/*
How processes start in unix like systems:
1. Init - when a unix computer boots, its kernel is loaded. Once a kernel is started and loaded, it starts only one process, which is init. This process runs for the entire duration for which the computer is on.
2. fork() system call - fork() system call duplicates an existing process. The original process is called parent and the duplicated one is the child. Fork call returns 0 to the child, and it returns to the parent the process ID (PID) of its child.

This is an incomplete solution for when you want to run a new process.

> exec() system call - it replaces the current running program with a new one. A process never returns from an exec call unless there's an error.

So to start a new process first we use fork to duplicate an existing process. Then we use exec to replace the child process with a new process.
*/
int lsh_launch(char **args){
    pid_t pid;
    int status;
    
    pid = fork();
    if(pid == 0){
        // child process
        if(execvp(args[0], args) == -1){
            perror("lsh");
        }
        exit(EXIT_FAILURE);
    }
    else if(pid < 0){
        // error forking
        perror("lsh");
    }
    else{
        // parent process
        do{
            waitpid(pid, &status, WUNTRACED);
        }while (!WIFEXITED(status) && !WIFSIGNALED(status));        
    }
    return 1;
}



int lsh_execute(char **args){
    int i;

    if(args[0] == NULL){
        return 1;
    }
    
    for(i=0; i<lsh_num_builtins(); i++){
        if(strcmp(args[0], builtin_str[i]) == 0){
            return (*builtin_func[i])(args);
        }
    }
    return lsh_launch(args);
}

// BELOW IS THE READING THE INPUT FUNCTION
#define LSH_RL_BUFSIZE 1024
char *lsh_read_line(void){
    int bufsize = LSH_RL_BUFSIZE;
    int position = 0;
    char *buffer = malloc(sizeof(char) * bufsize);
    int c;

    if(!buffer){
        fprintf(stderr, "lsh: allocation error\n");
        exit(EXIT_FAILURE);
    }

    while(1){
        // read a character
        c = getchar();

        // if we hit EOF, replace it with null character and return
        if(c == EOF){
            exit(EXIT_SUCCESS);
        }
        else if(c == '\n'){
            buffer[position] = '\0';
            return buffer;
        }
        else{
            buffer[position] = c;
        }
        position++;

        // if we have exceeded buffer, reallocate.
        if(position >= bufsize){
            bufsize += LSH_RL_BUFSIZE;
            buffer = realloc(buffer, bufsize);
            if(!buffer){
                fprintf(stderr, "lsh: allocation error\n");
                exit(EXIT_FAILURE);
            }
        }
    }
}

// BELOW IS THE PARSING THE INPUT FUNCTION
#define LSH_TOK_BUFSIZE 64
#define LSH_TOK_DELIM " \t\r\n\a"
char **lsh_split_line(char *line){
    int bufsize = LSH_TOK_BUFSIZE, position = 0;
    char **tokens = malloc(bufsize * sizeof(char *));
    char *token;

    if(!tokens){
        fprintf(stderr, "lsh:allocation error\n");
        exit(EXIT_FAILURE);
    }

    token = strtok(line, LSH_TOK_DELIM);
    while (token != NULL)
    {
        tokens[position] = token;
        position++;

        if(position >= bufsize){
            bufsize += LSH_TOK_BUFSIZE;
            tokens = realloc(tokens, bufsize * sizeof(char *));
            if(!tokens){
                fprintf(stderr, "lsh: allocation error\n");
                exit(EXIT_FAILURE);
            }
        }

        token = strtok(NULL, LSH_TOK_DELIM);
    }
    tokens[position] = NULL;
    return tokens;
}

void lsh_loop(void){
    char *line;
    char **args;
    int status;

    do{
        printf("> ");
        line = lsh_read_line(); // reading the command line input "READ"
        args = lsh_split_line(line); // splitting the command line input to extract the arguments given "PARSE"
        status = lsh_execute(args); // executing the command with the given arguments "EXECUTE"

        free(line);
        free(args);
    }while(status);
}

int main(int argc, char **argv){
    // load config files, if any

    // run command loop
    lsh_loop();

    // perform any shutdown/clean-up
    
    return EXIT_SUCCESS;
}