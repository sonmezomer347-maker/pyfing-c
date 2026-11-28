CXX := /ucrt64/bin/g++.exe
CPPFLAGS := -I/ucrt64/include/opencv5
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra
LDFLAGS := -L/ucrt64/lib
LDLIBS := -lopencv_imgproc -lopencv_core
TARGET := orientation_field_estimation.exe
.PHONY: all install clean
all: $(TARGET)
$(TARGET): orientation_field_estimation.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@ $(LDFLAGS) $(LDLIBS)
install: $(TARGET)
	mkdir -p ../../bin
	cp $(TARGET) ../../bin/
clean:
	rm -f $(TARGET) ../../bin/$(TARGET)
