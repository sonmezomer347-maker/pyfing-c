CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -pedantic
LDFLAGS = -lm
TARGET  = frequency_estimation.exe
OBJ     = frequency_estimation.o
BIN_DIR = ../../bin

.PHONY: all install clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ) $(LDFLAGS)

$(OBJ): frequency_estimation.c
	$(CC) $(CFLAGS) -c frequency_estimation.c -o $(OBJ)

install: $(TARGET)
	mkdir -p $(BIN_DIR)
	cp -f $(TARGET) $(BIN_DIR)/$(TARGET)

clean:
	rm -f $(OBJ) $(TARGET) $(BIN_DIR)/$(TARGET)
