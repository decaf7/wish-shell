CC     ?= cc
CFLAGS ?= -O2 -Wall -Wextra

wish: wish.c
	$(CC) $(CFLAGS) -o $@ $<

# Arrow keys, editing and Tab completion. Needs the readline library
# (macOS: brew install readline, Debian and Ubuntu: apt install libreadline-dev).
READLINE := $(shell brew --prefix readline 2>/dev/null)
readline: wish.c
	$(CC) $(CFLAGS) $(if $(READLINE),-I$(READLINE)/include -L$(READLINE)/lib) -DREADLINE_AVAILABLE -o wish $< -lreadline

test: wish
	sh tests/run.sh

clean:
	rm -f wish

.PHONY: readline test clean
