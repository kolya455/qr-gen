CXX = g++
CXXFLAGS = -std=c++17 -O3 -march=x86-64-v3 -flto -fno-rtti -Werror --static
TARGET = qr_gen
SRC = main.cpp qrcodegen.cpp
HEADERS = stb_image.h stb_image_write.h stb_truetype.h qrcodegen.hpp UbuntuMono_ttf.h

all: $(TARGET)

$(TARGET): $(SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)
git:
	git add .
	git commit -m "Commit by make"
	git push --set-upstream origin main

clean:
	mv $(TARGET) $(TARGET).old

.PHONY: all clean
