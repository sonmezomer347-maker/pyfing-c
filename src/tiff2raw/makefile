CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -pedantic
TARGET  = tiff2raw.exe
OBJ     = tiff2raw.o
BIN_DIR = ../../bin

.PHONY: all install clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

$(OBJ): tiff2raw.c
	$(CC) $(CFLAGS) -c tiff2raw.c -o $(OBJ)

install: $(TARGET)
	mkdir -p $(BIN_DIR)
	cp -f $(TARGET) $(BIN_DIR)/$(TARGET)

clean:
	rm -f $(OBJ) $(TARGET) $(BIN_DIR)/$(TARGET)
