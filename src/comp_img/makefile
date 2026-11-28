CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -pedantic
TARGET  = comp_img.exe
OBJ     = comp_img.o
BIN_DIR = ../../bin

.PHONY: all install clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

$(OBJ): comp_img.c
	$(CC) $(CFLAGS) -c comp_img.c -o $(OBJ)

install: $(TARGET)
	mkdir -p $(BIN_DIR)
	cp -f $(TARGET) $(BIN_DIR)/$(TARGET)

clean:
	rm -f $(OBJ) $(TARGET) $(BIN_DIR)/$(TARGET)
