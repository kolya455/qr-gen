#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <iostream>
#include <string>
#include <cstring>
#include <cstdlib>

// Определяем формат по расширению файла
std::string detect_format(const std::string& filename) {
    size_t dot = filename.rfind('.');
    if (dot == std::string::npos) return "unknown";
    
    std::string ext = filename.substr(dot + 1);
    for (auto& c : ext) c = tolower(c);
    
    if (ext == "jpg" || ext == "jpeg") return "JPEG";
    if (ext == "png") return "PNG";
    if (ext == "bmp") return "BMP";
    if (ext == "gif") return "GIF";
    if (ext == "tga") return "TGA";
    if (ext == "psd") return "PSD";
    if (ext == "hdr" || ext == "pic") return "HDR";
    if (ext == "pnm" || ext == "ppm" || ext == "pgm") return "PNM";
    if (ext == "svg") return "SVG (vector)";
    if (ext == "raw") return "RAW (camera)";
    
    return "unknown";
}

// Парсим и выводим информацию
bool parse_image(const std::string& filename) {
    int width, height, channels;
    
    // Загружаем изображение
    unsigned char* data = stbi_load(filename.c_str(), &width, &height, &channels, 0);
    if (!data) {
        std::cerr << "[!] Ошибка загрузки: " << stbi_failure_reason() << "\n";
        return false;
    }
    
    std::string format = detect_format(filename);
    
    std::cout << "=== Информация об изображении ===\n";
    std::cout << "Файл: " << filename << "\n";
    std::cout << "Формат: " << format << "\n";
    std::cout << "Размер: " << width << "x" << height << " пикселей\n";
    std::cout << "Каналы: " << channels << " (";
    
    if (channels == 1) std::cout << "grayscale";
    else if (channels == 2) std::cout << "grayscale+alpha";
    else if (channels == 3) std::cout << "RGB";
    else if (channels == 4) std::cout << "RGBA";
    std::cout << ")\n";
    
    size_t file_size = width * height * channels;
    std::cout << "Размер данных: " << file_size << " байт (" 
              << (file_size / 1024) << " KB)\n";
    
    // Пример первых пикселей
    std::cout << "\nПервые 5 пикселей (RGB):\n";
    for (int i = 0; i < 5 && i < width * height; ++i) {
        int idx = i * channels;
        if (channels >= 3) {
            std::cout << "  [" << i << "] R=" << (int)data[idx] 
                      << " G=" << (int)data[idx + 1] 
                      << " B=" << (int)data[idx + 2];
            if (channels == 4) std::cout << " A=" << (int)data[idx + 3];
            std::cout << "\n";
        }
    }
    
    stbi_image_free(data);
    return true;
}

// Конвертируем в другой формат
bool convert_image(const std::string& input, const std::string& output) {
    int width, height, channels;
    
    unsigned char* data = stbi_load(input.c_str(), &width, &height, &channels, 0);
    if (!data) {
        std::cerr << "[!] Ошибка загрузки: " << stbi_failure_reason() << "\n";
        return false;
    }
    
    std::cout << "[i] Загружено: " << width << "x" << height << ", " << channels << " каналов\n";
    
    // Определяем выходной формат
    size_t dot = output.rfind('.');
    std::string ext = (dot != std::string::npos) ? output.substr(dot + 1) : "";
    for (auto& c : ext) c = tolower(c);
    
    bool success = false;
    
    if (ext == "png") {
        success = (stbi_write_png(output.c_str(), width, height, channels, data, width * channels) != 0);
    } else if (ext == "bmp") {
        success = (stbi_write_bmp(output.c_str(), width, height, channels, data) != 0);
    } else if (ext == "jpg" || ext == "jpeg") {
        success = (stbi_write_jpg(output.c_str(), width, height, channels, data, 90) != 0);
    } else if (ext == "tga") {
        success = (stbi_write_tga(output.c_str(), width, height, channels, data) != 0);
    } else {
        std::cerr << "[!] Неподдерживаемый выходной формат: " << ext << "\n";
        stbi_image_free(data);
        return false;
    }
    
    stbi_image_free(data);
    
    if (success) {
        std::cout << "[+] Сохранено в " << output << "\n";
    } else {
        std::cerr << "[!] Ошибка сохранения\n";
    }
    
    return success;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Использование:\n";
        std::cerr << "  " << argv[0] << " <файл>              - показать информацию\n";
        std::cerr << "  " << argv[0] << " <вход> <выход>      - конвертировать\n";
        std::cerr << "\nПоддерживаемые форматы: JPEG, PNG, BMP, GIF, TGA, PSD, HDR, PNM\n";
        std::cerr << "Выходные форматы: PNG, BMP, JPG, TGA\n";
        return 1;
    }
    
    if (argc == 2) {
        // Режим парсинга
        return parse_image(argv[1]) ? 0 : 1;
    } else if (argc == 3) {
        // Режим конвертации
        return convert_image(argv[1], argv[2]) ? 0 : 1;
    }
    
    return 0;
}
