CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -pedantic
TARGET  = raw2bmp.exe
OBJ     = raw2bmp.o
BIN_DIR = ../../bin

.PHONY: all install clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

$(OBJ): raw2bmp.c
	$(CC) $(CFLAGS) -c raw2bmp.c -o $(OBJ)

install: $(TARGET)
	mkdir -p $(BIN_DIR)
	cp -f $(TARGET) $(BIN_DIR)/$(TARGET)

clean:
	rm -f $(OBJ) $(TARGET) $(BIN_DIR)/$(TARGET)
