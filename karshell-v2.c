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
    char *argv;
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
    char *input;

    // read the input from user
    input = readline("> ");

    // add to history if the input is not empty
    if(input && *input){
        add_history(input);
    }

    return input;
}

/**
 * @brief helper function to appends a token
 * @return int value, success or failure
 * @param tokens Token
 * @param count size_t
 * @param capacity size_t
 * @param type TokenType
 * @param value const char*
 */
int karshell_add_token(Token **tokens, size_t *count, size_t *capacity, TokenType type, const char *value){
    if(*count >= *capacity){
        size_t new_capacity = *capacity * KARSHELL_TOKENS_BUFSIZE;

        Token *temp = realloc(*tokens, new_capacity * sizeof(** tokens));
        if(!temp){
            return -1;
        }
        *tokens = temp;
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

    (*tokens)[(*count)++] = token;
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
 * @brief looping function
 * @param none
 * @return none
 */
void karshell_loop(void){
    char *line;
    // char **args;
    Token *token_list;
    int status = 1;

    do{
        // reading the user input;
        line = karshell_read_input();

        // extracting the command and arguments from the input;
        token_list = karshell_tokenize_input(line);
        for(size_t i = 0; token_list[i].type != TOK_EOF; i++){
            printf("Token type: %d, Value: %s\n", token_list[i].type, token_list[i].value ? token_list[i].value : "(operator)");
        }

        // PARSER TO BE CALLED AND IMPLEMENTED.

        // executing the command
        // if(args != NULL){
        //     status = karshell_run_command(args);
        // }

        // free the buffer
        free(line);
        // free(args);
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