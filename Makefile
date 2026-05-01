CC = gcc
CFLAGS = -Wall -Wextra -std=c17 -Iinclude

SRC = src/main.c src/args.c src/client.c src/server.c src/packet.c src/socket_utils.c src/sliding_window.c
OBJ = $(SRC:.c=.o)

TARGET = ipk-rdt

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)