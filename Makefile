# e - command-line expression evaluator
#
#   make            build e
#   make test       build and run the unit tests
#   make install    install e and its man page under $(PREFIX)
#   make clean

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra
PREFIX  ?= $(HOME)/.sw
BINDIR   = $(PREFIX)/bin
MANDIR   = $(PREFIX)/share/man/man1

all: e

e: e.c
	$(CC) $(CFLAGS) -o $@ e.c -lm

test_e: test_e.c e.c
	$(CC) $(CFLAGS) -o $@ test_e.c -lm

test: test_e
	./test_e

install: e test
	mkdir -p $(BINDIR) $(MANDIR)
	cp e $(BINDIR)/e
	cp e.1 $(MANDIR)/e.1

clean:
	rm -f e test_e

.PHONY: all test install clean
