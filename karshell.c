/***************************************************
 * 
 * @file karshell.c
 * 
 * @author Kar993
 * 
 * @date Friday, 11 December 2026
 * 
 * @brief Kar993 Shell
 * 
 ****************************************************/
#include<stdio.h>
#include<stdlib.h>
#include<string.h>
#include<unistd.h>
#include<sys/wait.h>
#include<sys/types.h>

/*
Function declarations for builtin shell commands
*/
int karshell_cd(char **args);
int karshell_help(char **args);
int karshell_exit(char **args);

/*
List of builtin commands, followed by their correpsonding functions
*/
char *builtin_str[] = {
    "cd",
    "help",
    "exit"
};

int (*builtin_func[]) (char **) = {
    &karshell_cd,
    &karshell_help,
    &karshell_exit
};

int karshell_num_builtins() {
    return sizeof(builtin_str) / sizeof(char *);
}

/*
Builtin function implementations
*/

/**
 * @brief Builtin command: change directory
 * @param args List of args. args[0] is "cd". args[1] is the directory.
 * @return always returns 1, to continue executing.
 */
int karshell_cd(char **args){
    // printf("%s\n", *args);
    if (args[1] == NULL)
    {
        fprintf(stderr, "karshell: expected argument to \"cd\"\n");
    }
    else
    {
        if (chdir(args[1]) != 0)
        {
            perror("karshell");
        }
    }
    return 1;
}

/**
 * @brief Builtin command: print help.
 * @param args List of args.
 * @return always returns 1, to continue executing
 */
int karshell_help(char **args){
    int i;
    printf("Kar99's Shell\n");
    printf("Type program names and arguments, and hit enter.\n");
    printf("The following are builtin:\n");

    for(i = 0; i < karshell_num_builtins(); i++){
        printf(" %s\n", builtin_str[i]);
    }

    printf("Use the man command for information on other programs\n");
    return 1;
}

/**
 * @brief Builtin command: exit.
 * @param args List of args.
 * @return Always return 0, to terminate execution.
 */
int karshell_exit(char **args){
    return 0;
}

/**
 * @brief Launch a program and wait for it to terminate.
 * @param args Null terminated list of arguments (including program)
 * @return Always returns 1, to continue execution.
 */
int karshell_launch(char **args){
    pid_t pid;
    int status;

    pid = fork();
    if(pid == 0){
        // Child process
        if(execvp(args[0], args) == -1){
            perror("karshell");
        }
        exit(EXIT_FAILURE);
    }
    else if(pid < 0){
        // Error forking
        perror("karshell");
    }
    else{
        do{
            waitpid(pid, &status, WUNTRACED);
        }while(!WIFEXITED(status) && !WIFSIGNALED(status));        
    }
    return 1;
}

/**
 * @brief Execute shell builtin or launch program.
 * @param args Null terminated list of arguments.
 * @return 1 if the shell should continue running, 0 if it should terminate
 */
int karshell_execute(char **args){
    int i;
    
    if(args[0] == NULL){
        // an empty command was entered.
        return 1;
    }

    for(i = 0; i < karshell_num_builtins(); i++){
        if(strcmp(args[0], builtin_str[i]) == 0){
            return (*builtin_func[i])(args);
        }
    }
    return karshell_launch(args);
}

/**
 * @brief Read a line of input from stdin.
 * @return The line from stdin.
 */
char *karshell_read_line(void){
#define KARSHELL_RL_BUFSIZE 1024
    int bufsize = KARSHELL_RL_BUFSIZE;
    int position = 0;
    char *buffer = malloc(sizeof(char) * bufsize);
    int c;
    
    if(!buffer){
        fprintf(stderr, "karshell: allocation error\n");
        exit(EXIT_FAILURE);
    }
    while(1){
        // read a character
        c = getchar();
        
        if(c == EOF){
            exit(EXIT_FAILURE);
        }
        else if(c == '\n'){
            buffer[position] = '\0';
            return buffer;
        }
        else{
            buffer[position] = c;
        }
        position++;

        // If we have exceeded the buffer, reallocate.
        if(position >= bufsize){
            bufsize += KARSHELL_RL_BUFSIZE;
            buffer = realloc(buffer, bufsize);
            if(!buffer){
                fprintf(stderr, "karshell: allocation error\n");
                exit(EXIT_FAILURE);
            }
        }
    }
}

#define KARSHELL_TOKEN_BUFSIZE 64
#define KARSHELL_TOKEN_DELIM " \t\r\n\a"
#define QUOTES "\"\'"
/**
 * @brief Split a line into tokens
 * @param line The line.
 * @return Null terminated array of tokens.
 */
char **karshell_split_line(char *line){
    int bufsize = KARSHELL_TOKEN_BUFSIZE, position = 0;
    char **tokens = malloc(sizeof(char *) * bufsize);
    char *token, **tokens_backup;

    if(!tokens){
        fprintf(stderr, "karshell: allocation error\n");
        exit(EXIT_FAILURE);
    }

    // handling quotes attempt
    if(line == NULL){
        free(tokens);
        return NULL;
    }

    char *next = line;
    
    //skipping the leading delimiters
    while(*next && strchr(KARSHELL_TOKEN_DELIM, *next)){
        next++;
    }

    if(*next == '\0'){
        free(tokens);
        return NULL;
    }

    token = next;
    while(*next != '\0'){
        char quotes = '\0';
        if(strchr(KARSHELL_TOKEN_DELIM, *next)){
            *next = '\0';
            tokens[position] = token;
            position++;
            next++;
            while(*next && strchr(KARSHELL_TOKEN_DELIM, *next)){
                next++;
            }
            token = next;
        }
        else if(strchr(QUOTES, *next)){
            quotes = *next;
            *next = '\0';
            next++;
            token = next;

            while(*next != '\0' && *next != quotes){
                next++;
                if(*next == '\0'){
                    free(tokens); // unmatched quotes, clear the tokens and return null
                    return NULL;
                }
                if(*next == quotes){
                    *next = '\0';
                    tokens[position] = token;
                    position++;
                    next++;
                    while(*next && strchr(KARSHELL_TOKEN_DELIM, *next)){
                        next++;
                    }
                    token = next;
                    break;
                }
            }
            
        }
        else{
            next++;
        }

        if(position >= bufsize){
            bufsize += KARSHELL_TOKEN_BUFSIZE;
            tokens_backup = tokens;
            tokens = realloc(tokens, bufsize * sizeof(char *));
            if(!tokens){
                free(tokens_backup);
                fprintf(stderr, "karshell: allocation error\n");
                exit(EXIT_FAILURE);
            }
        }
    }
    
    if(*next == '\0' && *token != '\0'){
        tokens[position++] = token;
    }
    if(position >= bufsize){
        bufsize += KARSHELL_TOKEN_BUFSIZE;
        tokens_backup = tokens;
        tokens = realloc(tokens, bufsize * sizeof(char *));
        if(!tokens){
            free(tokens_backup);
            fprintf(stderr, "karshell: allocation error\n");
            exit(EXIT_FAILURE);
        }
    }
    tokens[position] = NULL;
    return tokens;
}

/**
 * @brief Loop getting input and executing it.
 */
void karshell_loop(void){
    char *line;
    char **args;
    int status = 1;

    do{
        printf("> ");
        line = karshell_read_line();
        args = karshell_split_line(line);
        // for(int i = 0; args[i] != NULL; i++){
        //     printf("args[%d] = [%s]\n", i, args[i]);
        // }
        if(args != NULL){
            status = karshell_execute(args);
        }

        free(line);
        free(args);
    }while(status);
}

/**
 * @brief Main entry point
 * @param argc Argument count
 * @param argv Argument vector
 * @return status code
 */
int main(int argc, char  **argv)
{
    // Load config files, if any.

    // Run command loop.
    karshell_loop();

    // perform any shutdown/cleanup
    return EXIT_SUCCESS;
}
