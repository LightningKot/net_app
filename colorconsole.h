#pragma once

#include <iostream>
#include <string>

#ifdef _WIN32
    #include <windows.h>
    
    namespace Color {
        inline void initWindowsConsole() {
            HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
            SetConsoleOutputCP(CP_UTF8);
        }
        
        // Для Windows используем SetConsoleTextAttribute
        inline void setColor(int color) {
            HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
            SetConsoleTextAttribute(hConsole, color);
        }
        
        // Коды цветов для Windows
        const int RED = 4;
        const int GREEN = 2;
        const int YELLOW = 6;
        const int BLUE = 1;
        const int CYAN = 3;
        const int MAGENTA = 5;
        const int WHITE = 7;
        const int BOLD = 8;
        
        inline void resetColor() {
            setColor(7); // Белый по умолчанию
        }
    }
#else
    // Для Unix используем ANSI escape коды
    namespace Color {
        const std::string RED      = "\033[31m";
        const std::string GREEN    = "\033[32m";
        const std::string YELLOW   = "\033[33m";
        const std::string BLUE     = "\033[34m";
        const std::string CYAN     = "\033[36m";
        const std::string MAGENTA  = "\033[35m";
        const std::string WHITE    = "\033[37m";
        const std::string BOLD     = "\033[1m";
        const std::string RESET    = "\033[0m";
        
        inline void setColor(const std::string& color) {
            std::cout << color;
        }
        
        inline void resetColor() {
            std::cout << RESET;
        }
    }
#endif