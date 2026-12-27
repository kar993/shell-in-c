/**********************************************************************************************
 * @author Kar993
 * 
 * @date Sunday, 13 December 2026
 * 
 * @brief A version 2 of karshell, with upgraded lexical capability.
 * 
 * @details In this version of karshell, I aim to upgrade the reading and "understanding" the input part of this shell, instead of brute forcing the line splitting naively.
 * 
 * @file karshell-v2.c
 * 
 * @copyright kar993
 * 
 *********************************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#include <string.h>
#include <ctype.h>

#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <limits.h>

#include <readline/readline.h>
#include <readline/history.h>

#define KARSHELL_TOKENS_BUFSIZE 64
#define KARSHELL_BUFFER_sIZE 1024

#define KARSHELL_DELIMITERS " \t\r\n\a"

/* ********************************************* */
/* ****** DATA STRUCTURES FOR TOKENIZER ******** */
/* ********************************************* */
/**
 * @typedef enum TokenType
 * @brief defining the enum for storing different types of tokens
 */
typedef enum{
    TOK_WORD,           // command, quoted text, argument, or filename
    TOK_PIPE,           // |
    TOK_REDIR_IN,       // <
    TOK_REDIR_OUT,      // >
    TOK_REDIR_APPEND,   // >>
    TOK_EOF
}TokenType;
/**
 * @typedef struct Token
 * @brief defining the struct of token
 */
typedef struct{
    TokenType type;
    char *value;        // NULL for operators/EOF; heap string for TOK_WORD
}Token;
/**
 * @typedef enum lexer state
 * @brief defining the states for lexer context, single quotes, double quotes, or no quotes
 */
typedef enum{
    STATE_NORMAL,
    STATE_SINGLE_QUOTES,
    STATE_DOUBLE_QUOTES
}LexerState;

/* ********************************************/
/* ****** DATA STRUCTURES FOR PARSER ******** */
/* ********************************************/
/**
 * @typedef command structure struct.
 * @brief defining the command structure for the parser to produce
 */
typedef struct{
    char **argv;
    size_t argc;

    char *input_file;
    char *output_file;
    bool append_output;
}Command;
/**
 * @typedef pipeline struct
 * @brief defining a pipeline that the parser can pass on, to execute multiple commands
 */
typedef struct{
    Command *commands;
    size_t command_count;
}Pipeline;

/* *******************************************/
/* *************** FUNCTIONS *****************/
/* *******************************************/
/**
 * @brief read input function
 * @param none
 * @return pointer to the first character of the input string
 */
char *karshell_read_input(void){
    char cwd[PATH_MAX];

    if(getcwd(cwd, sizeof(cwd)) == NULL){
        perror("karshell: getcwd");
        return NULL;
    }

    // prompt
    char prompt[PATH_MAX + 4];
    snprintf(prompt, sizeof(prompt), "%s$> ", cwd);

    // read input from user
    char *input = readline(prompt);

    // add to history if the input is not empty
    if(input && *input){
        add_history(input);
    }

    return input;
}

/**
 * @brief helper function to appends a token
 * @return int value, success or failure
 * @param token_list Token
 * @param count size_t
 * @param capacity size_t
 * @param type TokenType
 * @param value const char*
 */
int karshell_add_token(Token **token_list, size_t *count, size_t *capacity, TokenType type, const char *value){
    if(*count >= *capacity){
        size_t new_capacity = *capacity * KARSHELL_TOKENS_BUFSIZE;

        Token *temp = realloc(*token_list, new_capacity * sizeof(** token_list));
        if(!temp){
            return -1;
        }
        *token_list = temp;
        *capacity = new_capacity;
    }

    Token token;
    token.type = type;
    token.value = NULL;

    if(value != NULL){
        size_t len = strlen(value);
        token.value = malloc(len + 1);

        if(!token.value){
            return -1;
        }
        memcpy(token.value, value, len + 1);
    }

    (*token_list)[(*count)++] = token;
    return 0;
}
/**
 * @brief adds a character to the current word buffer
 * @return integer value, success or failure
 * @param buffer char** character buffer
 * @param length size_t
 * @param capacity size_t capacity of the character buffer
 * @param chara character
 */
static int karshell_append_char(char **buffer, size_t *length, size_t *capacity, char chara){
    if(*length + 1 >= *capacity){
        size_t new_capacity = *capacity * 2;
        char *temp = realloc(*buffer, new_capacity);

        if(!temp){
            return -1;
        }

        *buffer = temp;
        *capacity = new_capacity;
    }
    (*buffer)[(*length)++] = chara;
    return 0;
}
/**
 * @brief tokenizes the user input meaningfully
 * @return list of tokens of the struct Token type
 * @param input, points to the first character of the input string
 */
Token *karshell_tokenize_input(char *input){
    size_t token_capacity = KARSHELL_TOKENS_BUFSIZE;
    size_t token_count = 0;

    size_t word_capacity = 64;
    size_t word_length = 0;

    Token *token_list = malloc(token_capacity * sizeof(* token_list));
    char *current_word = malloc(word_capacity);

    if(!token_list || !current_word){
        fprintf(stderr, "karshell: allocation error\n");
        free(token_list);
        free(current_word);
        return NULL;
    }

    char *iter = input;
    
    LexerState l_state = STATE_NORMAL;
    bool in_word = false;

    while(iter && *iter){
        if(l_state == STATE_NORMAL){
            // whitespace
            if(isspace((unsigned char)*iter)){
                if(in_word){
                    current_word[word_length] = '\0';

                    if(karshell_add_token(&token_list, &token_count, &token_capacity, TOK_WORD, current_word) == -1){
                        goto allocation_error;
                    }
                    word_length = 0;
                    in_word = false;
                }
                iter++;
            }
            // single quotes
            else if(*iter == '\''){
                l_state = STATE_SINGLE_QUOTES;
                in_word = true;
                iter++;
            }
            // double quotes
            else if(*iter == '\"'){
                l_state = STATE_DOUBLE_QUOTES;
                in_word = true;
                iter++;
            }
            // operators
            else if(*iter == '|' || *iter == '<' || *iter == '>'){
                // finish the current word
                if(in_word){
                    current_word[word_length] = '\0';

                    if(karshell_add_token(&token_list, &token_count, &token_capacity, TOK_WORD, current_word) == -1){
                        goto allocation_error;
                    }
                    word_length = 0;
                    in_word = false;
                }
                TokenType op_type;
                if(*iter == '|'){
                    op_type = TOK_PIPE;
                }
                else if(*iter == '<'){
                    op_type = TOK_REDIR_IN;
                }
                else if(*(iter + 1) == '>'){
                    op_type = TOK_REDIR_APPEND;
                    iter++;
                }
                else{
                    op_type = TOK_REDIR_OUT;
                }
                
                if(karshell_add_token(&token_list, &token_count, &token_capacity, op_type, NULL) == -1){
                    goto allocation_error;
                }
                iter++;
            }
            // ordinary character
            else{
                in_word = true;
                
                if(karshell_append_char(&current_word, &word_length, &word_capacity, *iter) == -1){
                    goto allocation_error;
                }
                iter++;
            }
        }

        // inside single quotes
        else if(l_state == STATE_SINGLE_QUOTES){
            if(*iter == '\''){
                // second single quote of the pair has been encountered, come out of quotes
                l_state = STATE_NORMAL;
                iter++;
            }
            else{
                if(karshell_append_char(&current_word, &word_length, &word_capacity, *iter) == -1){
                    goto allocation_error;
                }
                iter++;
            }
        }

        // inside double quotes
        else if(l_state == STATE_DOUBLE_QUOTES){
            if(*iter == '\"'){
                // second double quotes of the pair has been encountered, come out of the quotes
                l_state = STATE_NORMAL;
                iter++;
            }
            else{
                if(karshell_append_char(&current_word, &word_length, &word_capacity, *iter) == -1){
                    goto allocation_error;
                }
                iter++;
            }
        }
    }

    // detect unterminated quotes
    if(l_state != STATE_NORMAL){
        fprintf(stderr, "karshell: syntax error: unterminated quotes\n");
        goto syntax_error;
    }

    // emit the final word if exists
    if(in_word){
        current_word[word_length] = '\0';

        if(karshell_add_token(&token_list, &token_count, &token_capacity, TOK_WORD, current_word) == -1){
            goto allocation_error;
        }
    }

    // end of input marker
    if(karshell_add_token(&token_list, &token_count, &token_capacity, TOK_EOF, NULL) == -1){
        goto allocation_error;
    }

    free(current_word);
    return token_list;

    allocation_error:
        fprintf(stderr, "karshell: allocation error\n");
    
    syntax_error:
        for(size_t j = 0; j < token_count; j++){
            free(token_list[j].value);
        }
        free(token_list);
        free(current_word);
        return NULL;

}

/**
 * @brief appends an argument into the command
 * @return integer value, success or failure
 * @param cmd Command
 * @param value char
 */
static int add_argument(Command *cmd, char *value){
    char **temp = realloc(cmd->argv, (cmd->argc + 2) * sizeof(*cmd->argv));

    if(!temp){
        return -1;
    }

    cmd->argv = temp;
    cmd->argv[cmd->argc] = value;
    cmd->argc++;

    cmd->argv[cmd->argc] = NULL;
    return 0; 
}
/**
 * @brief parsing the command
 * @return integer value, success or failure
 * @param token_list Token
 * @param position size_t
 * @param cmd Command
 */
static int parse_command(Token *token_list, size_t *position, Command *cmd){
    memset(cmd, 0, sizeof(*cmd));

    while(token_list[*position].type != TOK_PIPE && token_list[*position].type != TOK_EOF){
        Token current = token_list[*position];

        switch(current.type){
            case TOK_WORD:
                if(add_argument(cmd, current.value) == -1){
                    return -1;
                }

                (*position)++;
                break;
            
            case TOK_REDIR_IN:
                (*position)++;
                if(token_list[*position].type != TOK_WORD){
                    fprintf(stderr, "karshell: expected input filename\n");
                    return -1;
                }

                if(cmd->input_file != NULL){
                    fprintf(stderr, "karshell: duplicate input redirection\n");
                    return -1;
                }

                cmd->input_file = token_list[*position].value;
                (*position)++;

                break;
            
            case TOK_REDIR_OUT:
                (*position)++;
                if(token_list[*position].type != TOK_WORD){
                    fprintf(stderr, "karshell: expected output file name\n");
                    return -1;
                }

                if(cmd->output_file != NULL){
                    fprintf(stderr, "karshell: duplicate output redirection\n");
                    return -1;
                }

                cmd->output_file = token_list[*position].value;
                (*position)++;

                break;

            case TOK_REDIR_APPEND:
                (*position)++;
                if(token_list[*position].type != TOK_WORD){
                    fprintf(stderr, "karshell: expected output filename\n");
                    return -1;
                }

                if(cmd->output_file != NULL){
                    fprintf(stderr, "karshell: duplicate output redirection");
                    return -1;
                }

                cmd->output_file = token_list[*position].value;
                cmd->append_output = true;
                (*position)++;

                break;

            default:
                fprintf(stderr, "karshell: unexpected token\n");
                return -1;
        }
    }
    if(cmd->argc == 0){
        fprintf(stderr, "karshell: expected command\n");
        return -1;
    }

    return 0;
}
/**
 * @brief free command
 * @return none
 * @param cmd Command
 */
static void free_command(Command *cmd){
    free(cmd->argv);
    memset(cmd, 0, sizeof(*cmd));
}
/**
 * @brief free pipeline
 * @return none
 * @param pipeline Pipeline
 */
static void free_pipeline(Pipeline *pipeline){
    for(size_t i = 0; i < pipeline->command_count; i++){
        free_command(&pipeline->commands[i]);
    }

    free(pipeline->commands);

    memset(pipeline, 0, sizeof(*pipeline));
}
/**
 * @brief parsing
 * @return integer value, success or failure
 * @param token_list Token
 * @param pipeline Pipeline
 */
int karhsell_parse(Token *token_list, Pipeline *pipeline){
    size_t position = 0;
    
    memset(pipeline, 0, sizeof(*pipeline));

    // empty input
    if(token_list[position].type == TOK_EOF){
        return 0;
    }

    while(token_list[position].type != TOK_EOF){
        Command cmd = {0};

        // parse one command
        if(parse_command(token_list, &position, &cmd) == -1){
            free_command(&cmd);
            free_pipeline(pipeline);
            return -1;
        }

        // add the parsed command into cmd
        Command *temp = realloc(pipeline->commands, ((pipeline->command_count + 1) * sizeof(*pipeline->commands)));
        if(!temp){
            free_command(&cmd);
            free_pipeline(pipeline);
            return -1;
        }
        pipeline->commands = temp;
        pipeline->commands[pipeline->command_count++] = cmd;

        // if we reach EOF, exit
        if(token_list[position].type == TOK_EOF){
            break;
        }

        // otherwise pipe has been encountered
        if(token_list[position].type == TOK_PIPE){
            position++;

            // a pipe must be followed by a command
            if(token_list[position].type == TOK_EOF || token_list[position].type == TOK_PIPE){
                fprintf(stderr, "karshell: expected command after pipe\n");
                free_pipeline(pipeline);
                return -1;
            }
        }
    }
    return 0;
}

/************************************************************
 *          COMMAND EXECUTION ARTIFACTS                     * 
 ***********************************************************/

/*
Function declarations for builtin shell commands
*/
int karshell_cd(char **args);
int karshell_help(char **args);
int karshell_exit(char **args);

/*
List of builtin commands, followed by their respective functions
*/
char *builtin_str[] = {
    "cd",
    "help",
    "exit"
};

int (*builtin_func[])(char **) = {
    &karshell_cd,
    &karshell_help,
    &karshell_exit
};

int num_builtins(){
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

    for(i = 0; i < num_builtins(); i++){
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
 * @brief Launch a program and wait for it to terminate. This function runs when the commands are not builtin, and uses the terminal of the system itself
 * @param
 * @return
 */
int karshell_launch(Command *cmd){
    pid_t pid;
    int status;
    char **args = cmd->argv;

    pid = fork();
    if(pid == 0){
        // child process
        if(execvp(args[0], args) == -1){
            perror("karshell");
        }
        exit(EXIT_FAILURE);
    }
    else if(pid < 0){
        // error forking
        perror("karhsell");
    }
    else{
        do{
            waitpid(pid, &status, WUNTRACED);
        }while(!WIFEXITED(status) && !WIFSIGNALED(status));
    }
    return 1;
}

/**
 * @brief command execution
 * @param cmd Command
 * @return integer type, success or failure
 */
int karshell_execute(Command *cmd){
    int i;
    char **args = cmd->argv;

    if(args[0] == NULL){
        return 1;
    }

    for(i = 0; i < num_builtins(); i++){
        if(strcmp(args[0], builtin_str[i]) == 0){
            return (*builtin_func[i])(args);
        }
    }
    return karshell_launch(cmd);
}

/**
 * @brief looping function
 * @param none
 * @return none
 */
void karshell_loop(void){
    char *line;
    Token *token_list;
    int status = 1;
    Pipeline pipeline;

    do{
        // reading the user input;
        line = karshell_read_input();

        if(!line){
            break;
        }

        // extracting the command and arguments from the input;
        token_list = karshell_tokenize_input(line);
        // for(size_t i = 0; token_list[i].type != TOK_EOF; i++){
        //     printf("Token type: %d, Value: %s\n", token_list[i].type, token_list[i].value ? token_list[i].value : "(operator)");
        // }
        if(!token_list){
            free(line);
            continue;
        }

        // parsing the commands
        if(token_list && karhsell_parse(token_list, &pipeline) == 0){
            // debug purposes
            // for(size_t i = 0; i < pipeline.command_count; i++){
            //     Command *cmd = &pipeline.commands[i];

            //     printf("Command %zu: %s\n", i, cmd->argv[0]);

            //     for(size_t j = 0; j < cmd->argc; j++){
            //         printf(" argv[%zu] = %s\n", j, cmd->argv[j]);
            //     }

            //     if(cmd->input_file){
            //         printf(" Input file: %s\n", cmd->input_file);
            //     }

            //     if(cmd->output_file){
            //         printf(" Output file: %s\n", cmd->output_file);
            //     }
            // }
            for(size_t i = 0; i < pipeline.command_count; i++){
                Command *cmd = &pipeline.commands[i];
                if(cmd->argc != 0){
                    status = karshell_execute(cmd);
                }
            }

            free_pipeline(&pipeline);
        }

        // free the tokens list
        if(token_list){
            for(size_t k = 0; token_list[k].type != TOK_EOF; k++){
                free(token_list[k].value);
            }
            free(token_list);
        }

        // free the buffer
        free(line);
    }while(status);
}

/**
 * @brief main entry
 * @param argc argument count
 * @param argv argument vector
 * @return returns the status
 */
int main(int argc, char **argv)
{
    // config files, if any

    // loop
    karshell_loop();

    // exit/cleanup if any
    return EXIT_SUCCESS;
}