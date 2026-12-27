# Karshell — A Shell built in C

## This is a construction of a shell built from scratch using C, based on the [Stephen Brennan's tutorial on writing a shell in c](https://brennan.io/2015/01/16/write-a-shell-in-c/)

### **Version 1**
- Basic behaviour of the shell is implemented using a naive and brute forced approach to tokenizing the input lines.
- Upgrades will follow as I continue to learn and implement better behaviour.
- Features:
  - Custom implementations:
      - change directory
      - help
      - exit
  - All other standard commands work through a fork and exec loop

#### Future scope:
- Upgrade the tokenization and parsing
- add more custom implementations
- A custom window for this shell

### **Version 2**
- Upgraded the lexer and parser to tokenize and parse the user input better than the brute force approach
- Supports basic single and double quotes in parsing
- Recognises some operators like:
    - `|` — Pipe
    - `<` — Input redirection
    - `>` — Output redirection
    - `>>` — Append
- The custom parser organizes the tokens into commands, arguments, input or output files

- Commands execution is the same as version 1, only this one iterates sequentially over a pipeline of parsed commands.
- Improved command line prompt
- Command history is implemented

#### Future Scope:
- Upgrade the pipeline traversal to better handle chained commands
- Add more custom command implementations
- A custom window.

## Building

Requires GCC and GNU Readline.

```bash
gcc -Wall -Wextra karshell-v2.c -o karshell-v2 -lreadline
```
