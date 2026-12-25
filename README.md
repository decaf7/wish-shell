<h1 align="center">wish</h1>

<p align="center">A small Unix shell, written from scratch in one C file.</p>

<p align="center"><img src="./assets/session.svg" width="820" alt="A session in wish: an alias, a wildcard, a pipe, a redirection and three commands at once" /></p>

A shell looks simple until you write one. You type a line, and a program runs. In between, that line has to be cut into words, `$HOME` has to become a folder, `*.txt` has to become a list of files, and two programs have to be joined so that one reads what the other writes. wish does all of this itself, with plain system calls: `fork`, `execv`, `pipe`, `dup2` and `waitpid`.

## Try it

You need a C compiler and `make`, on macOS or Linux.

```sh
git clone https://github.com/decaf7/wish-shell.git
cd wish-shell
make
./wish
```

wish starts by looking for programs only in `/bin`. To reach the rest, give it more folders:

```
path /bin /usr/bin
```

For arrow keys, line editing and Tab completion, build it with `make readline`.

## What it can do

| Write this | What happens |
|---|---|
| `ls -l` | Runs a program and waits for it |
| `ls > files.txt` | Sends the output, errors included, to a file |
| `ls \| sort \| head -3` | Joins programs with pipes, as many as you like |
| `sleep 1 & sleep 1 & ls` | Runs them all at the same time, then waits for all of them |
| `ls *.c` | Fills in the matching file names |
| `echo $HOME` | Puts in the value of a variable |
| `alias ll ls -l` | Makes a short name for a longer command |

Eight commands are built in: `cd`, `pwd`, `path`, `echo`, `alias`, `history`, `help` and `exit`.

It also runs a script, one command per line:

```sh
./wish my-script
```

## How a line becomes a program

```mermaid
flowchart LR
    A[Read a line] --> B[Fill in $VARIABLES]
    B --> C[Cut into words]
    C --> D{Has a pipe?}
    D -- yes --> E[One process for each part,<br/>joined with pipes]
    D -- no --> F[Alias, wildcards, redirection]
    E --> F
    F --> G{Built in?}
    G -- yes --> H[Run it inside the shell]
    G -- no --> I[Find it in the path,<br/>fork and execv]
```

`cd` shows why some commands must be built in. A program gets its own process, and that process can only change its own folder. If `cd` were a program, it would move itself, end, and leave the shell where it was.

## Tests

```sh
make test
```

This runs 16 short scripts through wish and compares the output: every feature in the table, plus the mistakes people make, such as half a pipe or a command that doesn't exist.

## What it leaves out

- No quotes yet: `echo "a b"` prints the quotes too.
- No input redirection (`<`) and no appending (`>>`).
- `>` needs a space on both sides, and so does `|`.
- A line uses either pipes or `&`, not both.
- No job control: Ctrl+Z does not put a program in the background.
