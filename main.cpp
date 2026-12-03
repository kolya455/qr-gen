#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <array>
#include "qrcodegen.hpp"

#include "UbuntuMono_ttf.h"

using qrcodegen::QrCode;

// ============ Константы ============
const int FRAME_SIZE = 1800;
const int BORDER = 60;
const int LOGO_SCALE = 10;
const int DEFAULT_COPIES = 1;
const int TITLE_HEIGHT = 270;
const int TITLE_FONT_SIZE = 86;

// ============ Утилиты ============

std::string to_lower(std::string s) {
    for (auto& c : s) c = std::tolower(c);
    return s;
}

std::string get_extension(const std::string& filename) {
    size_t dot = filename.rfind('.');
    if (dot == std::string::npos) return "";
    return to_lower(filename.substr(dot + 1));
}

struct PcloseDeleter {
    void operator()(FILE* fp) const { if (fp) pclose(fp); }
};

std::string exec(const char* cmd) {
    std::array<char, 256> buffer;
    std::string result;
    std::unique_ptr<FILE, PcloseDeleter> pipe(popen(cmd, "r"));
    if (!pipe) return "";
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    return result;
}

// ============ Рендеринг текста через встроенный шрифт ============

void draw_text_truetype(std::vector<unsigned char>& pixels, const std::string& text,
                        int font_size, int start_x, int start_y) {
    stbtt_fontinfo font_info;
    if (!stbtt_InitFont(&font_info, UbuntuMono_ttf, 0)) {
        std::cerr << "[!] Ошибка инициализации шрифта\n";
        return;
    }

    float scale = stbtt_ScaleForPixelHeight(&font_info, font_size);
    int cursor_x = start_x;
    int cursor_y = start_y;

    for (char c : text) {
        int glyph_index = stbtt_FindGlyphIndex(&font_info, c);
        
        int advance, lsb, x0, y0, x1, y1;
        stbtt_GetGlyphHMetrics(&font_info, glyph_index, &advance, &lsb);
        stbtt_GetGlyphBitmapBox(&font_info, glyph_index, scale, scale, &x0, &y0, &x1, &y1);
        
        int glyph_w = x1 - x0;
        int glyph_h = y1 - y0;
        
        if (glyph_w > 0 && glyph_h > 0) {
            std::vector<unsigned char> glyph_bitmap(glyph_w * glyph_h);
            stbtt_MakeGlyphBitmap(&font_info, glyph_bitmap.data(), glyph_w, glyph_h,
                                  glyph_w, scale, scale, glyph_index);
            
            for (int gy = 0; gy < glyph_h; ++gy) {
                for (int gx = 0; gx < glyph_w; ++gx) {
                    int px = cursor_x + x0 + gx;
                    int py = cursor_y + y0 + gy;
                    
                    if (px >= 0 && px < FRAME_SIZE && py >= 0 && py < FRAME_SIZE) {
                        unsigned char alpha = glyph_bitmap[gy * glyph_w + gx];
                        if (alpha > 128) {
                            int idx = (py * FRAME_SIZE + px) * 3;
                            pixels[idx] = 0;
                            pixels[idx + 1] = 0;
                            pixels[idx + 2] = 0;
                        }
                    }
                }
            }
        }
        
        cursor_x += (int)(advance * scale);
    }
}

int measure_text_width(const std::string& text, int font_size) {
    stbtt_fontinfo font_info;
    if (!stbtt_InitFont(&font_info, UbuntuMono_ttf, 0)) return 0;
    
    float scale = stbtt_ScaleForPixelHeight(&font_info, font_size);
    int total_width = 0;
    
    for (char c : text) {
        int glyph_index = stbtt_FindGlyphIndex(&font_info, c);
        int advance, lsb;
        stbtt_GetGlyphHMetrics(&font_info, glyph_index, &advance, &lsb);
        total_width += (int)(advance * scale);
    }
    
    return total_width;
}

// ============ Консольный вывод QR ============

void print_qr_console(const QrCode& qr) {
    int size = qr.getSize();
    int border = 2;
    int total = size + 2 * border;
    for (int y = 0; y < border; ++y) { for (int x = 0; x < total; ++x) std::cout << "  "; std::cout << "\n"; }
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < border; ++x) std::cout << "  ";
        for (int x = 0; x < size; ++x) std::cout << (qr.getModule(x, y) ? "██" : "  ");
        for (int x = 0; x < border; ++x) std::cout << "  ";
        std::cout << "\n";
    }
    for (int y = 0; y < border; ++y) { for (int x = 0; x < total; ++x) std::cout << "  "; std::cout << "\n"; }
}

// ============ Генерация буфера ============

std::vector<unsigned char> generate_rgb_buffer(const QrCode& qr, const std::string& title) {
    int qr_size = qr.getSize();
    
    int available_height = title.empty() ? FRAME_SIZE : (FRAME_SIZE - TITLE_HEIGHT);
    int scale = (available_height - 2 * BORDER) / qr_size;
    
    int offset_x = (FRAME_SIZE - scale * qr_size) / 2;
    int offset_y = title.empty() ? (FRAME_SIZE - scale * qr_size) / 2
                                 : TITLE_HEIGHT + (available_height - scale * qr_size) / 2;

    std::vector<unsigned char> pixels(FRAME_SIZE * FRAME_SIZE * 3, 255);

    if (!title.empty()) {
        int text_width = measure_text_width(title, TITLE_FONT_SIZE);
        int title_x = (FRAME_SIZE - text_width) / 2;
        int title_y = (TITLE_HEIGHT - TITLE_FONT_SIZE) / 2 + TITLE_FONT_SIZE;
        
        draw_text_truetype(pixels, title, TITLE_FONT_SIZE, title_x, title_y);
    }

    for (int y = 0; y < qr_size; ++y) {
        for (int x = 0; x < qr_size; ++x) {
            if (qr.getModule(x, y)) {
                for (int dy = 0; dy < scale; ++dy) {
                    for (int dx = 0; dx < scale; ++dx) {
                        int px = offset_x + x * scale + dx;
                        int py = offset_y + y * scale + dy;
                        int idx = (py * FRAME_SIZE + px) * 3;
                        pixels[idx] = 0;
                        pixels[idx + 1] = 0;
                        pixels[idx + 2] = 0;
                    }
                }
            }
        }
    }
    return pixels;
}

void apply_logo(std::vector<unsigned char>& pixels, const std::string& logo_path) {
    int w, h, channels;
    unsigned char* logo = stbi_load(logo_path.c_str(), &w, &h, &channels, 4);
    if (!logo) {
        std::cerr << "[!] Не удалось загрузить лого: " << stbi_failure_reason() << "\n";
        return;
    }

    int logo_w = w * LOGO_SCALE;
    int logo_h = h * LOGO_SCALE;
    int start_x = (FRAME_SIZE - logo_w) / 2;
    int start_y = (FRAME_SIZE - logo_h) / 2;

    std::cout << "[i] Врезаем лого " << w << "x" << h << " (x" << LOGO_SCALE << ") в центр...\n";

    for (int ly = 0; ly < h; ++ly) {
        for (int lx = 0; lx < w; ++lx) {
            int logo_idx = (ly * w + lx) * 4;
            unsigned char lr = logo[logo_idx + 0];
            unsigned char lg = logo[logo_idx + 1];
            unsigned char lb = logo[logo_idx + 2];
            unsigned char la = logo[logo_idx + 3];

            for (int dy = 0; dy < LOGO_SCALE; ++dy) {
                for (int dx = 0; dx < LOGO_SCALE; ++dx) {
                    int px = start_x + lx * LOGO_SCALE + dx;
                    int py = start_y + ly * LOGO_SCALE + dy;

                    if (px >= 0 && px < FRAME_SIZE && py >= 0 && py < FRAME_SIZE) {
                        int bg_idx = (py * FRAME_SIZE + px) * 3;
                        pixels[bg_idx + 0] = (lr * la + pixels[bg_idx + 0] * (255 - la)) / 255;
                        pixels[bg_idx + 1] = (lg * la + pixels[bg_idx + 1] * (255 - la)) / 255;
                        pixels[bg_idx + 2] = (lb * la + pixels[bg_idx + 2] * (255 - la)) / 255;
                    }
                }
            }
        }
    }
    stbi_image_free(logo);
}

// ============ Сохранение ============

bool save_qr(const QrCode& qr, const std::string& filename, const std::string& logo_path,
             const std::string& title) {
    std::string ext = get_extension(filename);
    std::vector<unsigned char> pixels = generate_rgb_buffer(qr, title);

    if (!logo_path.empty() && (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp")) {
        apply_logo(pixels, logo_path);
    }

    bool success = false;

    if (ext == "png") {
        success = (stbi_write_png(filename.c_str(), FRAME_SIZE, FRAME_SIZE, 3, pixels.data(), FRAME_SIZE * 3) != 0);
    }
    else if (ext == "jpg" || ext == "jpeg") {
        success = (stbi_write_jpg(filename.c_str(), FRAME_SIZE, FRAME_SIZE, 3, pixels.data(), 95) != 0);
    }
    else if (ext == "bmp") {
        success = (stbi_write_bmp(filename.c_str(), FRAME_SIZE, FRAME_SIZE, 3, pixels.data()) != 0);
    }
    else if (ext == "raw" || ext == "yuv") {
        FILE* fp = fopen(filename.c_str(), "wb");
        if (fp) {
            std::vector<unsigned char> y_plane(FRAME_SIZE * FRAME_SIZE);
            std::vector<unsigned char> u_plane((FRAME_SIZE / 2) * (FRAME_SIZE / 2), 128);
            std::vector<unsigned char> v_plane((FRAME_SIZE / 2) * (FRAME_SIZE / 2), 128);

            for (int i = 0; i < FRAME_SIZE * FRAME_SIZE; ++i) {
                int r = pixels[i * 3], g = pixels[i * 3 + 1], b = pixels[i * 3 + 2];
                y_plane[i] = static_cast<unsigned char>(0.299 * r + 0.587 * g + 0.114 * b);
            }
            fwrite(y_plane.data(), 1, y_plane.size(), fp);
            fwrite(u_plane.data(), 1, u_plane.size(), fp);
            fwrite(v_plane.data(), 1, v_plane.size(), fp);
            fclose(fp);
            success = true;
        }
    }
    else if (ext == "ps") {
        std::ofstream file(filename);
        if (file) {
            int qr_size = qr.getSize();
            int available_height = title.empty() ? FRAME_SIZE : (FRAME_SIZE - TITLE_HEIGHT);
            int scale = (available_height - 2 * BORDER) / qr_size;
            int offset_x = (FRAME_SIZE - scale * qr_size) / 2;
            int offset_y = title.empty() ? (FRAME_SIZE - scale * qr_size) / 2
                                         : TITLE_HEIGHT + (available_height - scale * qr_size) / 2;

            file << "%!PS-Adobe-3.0\n";
            file << "%%BoundingBox: 0 0 " << FRAME_SIZE << " " << FRAME_SIZE << "\n";
            file << "0 setgray\n";
            for (int y = 0; y < qr_size; ++y) {
                for (int x = 0; x < qr_size; ++x) {
                    if (qr.getModule(x, y)) {
                        int py = FRAME_SIZE - (offset_y + (y + 1) * scale);
                        file << offset_x + x * scale << " " << py << " "
                             << scale << " " << scale << " rectfill\n";
                    }
                }
            }
            file << "showpage\n%%EOF\n";
            success = true;
        }
    }
    else {
        std::cerr << "[!] Неподдерживаемый формат: ." << ext << "\n";
        return false;
    }

    if (!success) std::cerr << "[!] Ошибка сохранения в " << filename << "\n";
    return success;
}

// ============ CUPS: тихая печать через lpr -s ============

bool cups_available() { return system("which lpr > /dev/null 2>&1") == 0; }
bool cups_running() { return system("systemctl is-active --quiet cups 2>/dev/null || service cups status 2>/dev/null | grep -q running") == 0; }

std::vector<std::string> list_printers() {
    std::vector<std::string> printers;
    std::string output = exec("lpstat -p 2>/dev/null");
    std::istringstream iss(output);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.find("printer ") == 0) {
            std::istringstream ls(line);
            std::string kw, name;
            ls >> kw >> name;
            printers.push_back(name);
        }
    }
    return printers;
}

std::string get_default_printer() {
    std::string output = exec("lpstat -d 2>/dev/null");
    size_t pos = output.find("system default destination: ");
    if (pos != std::string::npos) {
        std::string rest = output.substr(pos + 28);
        size_t nl = rest.find_first_of("\n ");
        return nl == std::string::npos ? rest : rest.substr(0, nl);
    }
    return "";
}

bool print_file(const std::string& filename, const std::string& printer_name,
                int copies = DEFAULT_COPIES, bool landscape = false, bool silent = false) {
    if (!cups_available()) {
        if (!silent) std::cerr << "[!] CUPS не установлен!\n";
        return false;
    }
    if (!cups_running()) {
        if (!silent) std::cerr << "[!] Служба CUPS не запущена.\n";
        return false;
    }

    auto printers = list_printers();
    if (printers.empty()) {
        if (!silent) std::cerr << "[!] Нет настроенных принтеров.\n";
        return false;
    }

    std::string target = printer_name.empty() ? get_default_printer() : printer_name;
    if (target.empty()) {
        if (!silent) std::cerr << "[!] Нет принтера по умолчанию. Укажи через -pr <имя>\n";
        return false;
    }

    bool exists = std::find(printers.begin(), printers.end(), target) != printers.end();
    if (!exists) {
        if (!silent) {
            std::cerr << "[!] Принтер '" << target << "' не найден. Доступные:\n";
            for (auto& p : printers) std::cerr << "    - " << p << "\n";
        }
        return false;
    }

    std::ostringstream cmd;
    cmd << "lpr -s";
    cmd << " -P " << target;
    if (copies > 1) cmd << " -#" << copies;
    cmd << " -o orientation-requested=" << (landscape ? 4 : 3);
    cmd << " -o fit-to-page";
    cmd << " \"" << filename << "\"";

    if (!silent) {
        std::cout << "[i] Печать: " << filename << " -> " << target;
        if (copies > 1) std::cout << " (x" << copies << ")";
        std::cout << "\n";
    }

    int ret = system(cmd.str().c_str());
    if (ret != 0) {
        if (!silent) std::cerr << "[!] Ошибка отправки в очередь (код " << ret << ")\n";
        return false;
    }

    if (!silent) std::cout << "[+] Отправлено в очередь печати\n";
    return true;
}

void show_printers() {
    if (!cups_available()) { std::cerr << "[!] CUPS не установлен.\n"; return; }
    auto printers = list_printers();
    std::string def = get_default_printer();
    if (printers.empty()) { std::cout << "[i] Принтеры не найдены.\n"; return; }
    std::cout << "=== Доступные принтеры ===\n";
    for (auto& p : printers) std::cout << "  " << (p == def ? "* " : "  ") << p << (p == def ? " (по умолчанию)" : "") << "\n";
}

void open_file(const std::string& filename) {
    std::cout << "[i] Открываю на экране...\n";
    system(("xdg-open \"" + filename + "\" >/dev/null 2>&1 &").c_str());
}

void show_help(const char* prog) {
    std::cout << "QR Generator + CUPS Printer (встроенный шрифт Ubuntu Mono)\n";
    std::cout << "============================================================\n";
    std::cout << "Использование: " << prog << " <текст> [опции]\n\n";
    std::cout << "Опции:\n";
    std::cout << "  -L | -M | -Q | -H        Уровень коррекции (L=7%, M=15%, Q=25%, H=30%)\n";
    std::cout << "  -o <файл.ext>            Выходной файл (png|jpg|bmp|raw|ps)\n";
    std::cout << "  -t | --title <текст>     Заголовок сверху (Ubuntu Mono)\n";
    std::cout << "  --logo <файл.png>        Логотип для врезки в центр\n";
    std::cout << "  -pr | --printer [имя]    Печать через CUPS (lpr -s)\n";
    std::cout << "  -n <копии>               Количество копий (по умолчанию 1)\n";
    std::cout << "  -l | --landscape         Альбомная ориентация\n";
    std::cout << "  --silent                 Тихая печать (без сообщений)\n";
    std::cout << "  --list-printers          Показать список принтеров\n";
    std::cout << "  --open                   Открыть файл на экране\n";
    std::cout << "  -h | --help              Эта справка\n\n";
    std::cout << "Примеры:\n";
    std::cout << "  " << prog << " \"https://example.com\" -H -o qr.png -t \"My Site\"\n";
    std::cout << "  " << prog << " \"secret\" -o qr.png --logo logo.png -pr\n";
    std::cout << "  " << prog << " \"url\" -o qr.png -pr HP_LaserJet --silent\n";
}

// ============ Main ============

int main(int argc, char* argv[]) {
    if (argc < 2) { show_help(argv[0]); return 1; }

    std::string text = "";
    qrcodegen::QrCode::Ecc ecl = qrcodegen::QrCode::Ecc::MEDIUM;
    std::string outfile = "qr.png";
    std::string logo_path = "";
    std::string title = "";
    std::string printer_name = "";
    bool do_print = false;
    bool do_open = false;
    bool do_list = false;
    bool landscape = false;
    bool silent_mode = false;
    int copies = DEFAULT_COPIES;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") { show_help(argv[0]); return 0; }
        else if (arg == "--list-printers") { do_list = true; }
        else if (arg == "-L") ecl = qrcodegen::QrCode::Ecc::LOW;
        else if (arg == "-M") ecl = qrcodegen::QrCode::Ecc::MEDIUM;
        else if (arg == "-Q") ecl = qrcodegen::QrCode::Ecc::QUARTILE;
        else if (arg == "-H") ecl = qrcodegen::QrCode::Ecc::HIGH;
        else if (arg == "-o" && i + 1 < argc) { outfile = argv[++i]; }
        else if (arg == "--logo" && i + 1 < argc) { logo_path = argv[++i]; }
        else if ((arg == "-t" || arg == "--title") && i + 1 < argc) { title = argv[++i]; }
        else if (arg == "-pr" || arg == "--printer") {
            do_print = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') { printer_name = argv[++i]; }
        }
        else if (arg == "-n" && i + 1 < argc) { copies = std::atoi(argv[++i]); if (copies < 1) copies = 1; }
        else if (arg == "-l" || arg == "--landscape") { landscape = true; }
        else if (arg == "--silent") { silent_mode = true; }
        else if (arg == "--open") { do_open = true; }
        else if (arg[0] != '-' && text.empty()) { text = arg; }
        else { std::cerr << "[!] Неизвестный аргумент: " << arg << "\n"; }
    }

    if (do_list) { show_printers(); if (text.empty()) return 0; }
    if (text.empty()) { std::cerr << "[!] Не указан текст для QR.\n"; show_help(argv[0]); return 1; }

    try {
        QrCode qr = QrCode::encodeText(text.c_str(), ecl);
        print_qr_console(qr);

        if (!save_qr(qr, outfile, logo_path, title)) return 1;
        if (!silent_mode) std::cout << "[+] Сохранено: " << outfile << " (1000x1000)\n";

        if (do_print) {
            if (!print_file(outfile, printer_name, copies, landscape, silent_mode)) {
                if (!silent_mode) {
                    std::cerr << "[!] Печать не удалась. Файл сохранён на диске.\n";
                    if (!do_open) do_open = true;
                }
            }
        }
        if (do_open) open_file(outfile);

    } catch (const std::exception& e) {
        std::cerr << "[!] Ошибка генерации QR: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
