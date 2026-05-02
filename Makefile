CC = gcc
CFLAGS = -Wall -Wextra -std=c17 -O2 -D_POSIX_C_SOURCE=200112L -Iinclude

SRC = src/main.c src/args.c src/client.c src/server.c src/packet.c src/socket_utils.c src/sliding_window.c
OBJ = $(SRC:.c=.o)
TARGET = ipk-rdt
LOGIN ?= xdrabbo00


.PHONY: all clean test NixDevShellName

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)

test: $(TARGET)
	./tests/run_tests.sh

NixDevShellName:
	@echo c

pack:
	rm -f $(LOGIN).zip
	zip -r $(LOGIN).zip . -x "src/*.o" "*.zip" ".git/*" ".DS_Store"