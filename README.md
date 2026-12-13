# Shell in C

## This is a rudimentary construction of a shell, built using C, based on this [tutorial](https://brennan.io/2015/01/16/write-a-shell-in-c/)

- Basic behaviour of the shell is implemented using a naive and brute forced approach to tokenizing the input lines.
- Upgrades will follow as I continue to learn and implement better behaviour.
- Features:
  - Custom implementations:
      - change directory
      - help
      - exit
  - All other standard commands work through a fork and exec loop

### Future scope:
- Upgrade the tokenization and parsing
- add more custom implementations
- A custom window for this shell
