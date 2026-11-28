CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -pedantic
LDFLAGS = -lm
TARGET  = fingerprint_segmentation.exe
OBJ     = fingerprint_segmentation.o
BIN_DIR = ../../bin

.PHONY: all install clean

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ) $(LDFLAGS)

$(OBJ): fingerprint_segmentation.c
	$(CC) $(CFLAGS) -c fingerprint_segmentation.c -o $(OBJ)

install: $(TARGET)
	mkdir -p $(BIN_DIR)
	cp -f $(TARGET) $(BIN_DIR)/$(TARGET)

clean:
	rm -f $(OBJ) $(TARGET) $(BIN_DIR)/$(TARGET)
