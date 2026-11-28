CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -pedantic
TARGET  = raw2an2k.exe
OBJ     = raw2an2k.o
BIN_DIR = ../../bin

.PHONY: all install clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

$(OBJ): raw2an2k.c
	$(CC) $(CFLAGS) -c raw2an2k.c -o $(OBJ)

install: $(TARGET)
	mkdir -p $(BIN_DIR)
	cp -f $(TARGET) $(BIN_DIR)/$(TARGET)

clean:
	rm -f $(OBJ) $(TARGET) $(BIN_DIR)/$(TARGET)
