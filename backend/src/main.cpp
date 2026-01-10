#include <iostream>
#include <string>

/**
 * Study-Center Backend
 * Main entry point for the C++ backend server
 */

int main(int argc, char* argv[]) {
    // Suppress unused parameter warnings
    (void)argc;
    (void)argv;

    std::cout << "Study-Center Backend v1.0.0" << std::endl;
    std::cout << "Platform: ";

#ifdef _WIN32
    std::cout << "Windows" << std::endl;
#elif __APPLE__
    std::cout << "macOS" << std::endl;
#elif __linux__
    std::cout << "Linux" << std::endl;
#else
    std::cout << "Unknown" << std::endl;
#endif

    std::cout << "Backend is starting..." << std::endl;

    // TODO: Initialize HTTP Server (Step 2)
    // TODO: Start listening on port 8765

    std::cout << "Backend initialization complete!" << std::endl;
    std::cout << "Press Ctrl+C to exit." << std::endl;

    // Keep running (for now just wait)
    std::string input;
    std::getline(std::cin, input);

    return 0;
}
