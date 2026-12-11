#include "ProgressWindow.h"

#include <iostream>
#include <string>

namespace {

std::string trim(const std::string& text) {
    const char* spaces = " \t";
    size_t first = text.find_first_not_of(spaces);
    if (first == std::string::npos) {
        return "";
    }
    size_t last = text.find_last_not_of(spaces);
    return text.substr(first, last - first + 1);
}

void startProcess() {
    std::cout << "Process started.\n";

    int result = showProgressWindow(GetConsoleWindow());
    if (result > 0) {
        std::cout << "Process completed.\n";
    } else if (result == 0) {
        std::cout << "Process cancelled.\n";
    } else {
        std::cout << "Could not start process.\n";
    }
}

}  // namespace

int main() {
    while (true) {
        std::cout << "\n--- Menu ---\n"
                  << "1. Start Process\n"
                  << "2. Exit\n"
                  << "Enter choice: ";

        std::string line;
        if (!std::getline(std::cin, line)) {
            break;
        }

        std::string choice = trim(line);
        if (choice == "1") {
            startProcess();
        } else if (choice == "2") {
            break;
        } else if (!choice.empty()) {
            std::cout << "Enter 1 or 2.\n";
        }
    }

    return 0;
}
