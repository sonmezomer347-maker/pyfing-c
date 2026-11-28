
CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra
CPPFLAGS := -I/ucrt64/include/opencv5
LDFLAGS := -L/ucrt64/lib
LDLIBS := -lopencv_imgproc -lopencv_core

TARGET := fingerprint_segmentation.exe
SOURCE := fingerprint_segmentation.cpp
BIN_DIR := ../../bin

.PHONY: all install clean

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCE) -o $(TARGET) $(LDFLAGS) $(LDLIBS)

install: $(TARGET)
	mkdir -p $(BIN_DIR)
	cp $(TARGET) $(BIN_DIR)/

clean:
	rm -f $(TARGET) $(BIN_DIR)/$(TARGET)
