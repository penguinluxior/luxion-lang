CC = clang
CFLAGS ?= -std=c17 -Wall -Wextra -Wpedantic -O1
CPPFLAGS ?= -Iinclude
LDLIBS ?= -lm

# GTK4 is optional. Core/console programs remain buildable without it.
GTK4_AVAILABLE := $(shell pkg-config --exists gtk4 2>/dev/null && echo yes)
ifeq ($(GTK4_AVAILABLE),yes)
CPPFLAGS += $(shell pkg-config --cflags gtk4) -DLUXION_HAVE_GTK4
LDLIBS += $(shell pkg-config --libs gtk4)
else
$(warning GTK4 development files not found; windows.l will report that GUI support is unavailable)
endif

LUXION_SOURCES = src/main.c src/module.c src/interpreter.c \
                 src/parser.c src/ast.c src/expression.c \
                 src/value.c src/native_math.c src/native_windows.c src/lexer.c

.PHONY: all lux parse_dump test clean

all: lux

lux:
	$(CC) $(CFLAGS) $(CPPFLAGS) $(LUXION_SOURCES) -o lux $(LDLIBS)

parse_dump:
	$(CC) $(CFLAGS) $(CPPFLAGS) tests/parse_dump.c src/parser.c src/ast.c \
		src/expression.c src/value.c src/lexer.c -o parse_dump

test: lux parse_dump
	CC=$(CC) tests/run_parser_tests.sh ./parse_dump
	CC=$(CC) tests/modules/run_tests.sh
	CC=$(CC) tests/input/run_tests.sh
	CC=$(CC) tests/control/run_tests.sh
	CC=$(CC) tests/windows/run_tests.sh
	CC=$(CC) tests/math/run_tests.sh
	CC=$(CC) tests/math/edge_tests.sh

clean:
	rm -f lux parse_dump lex_dump
